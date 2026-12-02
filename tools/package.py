#!/usr/bin/env python3
"""Create verified, reproducible per-platform installation archives."""

import argparse
import hashlib
import json
import subprocess
import zipfile
from pathlib import Path

from artifact_report import transport


TARGETS = {
    "nspire": {
        "title": "TI-Nspire CX / Ndless",
        "files": ["CalcDayZ.tns", "calcdayz.cdza.tns"],
        "instructions": "Install the Ndless version appropriate for your operating system.\n"
        "Transfer CalcDayZ.tns and calcdayz.cdza.tns into the same Documents folder.\n"
        "Open CalcDayZ.tns. Saves are kept beside the program.\n\n"
        "安装与系统版本相符的 Ndless，将两个 .tns 文件放在同一文档目录，打开 CalcDayZ.tns。\n",
    },
    "cg": {
        "title": "Casio fx-CG10 / fx-CG20 / fx-CG50",
        "files": ["CalcDayZ.g3a", "calcdayz.cdza"],
        "instructions": "Copy CalcDayZ.g3a and calcdayz.cdza to the root of calculator storage.\n"
        "Safely disconnect USB storage and start CalcDayZ from the main menu.\n\n"
        "将两个文件复制到计算器存储根目录，安全断开 USB，再从主菜单启动 CalcDayZ。\n",
    },
    "ce": {
        "title": "TI-84 Plus CE / CE libraries",
        "files": ["CDZ.8xp", "dependencies/clibs.8xg", "data/CDZDATA.8xv"],
        "instructions": "Transfer CDZ.8xp, any CDZ.8xp.*.8xv program chunks, clibs.8xg, data/CDZDATA.8xv\n"
        "and EVERY .8xv file from assets/.\n"
        "Keep program chunks, CDZDATA, all CDZA* and library AppVars archived. Run program CDZ.\n"
        "Use a native-program launcher compatible with your calculator OS when required.\n"
        "CDZSA*/CDZSB* AppVars hold the two save generations and their commit indexes.\n\n"
        "传输 CDZ.8xp、全部 CDZ.8xp.*.8xv 程序分块、clibs.8xg、data/CDZDATA.8xv 及 assets/ 下全部 .8xv；AppVar 保持归档。\n"
        "根据系统版本使用支持原生程序的启动方式，运行 CDZ。存档变量请勿作为素材删除。\n",
    },
    "classpad": {
        "title": "Casio ClassPad II / Hollyhock 2",
        "files": ["CalcDayZ.bin", "calcdayz.code", "calcdayz.cdza"],
        "instructions": "Use ClassPad II OS 02.01.2000 and install Hollyhock 2.\n"
        "Copy all three files to the flash-storage root.\n"
        "Launch CalcDayZ.bin through Hollyhock 2. calcdayz.code and calcdayz.cdza must remain beside it.\n\n"
        "本版本使用 OS 02.01.2000；安装 Hollyhock 2，将三个文件放到闪存根目录，启动 CalcDayZ.bin。\n",
    },
}


def add_bytes(archive, name, data):
    entry = zipfile.ZipInfo(name, date_time=(1980, 1, 1, 0, 0, 0))
    entry.compress_type = zipfile.ZIP_DEFLATED
    entry.external_attr = 0o100644 << 16
    archive.writestr(entry, data, compresslevel=9)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--target", choices=["all", *TARGETS], default="all")
    parser.add_argument("--version", default="1.0.0")
    parser.add_argument("--build", type=Path, default=Path("build"))
    parser.add_argument("--output", type=Path, default=Path("dist"))
    args = parser.parse_args()
    if not args.version or any(c not in "0123456789.-abcdefghijklmnopqrstuvwxyz" for c in args.version):
        parser.error("Version must be an ASCII release identifier")
    root = Path(__file__).resolve().parents[1]
    build = (root / args.build).resolve()
    output = (root / args.output).resolve()
    report = json.loads((build / "artifact-report.json").read_text())
    if not report.get("static_checks_passed"):
        raise SystemExit("A passing native artifact report is required")
    commit = subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=root, text=True).strip()
    pack_hash = hashlib.sha256((root / "assets/calcdayz.cdza").read_bytes()).hexdigest()
    output.mkdir(parents=True, exist_ok=True)
    selected = list(TARGETS) if args.target == "all" else [args.target]
    for target in selected:
        spec = TARGETS[target]
        folder = build / target
        files = [folder / name for name in spec["files"]]
        if target == "ce":
            files += sorted(folder.glob("CDZ.8xp.*.8xv"))
            asset_files = sorted((folder / "assets").glob("*.8xv"))
            if not asset_files:
                raise SystemExit("CE asset AppVars are missing")
            asset_manifest = json.loads((folder / "assets/assets-manifest.json").read_text())
            expected_parts = {part["name"] + ".8xv": part["sha256"] for part in asset_manifest["parts"]}
            if asset_manifest["pack_sha256"] != pack_hash or set(expected_parts) != {p.name for p in asset_files}:
                raise SystemExit("CE asset chunks do not match the current artwork pack")
            if any(hashlib.sha256(p.read_bytes()).hexdigest() != expected_parts[p.name] for p in asset_files):
                raise SystemExit("A CE asset chunk is stale or damaged")
            files += asset_files
        else:
            asset_name = "calcdayz.cdza.tns" if target == "nspire" else "calcdayz.cdza"
            if hashlib.sha256((folder / asset_name).read_bytes()).hexdigest() != pack_hash:
                raise SystemExit(f"{target} artwork does not match the current pack")
        for path in files:
            if not path.is_file():
                raise SystemExit(f"Required installation file is missing: {path}")
            transport(path)
        if not report["targets"].get(target, {}).get("built"):
            raise SystemExit(f"No verified native target: {target}")
        measured = json.loads(json.dumps(report["targets"][target]))
        for artifact in measured["artifacts"] + measured.get("runtime_libraries", []) + measured.get("catalog_appvars", []):
            path = folder / Path(artifact["file"]).name
            if not path.exists():
                path = folder / "dependencies" / Path(artifact["file"]).name
            if not path.exists():
                path = folder / "data" / Path(artifact["file"]).name
            if not path.exists() or hashlib.sha256(path.read_bytes()).hexdigest() != artifact["sha256"]:
                raise SystemExit(f"Native artifact differs from its verified report: {path}")
            artifact["file"] = path.name if path.parent.name == "dependencies" else path.relative_to(folder).as_posix()
        if target == "ce":
            installed = sum(path.stat().st_size for path in files)
            if measured["installation_bytes"] != installed:
                raise SystemExit("CE installation sizes differ from the verified report")
        members = {}
        for path in files:
            name = path.name if path.parent.name == "dependencies" else path.relative_to(folder).as_posix()
            members[name] = path.read_bytes()
        for name in ["LICENSE", "README.md", "README.zh-CN.md", "THIRD_PARTY_NOTICES.md", "assets/NOTICE.md",
                     "docs/platforms.md", "docs/verification.md", "docs/native-artifacts.json", "docs/test-results.txt",
                     "docs/reference.md", "docs/architecture.md", "data/headshot_reference.json"]:
            members[name] = (root / name).read_bytes()
        # Keep README demonstrations and their provenance available offline.
        for path in sorted((root / "docs/media").rglob("*")):
            if path.is_file() and path.suffix.lower() in {".gif", ".md", ".json"}:
                members[path.relative_to(root).as_posix()] = path.read_bytes()
        members["INSTALL.txt"] = ("CalcDayZ " + args.version + " — " + spec["title"] + "\n\n" +
                                  spec["instructions"] + "\nControls and requirements: docs/platforms.md\n"
                                  "Source: https://github.com/maxmixalex/calcdayz\n").encode("utf-8")
        manifest = {
            "version": args.version, "target": target, "source_commit": commit,
            "measurement": measured,
            "files": {name: {"bytes": len(data), "sha256": hashlib.sha256(data).hexdigest()}
                      for name, data in sorted(members.items())},
        }
        members["manifest.json"] = (json.dumps(manifest, indent=2) + "\n").encode()
        checksum = "".join(f"{hashlib.sha256(data).hexdigest()}  {name}\n" for name, data in sorted(members.items()))
        members["SHA256SUMS"] = checksum.encode()
        destination = output / f"calcdayz-{args.version}-{target}.zip"
        with zipfile.ZipFile(destination, "w") as archive:
            for name, data in sorted(members.items()):
                add_bytes(archive, name, data)
        with zipfile.ZipFile(destination) as archive:
            if archive.testzip() is not None or set(archive.namelist()) != set(members):
                raise SystemExit(f"Archive verification failed: {destination}")
        print(json.dumps({"file": str(destination), "bytes": destination.stat().st_size,
                          "sha256": hashlib.sha256(destination.read_bytes()).hexdigest()}))


if __name__ == "__main__":
    main()
