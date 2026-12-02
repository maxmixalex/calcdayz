#!/usr/bin/env python3
"""Record deterministic desktop demos and encode lossless native-palette GIFs.

Uses the actual C game, UI and renderer through tools/record_demo.c. No SDL,
calculator ROM, original JavaScript runtime, or generated imagery is involved.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import shlex
import struct
import subprocess

from PIL import Image, __version__ as pillow_version

ROOT = Path(__file__).resolve().parents[1]
SCENES = ("combat", "craft", "portrait")
FRAME_MS = 50


def digest(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def palette_from_pack(path: Path) -> Image.Image:
    with path.open("rb") as stream:
        header = stream.read(32)
        if header[:4] != b"CDZA" or struct.unpack_from("<H", header, 4)[0] != 2:
            raise ValueError("A compiled CDZA v2 artwork pack is required")
        colors = struct.unpack("<256H", stream.read(512))
    rgb = []
    for color in colors:
        rgb.extend(((color >> 11) * 255 // 31,
                    ((color >> 5) & 63) * 255 // 63,
                    (color & 31) * 255 // 31))
    palette = Image.new("P", (1, 1))
    palette.putpalette(rgb)
    return palette


def verify_gif(path: Path, originals: list[Path]) -> dict:
    """Check every displayed GIF pixel and its timing against all source ticks."""
    original_index = 0
    duration = 0
    pixels = hashlib.sha256()
    with Image.open(path) as gif:
        if gif.info.get("loop") != 0:
            raise ValueError(f"{path}: expected a repeating demonstration")
        count, size = gif.n_frames, gif.size
        for index in range(count):
            gif.seek(index)
            delay = gif.info.get("duration", 0)
            if delay < FRAME_MS or delay % FRAME_MS:
                raise ValueError(f"{path}: frame {index} breaks the 20 Hz timeline")
            shown = gif.convert("RGB").tobytes()
            for _ in range(delay // FRAME_MS):
                if original_index >= len(originals):
                    raise ValueError(f"{path}: extra playback frames")
                with Image.open(originals[original_index]) as original:
                    if original.size != size:
                        raise ValueError(f"{path}: dimensions differ at source frame {original_index}")
                    expected = original.convert("RGB").tobytes()
                if shown != expected:
                    raise ValueError(f"{path}: pixels differ at source frame {original_index}")
                pixels.update(expected)
                original_index += 1
            duration += delay
    if original_index != len(originals):
        raise ValueError(f"{path}: missing playback frames")
    return {"width": size[0], "height": size[1], "recorded_frames": len(originals),
            "gif_frames": count, "duration_ms": duration, "simulation_hz": 20,
            "frame_pixels_sha256": pixels.hexdigest(),
            "pixels_and_timing_match_capture": True,
            "bytes": path.stat().st_size, "sha256": digest(path.read_bytes())}


def encode_scene(scene: str, captures: Path, output: Path, palette: Image.Image,
                 verify_only: bool) -> dict:
    paths = sorted((captures / scene).glob("frame-*.ppm"))
    if not paths:
        raise ValueError(f"No recorded frames in {captures / scene}")
    destination = output / (scene + ".gif")
    if not verify_only:
        frames = []
        size = None
        colors = palette.getpalette()
        lookup = {bytes(colors[i:i+3]): i // 3 for i in range(0, 768, 3)}
        for path in paths:
            with Image.open(path) as image:
                rgb = image.convert("RGB")
            if size is None:
                size = rgb.size
            if rgb.size != size:
                raise ValueError(f"Frame dimensions changed in {scene}")
            # Pillow's nearest-color lookup may approximate close palette
            # entries. Exact RGB keys preserve every original renderer pixel.
            data = rgb.tobytes()
            try:
                pixels = bytes(lookup[data[i:i+3]] for i in range(0, len(data), 3))
            except KeyError as error:
                raise ValueError(f"{path}: color outside the renderer palette") from error
            indexed = Image.frombytes("P", size, pixels)
            indexed.putpalette(colors)
            frames.append(indexed)
        frames[0].save(destination, save_all=True, append_images=frames[1:],
                       duration=FRAME_MS, loop=0, disposal=1, optimize=False)
    result = verify_gif(destination, paths)
    log = captures / scene / "frames.csv"
    if log.exists():
        result["input_log_sha256"] = digest(log.read_bytes())
    print(f"{scene}: {result['width']}x{result['height']}, "
          f"{result['duration_ms'] / 1000:g}s, {result['bytes']} bytes; "
          "every pixel and display interval verified")
    return result


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--captures", type=Path, default=Path("build/readme-captures"))
    parser.add_argument("--output", type=Path, default=Path("docs/media"))
    parser.add_argument("--assets", type=Path, default=Path("assets/calcdayz.cdza"))
    parser.add_argument("--reuse-frames", action="store_true",
                        help="encode an existing deterministic recording")
    parser.add_argument("--verify-only", action="store_true",
                        help="compare existing GIFs with their captured PPM frames")
    args = parser.parse_args()
    captures = (ROOT / args.captures).resolve()
    output = (ROOT / args.output).resolve()
    assets = (ROOT / args.assets).resolve()
    captures.mkdir(parents=True, exist_ok=True)
    output.mkdir(parents=True, exist_ok=True)
    sources = sorted(ROOT.glob("src/core/*.c")) + sorted(ROOT.glob("src/render/*.c"))
    recorder = ROOT / "tools/record_demo.c"
    if not args.reuse_frames and not args.verify_only:
        compiler = shlex.split(os.environ.get("CC", "cc"))
        executable = captures / "record_demo"
        subprocess.run(compiler + ["-std=c11", "-O2", "-Wall", "-Wextra", "-Wpedantic",
                                  "-Iinclude", *map(str, sources), str(recorder), "-o", str(executable)],
                       cwd=ROOT, check=True)
        subprocess.run([str(executable), str(captures), str(assets)], cwd=ROOT, check=True)
    palette = palette_from_pack(assets)
    clips = {scene: encode_scene(scene, captures, output, palette, args.verify_only)
             for scene in SCENES}
    if args.verify_only:
        return
    recording_path = captures / "metadata.json"
    recording = json.loads(recording_path.read_text()) if recording_path.exists() else {}
    inputs = sources + [recorder] + sorted(ROOT.glob("include/cdz/*.h")) + \
        sorted(ROOT.glob("src/core/*.inc")) + sorted(ROOT.glob("src/render/*.inc"))
    manifest = {
        "capture": "Actual shared C renderer on desktop with deterministic prepared scenes",
        "recording": recording,
        "pillow_version": pillow_version,
        "artwork_pack_sha256": digest(assets.read_bytes()),
        "source_files": {p.relative_to(ROOT).as_posix(): digest(p.read_bytes()) for p in inputs},
        "clips": clips,
    }
    (output / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")


if __name__ == "__main__":
    main()
