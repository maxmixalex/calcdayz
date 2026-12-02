#!/usr/bin/env python3
"""Measure native ELF sections and transport files; never infer hardware FPS."""
import argparse
import hashlib
import json
import struct
from pathlib import Path
from catalog_ce import compile_data


def elf_sections(path):
    data = path.read_bytes()
    if data[:4] != b"\x7fELF" or data[4] != 1:
        raise ValueError(f"{path}: expected ELF32")
    order = "<" if data[5] == 1 else ">"
    header = struct.unpack_from(order + "HHIIIIIHHHHHH", data, 16)
    machine, offset, entry_size, count, strings_index = header[1], header[5], header[10], header[11], header[12]
    sections = [struct.unpack_from(order + "IIIIIIIIII", data, offset + i * entry_size) for i in range(count)]
    table = sections[strings_index]
    names = data[table[4]:table[4] + table[5]]
    result = []
    for row in sections:
        if not row[2] & 2:
            continue
        end = names.find(b"\0", row[0])
        result.append({"name": names[row[0]:end].decode("ascii"), "bytes": row[5],
                       "address": hex(row[3]), "zero_fill": row[1] == 8})
    return {"machine": machine, "code_and_static_bytes": sum(r["bytes"] for r in result if not r["zero_fill"]),
            "bss_bytes": sum(r["bytes"] for r in result if r["zero_fill"]), "sections": result}


def elf_symbols(path):
    data = path.read_bytes()
    order = "<" if data[5] == 1 else ">"
    h = struct.unpack_from(order + "HHIIIIIHHHHHH", data, 16)
    sections = [struct.unpack_from(order + "IIIIIIIIII", data, h[5] + i * h[10]) for i in range(h[11])]
    result = {}
    for section in sections:
        if section[1] != 2:
            continue
        strings = sections[section[6]]
        names = data[strings[4]:strings[4] + strings[5]]
        for off in range(section[4], section[4] + section[5], section[9]):
            name, value, _, _, _, _ = struct.unpack_from(order + "IIIBBH", data, off)
            result[names[name:names.find(b"\0", name)].decode("ascii")] = value
    return result


def ti_variables(path):
    """Parse every variable in a checksummed TI transport/group file."""
    transport(path)
    data, result, offset = path.read_bytes(), {}, 55
    while offset < len(data) - 2:
        header, size = struct.unpack_from("<HH", data, offset)
        if header not in (11, 13):
            raise ValueError(f"{path}: unsupported variable header")
        body = offset + 2 + header + 2
        if body + size > len(data) - 2 or struct.unpack_from("<H", data, body - 2)[0] != size:
            raise ValueError(f"{path}: malformed grouped variable")
        name = data[offset + 5:offset + 13].rstrip(b"\0").decode("ascii")
        result[name] = data[body:body + size]
        offset = body + size
    if offset != len(data) - 2:
        raise ValueError(f"{path}: extra group bytes")
    return result


def ce_memory(path, measured, runtime_files):
    symbols = elf_symbols(path)
    required = {"GRAPHX": 10419, "FILEIOC": 2306, "KEYPADC": 84}
    variables = {}
    for library in runtime_files:
        variables.update(ti_variables(library))
    actual = {name: int.from_bytes(variables[name][-3:], "little") for name in required if name in variables}
    imports = sorted(name.removeprefix("__libload_library_") for name in symbols if name.startswith("__libload_library_"))
    low, high, stack_top = symbols["BSSHEAP_LOW"], symbols["BSSHEAP_HIGH"], symbols["STACK_HIGH"] + 1
    program_low = symbols["LOAD_ADDR"]
    program_high = max(int(s["address"], 16) + s["bytes"] for s in measured["sections"] if not s["zero_fill"])
    shared = sum(actual.values())
    os_reserve, save_buffer, ram_end = 8192, 4096, 0xD3FFFF
    sections = sorted((int(s["address"], 16), int(s["address"], 16) + s["bytes"]) for s in measured["sections"] if s["bytes"])
    checks = {
        "sections_do_not_overlap": all(a[1] <= b[0] for a, b in zip(sections, sections[1:])),
        "bss_in_scratch_arena": all(low <= int(s["address"],16) and int(s["address"],16)+s["bytes"] <= high for s in measured["sections"] if s["zero_fill"]),
        "scratch_arena_at_most_48k": high - low <= 49152,
        "private_stack_separated": low == 0xD052C6 and high + 8192 <= stack_top <= 0xD13FD8 < program_low,
        "program_in_user_ram": program_low == 0xD1A87F and program_high <= ram_end,
        "required_library_versions": actual == required and imports == sorted(required),
        "program_libraries_save_and_os_reserve_fit": program_high + shared + save_buffer + os_reserve <= ram_end,
    }
    return {
        "address_ranges_half_open": {
            "os_low_reserved": [hex(0xD00000), hex(low)],
            "bss_heap_arena": [hex(low), hex(high)],
            "private_stack": [hex(high), hex(stack_top)],
            "os_stack_reserved": [hex(stack_top), hex(program_low)],
            "decompressed_program": [hex(program_low), hex(program_high)],
            "os_user_ram_limit": hex(ram_end),
            "lcd_buffer_a": [hex(0xD40000), hex(0xD52C00)],
            "lcd_buffer_b": [hex(0xD52C00), hex(0xD65800)],
        },
        "private_stack_capacity_bytes": stack_top - high,
        "private_stack_peak": "not measured; entry.s sets/restores SP and refuses an overlapping OS stack",
        "dynamic_library_code_upper_bound_bytes": shared,
        "required_libraries": actual,
        "temporary_save_appvar_max_bytes": save_buffer,
        "reserved_user_ram_for_vat_and_os_bytes": os_reserve,
        "additional_user_ram_margin_bytes": ram_end - program_high - shared - save_buffer - os_reserve,
        "lcd_bytes_outside_general_ram": 153600,
        "asset_payload_ram_bytes": 0,
        "condition": "Game and artwork archived; unrelated user RAM variables may need archiving. OS allocation checks remain authoritative.",
        "checks": checks,
        "passed": all(checks.values()),
    }


def transport(path):
    data = path.read_bytes()
    result = {"file": str(path), "bytes": len(data), "sha256": hashlib.sha256(data).hexdigest()}
    if path.suffix in (".8xp", ".8xv", ".8xg"):
        if data[:8] != b"**TI83F*":
            raise ValueError(f"{path}: not a TI transport file")
        length = int.from_bytes(data[53:55], "little")
        if 55 + length + 2 != len(data) or sum(data[55:-2]) & 65535 != int.from_bytes(data[-2:], "little"):
            raise ValueError(f"{path}: invalid TI length or checksum")
        result["transport_checksum"] = "valid"
        if path.suffix in (".8xp", ".8xv"):
            result["archived"] = bool(data[69] & 0x80)
    if path.suffix == ".bin" and path.name == "CalcDayZ.bin":
        address = int.from_bytes(data[12:16], "big")
        if address != 0x8CFF0000:
            raise ValueError(f"{path}: invalid Hollyhock load address")
        result["load_address"] = hex(address)
    return result


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--build", type=Path, default=Path("build"))
    ap.add_argument("--output", type=Path)
    ap.add_argument("--ce-code-limit", type=int, help="optional hard limit; 64 KiB is an advisory optimization goal")
    ap.add_argument("--strict", action="store_true")
    args = ap.parse_args()
    report = {"hardware_fps": "not measured", "hardware_two_hour_session": "not measured", "targets": {}}
    targets = {"ce": ("CDZ.obj", 220, ["CDZ.8xp"]), "nspire": ("CalcDayZ.elf", 40, ["CalcDayZ.tns"]),
               "cg": ("CalcDayZ.elf", 42, ["CalcDayZ.g3a"]),
               "classpad": ("CalcDayZ.elf", 42, ["CalcDayZ.bin", "calcdayz.code"])}
    passed = True
    for name, (elf, machine, files) in targets.items():
        folder = args.build / name
        if not (folder / elf).exists():
            report["targets"][name] = {"built": False}
            passed = False
            continue
        measured = elf_sections(folder / elf)
        if measured["machine"] != machine:
            raise ValueError(f"{name}: unexpected ELF machine {measured['machine']}")
        measured["built"] = True
        measured["artifacts"] = [transport(folder / file) for file in files]
        if name == "ce":
            measured["artifacts"] += [transport(p) for p in sorted(folder.glob("CDZ.8xp.*.8xv"))]
            asset_files = sorted((folder / "assets").glob("*.8xv"))
            measured["asset_transport_bytes"] = sum(p.stat().st_size for p in asset_files)
            measured["asset_appvars"] = len(asset_files)
            runtime_files = sorted((folder / "dependencies").glob("*.8xg"))
            measured["runtime_libraries"] = [transport(p) for p in runtime_files]
            measured["runtime_library_bytes"] = sum(p.stat().st_size for p in runtime_files)
            catalog_files = sorted((folder / "data").glob("*.8xv"))
            measured["catalog_appvars"] = [transport(p) for p in catalog_files]
            measured["catalog_transport_bytes"] = sum(p.stat().st_size for p in catalog_files)
            measured["installation_bytes"] = measured["asset_transport_bytes"] + measured["runtime_library_bytes"] + measured["catalog_transport_bytes"] + sum(x["bytes"] for x in measured["artifacts"])
            measured["application_heap_allocations_in_source"] = 0
            measured["temporary_save_appvar_max_bytes"] = 4096
            measured["bss_and_save_buffer_bytes"] = measured["bss_bytes"] + 4096
            measured["linker_bss_heap_arena_bytes"] = 49152
            measured["stack_and_os_transient_peak"] = "requires emulator or device measurement"
            measured["optimization_goal"] = {"code_and_static_bytes": 65536, "met": measured["code_and_static_bytes"] <= 65536, "hard_limit": False}
            measured["limits"] = {"bss_and_heap": 49152, "installation": 2621440}
            measured["checks"] = {
                "bss_and_save_buffer": measured["bss_and_save_buffer_bytes"] <= 49152,
                "installation": bool(asset_files) and bool(runtime_files) and measured["installation_bytes"] <= 2621440,
                "assets_archived": bool(asset_files) and all(transport(p)["archived"] for p in asset_files),
                "catalog_archived": [p.name for p in catalog_files] == ["CDZDATA.8xv"] and all(transport(p)["archived"] for p in catalog_files),
                "catalog_matches_reviewed_items": len(catalog_files) == 1 and
                    ti_variables(catalog_files[0]).get("CDZDATA", b"")[2:] == compile_data(Path(__file__).resolve().parents[1]/"data/items.csv"),
                "executable_chunks_archived": all(p.get("archived", False) for p in measured["artifacts"]),
            }
            if args.ce_code_limit is not None:
                measured["limits"]["code_and_static"] = args.ce_code_limit
                measured["checks"]["code_and_static"] = measured["code_and_static_bytes"] <= args.ce_code_limit
            for path in asset_files:
                transport(path)
            measured["memory_map"] = ce_memory(folder / elf, measured, runtime_files)
            measured["checks"]["memory_map"] = measured["memory_map"]["passed"]
            passed &= measured["memory_map"]["passed"]
            passed &= all(measured["checks"].values())
        report["targets"][name] = measured
    report["static_checks_passed"] = passed
    output = json.dumps(report, indent=2) + "\n"
    if args.output:
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(output)
    print(output)
    if args.strict and not passed:
        raise SystemExit(1)


if __name__ == "__main__":
    main()
