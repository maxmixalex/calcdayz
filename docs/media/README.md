# Recorded demonstrations

These GIFs capture CalcDayZ's actual shared C renderer on desktop. A deterministic
recording driver prepares the starting scenes, sends normal UI inputs through
`cdz_ui_input()`, and captures `cdz_render()` after every 20 Hz simulation tick.
They demonstrate the implemented game and interface; they are not calculator or
emulator recordings. Device performance is tracked in the
[verification record](../verification.md).

| Clip | Native size | Demonstration |
| --- | --- | --- |
| [combat.gif](combat.gif) | 320×240 | Moving through the world and fighting infected |
| [craft.gif](craft.gif) | 320×240 | Inventory, item actions and a timed crafting result |
| [portrait.gif](portrait.gif) | 320×528 | Portrait play area, touch controls and interface navigation |

The GIFs preserve the renderer's fixed 256-color palette and native pixels.
Each captured tick lasts 50 ms. Identical consecutive frames can share one GIF
frame with a longer delay. The encoder decodes the completed GIF and compares
every displayed pixel and interval against the captured frames. No interpolation,
repainted game elements or generated imagery is used.

## Reproduce from the repository

Prepare the Original 1.4.1 artwork pack as described in the
[platform guide](../platforms.md), then run from the repository root:

```sh
python3 -m pip install Pillow==13.0.0
python3 tools/record_readme.py
```

This builds `tools/record_demo.c` with the same `src/core/` and `src/render/`
sources used by the game. The compiler is `cc` by default and can be selected
with `CC`. The driver writes raw PPM frames, input/state logs and scene metadata
to `build/readme-captures/`; only the GIFs and their manifest belong in this
documentation directory.

To re-encode existing frames or independently check the current GIFs:

```sh
python3 tools/record_readme.py --reuse-frames
python3 tools/record_readme.py --verify-only
```

[manifest.json](manifest.json) records scene metadata, dimensions, exact duration,
the artwork-pack checksum, source-file checksums, input-log checksums, GIF
checksums and the pixel/timing verification result. It contains no device-FPS
measurement.

## Presentation and artwork

The README presentation follows the captioned, three-column native-resolution
GIF tables in [nZATO](https://github.com/zyf722/nZATO) and
[nSpire / Slay the Nspire 2](https://github.com/maxmixalex/slay-the-nspire-2).
Their images are not copied into CalcDayZ.

The captured Mini DAYZ artwork belongs to its original creators and rights
holders. These documentation recordings do not relicense that artwork and are
distinct from the external resource pack. See the
[artwork provenance notice](../../assets/NOTICE.md).

## 中文说明

这些动图由实际共享 C 渲染器在桌面生成，起始场景预先设置，后续操作通过游戏的
正常输入和 UI 路径执行。它们不是计算器实机或模拟器录屏。每个模拟帧对应 50 毫秒，
编码后逐帧核对像素与时长，保留原生分辨率和调色板。上方命令可完整复现；原始帧和
输入日志位于 `build/readme-captures/`，本目录仅保存说明动图与来源清单。画面中的原版
美术仍归其权利人所有。
