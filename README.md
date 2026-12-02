# CalcDayZ

[简体中文](README.zh-CN.md)

CalcDayZ is a native C11 reimplementation of **Mini DAYZ Original 1.4.1** for color graphing calculators. A deterministic survival simulation, an indexed sprite renderer and a shared input-driven interface run through four native SDK backends. The desktop SDL2 build uses the same game and UI for development and verification.

| Target | Native SDK | Display | Program format |
| --- | --- | --- | --- |
| TI-Nspire CX family | Ndless | 320 × 240 | `.tns` |
| Casio fx-CG10 / fx-CG20 / fx-CG50 | fxSDK + gint | 384 × 216 | `.g3a` |
| TI-84 Plus CE family | CE Toolchain | 320 × 240 | `.8xp` + archived AppVars |
| Casio ClassPad II | Hollyhock 2 | 320 × 528 | bootstrap `.bin` + native code |

## Playing

Explore the coast, villages, forests, farms and military sites; collect supplies and clothing; manage blood, food, water, temperature and injuries; fight infected, wildlife and survivors; craft and maintain equipment; build a camp; and repair a boat to reach the next island. The catalog contains 199 Original item IDs (the save-reset mushroom is excluded), including 37 ranged weapons, with separate primary, sidearm and melee equipment slots.

The interface includes character and scenario selection, inventory and equipment, crafting, perks, the island map, survival records, help, pause, save and continue. Inventory, crafting, perks and map screens keep the simulation running. Pause and options freeze it.

**Calculator installation, dependencies and button mappings:** [platform guide](docs/platforms.md).

**Build and measurement results:** [verification record](docs/verification.md).

## Desktop quick start

Install a C11 compiler, Make, Python 3, Pillow and SDL2 development headers. Supply an extracted copy of the Original 1.4.1 resource directory containing `data.js`, `images/` and the localization XML files:

```sh
python3 -m pip install Pillow==13.0.0
make assets ORIGINAL_DIR=/path/to/original_docs
make desktop
./build/desktop/calcdayz
```

The asset importer validates the reference version and converts images into `assets/calcdayz.cdza`. It does not install or run the original JavaScript engine.

| Desktop input | Action |
| --- | --- |
| Arrows / W A S D | Move or navigate |
| Space | Fire; context action where indicated |
| E | Interact; inventory actions |
| F | Melee attack |
| R / X | Reload / switch weapon or equipment view |
| I or Tab / C / M / P | Inventory / crafting / map / perks |
| Enter / Esc | Confirm / back or pause |
| Q | Drop selected item |
| F5 / F9 | Save / load |
| H or F1 | Survival guide |

Use the on-screen hints for context-specific actions. The portrait backend also exposes touch controls.

## Building and checking

```sh
python3 tools/catalog.py --check
make test
make desktop
make ce
make nspire
make cg
make classpad
```

Native targets require their corresponding SDKs. The [platform guide](docs/platforms.md) records exact toolchain revisions, setup and deployment commands. The [architecture document](docs/architecture.md) explains the simulation, renderer, world representation and storage contract.

For a repeatable desktop run and a lossless screenshot:

```sh
./build/desktop/calcdayz --headless --screen play --ticks 1200 --script \
  --seed 42 --width 320 --height 240 --screenshot build/play.ppm
```

`--benchmark` measures the selected host process. Its result must not be labeled calculator FPS. Core endurance tests measure simulated time, separately from elapsed time on a calculator.

## Original reference and assets

The reference is Original 1.4.1 in [`NextDev65/MiniDayZ`](https://github.com/NextDev65/MiniDayZ/tree/40ac9cf58af806e2d7c1c0638f6c3214042239b7/original_docs), pinned to commit `40ac9cf58af806e2d7c1c0638f6c3214042239b7`. The Plus and Reloaded directories are not inputs. [Reference notes](docs/reference.md) document conversion, numerical units and source-derived weapon rules.

The C sources in this repository are covered by [GPL-3.0](LICENSE). Mini DAYZ names and original artwork remain the property of their respective owners. Original PNGs, converted artwork packs and the Construct runtime are not embedded in this source repository. See [third-party notices](THIRD_PARTY_NOTICES.md).
