#!/usr/bin/env python3
"""Place the CE item table and names in a checked, archived data AppVar."""
import argparse
import csv
import hashlib
import json
import struct
import subprocess
from pathlib import Path


def compile_data(source):
    rows = list(csv.DictReader(source.open(encoding="utf-8", newline="")))
    identifiers = [int(row["id"]) for row in rows]
    if len(rows) != 199 or identifiers != sorted(set(identifiers)) or 97 in identifiers:
        raise ValueError("Expected the reviewed 199-item catalog")
    records, names = bytearray(), bytearray()
    for row in rows:
        offset = 16 + 18 * len(rows) + len(names)
        records += struct.pack("<4H8B2b", offset, *(int(row[key]) for key in (
            "id", "flags", "ammo", "equip", "stack", "damage", "range", "capacity",
            "warmth", "armor", "delay", "food", "water")))
        names += row["name"].encode("ascii") + b"\0"
    payload = records + names
    value = 2166136261
    for byte in payload:
        value = ((value ^ byte) * 16777619) & 0xffffffff
    return struct.pack("<4sHHII", b"CDZD", 1, len(rows), 16 + len(payload), value) + payload


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, default=Path("data/items.csv"))
    parser.add_argument("--output", type=Path, default=Path("build/ce/data"))
    parser.add_argument("--convbin", default="convbin")
    parser.add_argument("--raw-only", action="store_true")
    args = parser.parse_args()
    data = compile_data(args.source)
    signature = Path(__file__).resolve().parents[1] / "include/cdz/catalog_signature.h"
    expected_hash = struct.unpack_from("<I", data, 12)[0]
    header = ("/* Generated with the reviewed item catalog. */\n"
                         "#ifndef CDZ_CATALOG_SIGNATURE_H\n#define CDZ_CATALOG_SIGNATURE_H\n"
                         f"#define CDZ_CATALOG_DATA_BYTES {len(data)}u\n"
                         f"#define CDZ_CATALOG_DATA_HASH 0x{expected_hash:08x}UL\n#endif\n")
    if not signature.exists() or signature.read_text() != header:
        signature.write_text(header)
    args.output.mkdir(parents=True, exist_ok=True)
    raw = args.output / "CDZDATA.bin"
    raw.write_bytes(data)
    if args.raw_only:
        return
    target = args.output / "CDZDATA.8xv"
    subprocess.run([args.convbin, "-j", "bin", "-k", "8xv", "-r", "-n", "CDZDATA",
                    "-i", str(raw), "-o", str(target), "-l", "1"], check=True)
    manifest = {"name": "CDZDATA", "items": 199, "archived": True,
                "source_sha256": hashlib.sha256(args.source.read_bytes()).hexdigest(),
                "payload_sha256": hashlib.sha256(data).hexdigest(),
                "file_sha256": hashlib.sha256(target.read_bytes()).hexdigest(),
                "payload_bytes": len(data), "transfer_bytes": target.stat().st_size}
    (args.output / "catalog-manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")
    print(f"Created archived CDZDATA: {len(data)} payload / {target.stat().st_size} transfer bytes")


if __name__ == "__main__":
    main()
