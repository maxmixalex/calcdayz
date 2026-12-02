# Native platforms, builds and installation

CalcDayZ 1.0.0 uses the same C11 simulation, UI, renderer, asset decoder and save codec on all four calculator targets. Only display presentation, input, clocks and storage are platform specific. The desktop SDL2 executable runs this same code and supports capture and verification tools. PrimeARM is not a target.

All four native formats have been produced with the SDKs below. A successful cross-compile establishes architecture and packaging compatibility; device startup, sustained frame rate and battery/OS behavior still require the corresponding calculator or an emulator with an appropriate ROM. No calculator frame-rate claim is inferred from desktop timing.

## Pinned toolchains

| Target | SDK used | Compiler used for the final CI artifacts | Reproducibility pin |
| --- | --- | --- | --- |
| TI-84 Plus CE | [CE Toolchain v15.0](https://github.com/CE-Programming/toolchain/releases/tag/v15.0), CE Libraries v15.0 | Official LLVM/eZ80 compiler distributed in CEdev-Linux | Toolchain SHA256 `85f4794a617b134249a9cba8a084414e86e16d2a68377b1d72ace30c636dbdf9` |
| TI-Nspire CX | [Ndless SDK](https://github.com/ndless-nspire/Ndless) | `arm-none-eabi-gcc` 13.2.1, ARM926EJ-S | Ndless commit `37d61aa22762171ffc9b0abf2565f13d09aec70f` |
| Casio fx-CG10/20/50 | [fxSDK](https://gitea.planet-casio.com/Lephenixnoir/fxsdk) 2.11.0, [gint](https://gitea.planet-casio.com/Lephenixnoir/gint) 2.11.0 | `sh-elf-gcc` 14.1.0, SH4 without FPU | `manawyrm/fxsdk@sha256:95992227534aafd37904420aed135c24a12d3a47c589b6b44093dd1554dbc78d` |
| Casio ClassPad II | [Hollyhock-2 SDK](https://github.com/SnailMath/hollyhock-2) | Same big-endian `sh-elf-gcc` 14.1.0 | Hollyhock commit `19429c6a17039d7f9d2ea52ca6653e25ac59569b` |

The fxSDK image's [Dockerfile](https://github.com/Manawyrm/fxsdk-docker) builds the real SH toolchain, fxlibc, OpenLibm and gint. The digest pins the amd64 image used for the verified compiler/libraries. Hollyhock uses that SH compiler with its own SDK; it does not link against gint. Native ARM GCC packages can differ across distributions, so record `arm-none-eabi-gcc --version` when reproducing a build. CI pins the Ndless SDK revision and uses Ubuntu 24.04's ARM compiler package `15:13.2.rel1-2`; the final ELF confirms GCC 13.2.1. Earlier local confirmation used GCC 14.2.1. The final installation packages use the artifacts from the successful CI run recorded in [the verification report](verification.md).

`tools/install_sdk.sh` installs SDK files into a chosen directory, verifies CE download checksums, and refuses to silently replace an existing checkout at a different revision. It does not install operating-system packages. The CI workflow is `.github/workflows/build.yml`; build artifacts expire after one day.

## Prepare artwork once

The runtime does not load JavaScript or Construct 2 project data. Original artwork is transformed offline into one indexed CDZA pack; read [the asset notice](../assets/NOTICE.md) before distributing it. The reference source and the generated artwork have separate provenance from this repository's GPL code.

Install Python 3 and Pillow 13.0.0, then either provide an existing Original 1.4.1 directory or fetch the pinned reference:

```sh
python3 -m pip install Pillow==13.0.0
make assets ORIGINAL_DIR=/path/to/Original-1.4.1/original_docs
# Or, from the repository root:
bash tools/prepare_assets.sh /path/to/reference-checkout
```

The reference checkout is pinned to `NextDev65/MiniDayZ` commit `40ac9cf58af806e2d7c1c0638f6c3214042239b7`, and only `original_docs` is checked out. `tools/assets.py verify assets/calcdayz.cdza` validates the format, offsets, dimensions, frame encoding and metadata bounds. The installation packaging step separately checks artifact SHA-256 hashes against the measurement and chunk manifests. Recompile each target after regenerating assets: the palette and asset ID header are generated together with the pack.

## Desktop verification executable

On Debian/Ubuntu, install a C11 compiler, GNU make and `libsdl2-dev`:

```sh
make desktop test
build/desktop/calcdayz
build/desktop/calcdayz --width 384 --height 216
build/desktop/calcdayz --width 320 --height 528
build/desktop/calcdayz --headless --screen play --ticks 2000 --script --benchmark
build/desktop/calcdayz --headless --screen inventory --screenshot build/inventory.ppm
```

The interactive window scales with nearest-neighbor pixels. `--assets PATH` selects the pack, `--save-path PATH` selects the save, and `--save`/`--load` exercise the same streaming save codec. Screenshots are PPM files; Pillow can convert them to PNG. `make test` covers core mechanics, acceptance behavior, all three UI viewports, all nine scenarios, valid-checksum malformed-save rejection, CE save crash recovery and filesystem save recovery. The CE storage test runs the actual CE storage module against a modeled AppVar filesystem; it does not emulate the CE operating system.

## TI-84 Plus CE

```sh
bash tools/install_sdk.sh ce /path/to/sdk
export PATH="/path/to/sdk/CEdev/bin:$PATH"
make ce
```

The build automatically produces `build/ce/CDZ.8xp`, `build/ce/data/CDZDATA.8xv`, `build/ce/assets/CDZA0000.8xv` through the final numbered chunk, and `build/ce/dependencies/clibs.8xg`. When the compressed executable exceeds one TI variable, the toolchain also emits `CDZ.8xp.0.8xv`, `CDZ.8xp.1.8xv`, and so on (variable names `CDZ0`, `CDZ1`). Transfer **all** generated program chunks, the program, the **CDZDATA** catalog AppVar, **every** numbered asset AppVar and the CE Libraries group to the calculator's archive using TI Connect CE or an equivalent transfer tool. `tools/assets_ce.py` marks all asset AppVars archived. The ELF (`CDZ.obj`) and map are build evidence, not files to transfer.

Start `CDZ` with an assembly-capable launcher supported by your calculator's OS. OS versions that disable direct assembly execution need a compatible launcher; the game's package does not install or change one. The official [CE Libraries v15.0 release](https://github.com/CE-Programming/libraries/releases/tag/v15.0) also offers individual library files for transfer clients that do not unpack groups correctly. The group SHA256 is `450bdefb41fe263f8d2d161b7cf431bbf99711f2ef78f02f796d530ed12dfbf0`.

Artwork and item names remain in flash and are read through mapped AppVar pointers. The CDZDATA file holds the same 199 reviewed item definitions used by the other platforms. At startup its length, version, expected catalog signature, checksum and string offsets are validated; the 3,980-byte CE definition array is loaded into the existing BSS arena and its name pointers are refreshed after archive garbage collection. A missing or damaged catalog prevents startup. No game code is loaded as an overlay. Drawing uses graphx's two existing 76,800-byte LCD buffers. The game does not allocate a software framebuffer or a full artwork buffer on the CE. Saves alternate between banks `CDZSA00`–`CDZSA07` and `CDZSB00`–`CDZSB07`, with `CDZSAIDX`/`CDZSBIDX` metadata. Each data AppVar is at most 4,096 bytes and is archived before the next is created. Metadata is committed last; loading checks the current generation and then the previous generation if needed. Keep both generations to retain recovery.

### CE address and memory accounting

The CE build uses `-Oz`, `-fno-inline-functions`, and the toolchain's automatic frame-pointer bias to reduce repeated stack-address setup. The 64 KiB code/static target is an optimization goal, not a hard acceptance limit. The actual constraints are available program RAM, the 48 KiB BSS/heap arena, the installation budget and measured playability. Compression only reduces transfer/archive size; memory accounting uses the **decompressed ELF**.

| Half-open address range | Owner | Accounting |
| --- | --- | --- |
| `D00000`–`D052C6` | OS state / reserved lower memory | Not used by game storage |
| `D052C6`–`D112C6` | Game BSS and C heap arena | 49,152 bytes; actual BSS is measured from ELF, application code performs no heap allocation |
| `D112C6`–`D13FD8` | Private game stack | 11,538 bytes; `entry.s` sets SP explicitly and restores the original OS stack on return |
| `D13FD8`–`D1A87F` | Preserved OS stack / reserved area | Game stack does not grow into this area |
| `D1A87F` upward, below `D3FFFF` | Decompressed program, required library code and OS-managed temporary variables | Link-time and report-time capacity checks |
| `D40000`–`D52C00` | graphx LCD buffer A | 76,800 bytes in dedicated display memory |
| `D52C00`–`D65800` | graphx LCD buffer B | 76,800 bytes in dedicated display memory |

The entry wrapper refuses to switch stacks if the supplied OS SP overlaps the private stack. The standard SDK's `STACK_HIGH` symbol alone does not perform this switch. `platform/ce/memory.ld` additionally reserves up to 12,809 bytes for required shared-library code (GRAPHX 10,419; FILEIOC 2,306; KEYPADC 84), one 4,096-byte save AppVar and 8,192 bytes for VAT/OS data. LibLoad itself executes from archive and uses cursor-image MMIO scratch. `tools/artifact_report.py` checks the library trailer sizes and ELF imports against those assumptions, and fails if sections overlap or the budget crosses the user-RAM limit. Unrelated user RAM variables may need archiving; OS allocation checks remain authoritative.

`build/artifact-report.json` records exact current addresses, sizes, remaining margin and all native transport checksums. It also records that actual stack high-water usage, OS transient allocations, calculator FPS and the two-hour hardware session are not measured until a ROM/device run is available. The source-derived reservation is not presented as a measured runtime peak.

## TI-Nspire CX / Ndless

Install `gcc-arm-none-eabi`, embedded newlib and C++ headers, `g++`, `make`, `libboost-program-options-dev` and `zlib1g-dev`. On Debian/Ubuntu the embedded header packages are `libnewlib-arm-none-eabi` and `libstdc++-arm-none-eabi-dev`.

```sh
bash tools/install_sdk.sh nspire /path/to/sdk
export PATH="/path/to/sdk/Ndless/ndless-sdk/bin:$PATH"
make nspire
```

Transfer both `build/nspire/CalcDayZ.tns` and `build/nspire/calcdayz.cdza.tns` into the **same document folder**. Open `CalcDayZ.tns` on a color TI-Nspire CX with an Ndless installation compatible with that device and OS. The backend rejects monochrome models. It uses the real Ndless LCD API at 320×240 RGB565, one 153,600-byte framebuffer, and a heap copy of the asset pack. The second CX SP804 channel supplies elapsed time; its prior configuration is restored on exit.

Saves are `calcdayz.sav.tns` and a recovery generation `calcdayz.bak.tns` in that folder; `calcdayz.tmp.tns` is transient. A replacement is closed before the previous save is rotated. The program loads the backup if the primary is missing or fails validation.

## Casio fx-CG10/20/50 / fxSDK + gint

With a working fxSDK/gint installation in `PATH`, run `make cg`. To use the pinned build image instead:

```sh
docker run --rm -v "$PWD:/src" -w /src \
  manawyrm/fxsdk@sha256:95992227534aafd37904420aed135c24a12d3a47c589b6b44093dd1554dbc78d \
  bash -lc 'export PATH="/root/.local/bin:/root/.local/share/fxsdk/sysroot/bin:$PATH"; make cg'
```

Copy `build/cg/CalcDayZ.g3a` and `build/cg/calcdayz.cdza` to the calculator's storage root. Launch CalcDayZ from the add-in menu. The hardware LCD is 396×224; the specified 384×216 game viewport is centered with six-pixel horizontal and four-pixel vertical margins. gint owns presentation and its VRAM. Artwork is streamed from storage through a 4 KiB cache, rather than copied into the small application heap. Save files are `calcdayz.sav` and `calcdayz.bak` at the storage root. Timing uses gint's RTC ticks with midnight wrap handling.

## Casio ClassPad II / Hollyhock-2

Use a big-endian SH compiler and the pinned Hollyhock SDK:

```sh
export PATH="/path/to/sh-toolchain/bin:$PATH"
bash tools/install_sdk.sh classpad /path/to/sdk
make classpad CROSS=sh-elf- SDK_DIR=/path/to/sdk/hollyhock-2/sdk
```

The same pinned fxSDK image can supply the compiler for these commands. The backend uses Hollyhock-2's ClassPad II OS **02.01.2000** SDK addresses; it does not claim compatibility with other firmware revisions. Install Hollyhock-2 according to its upstream instructions, then copy **all three** files to the flash storage root: `CalcDayZ.bin`, `calcdayz.code`, and `calcdayz.cdza` from `build/classpad`. Launch `CalcDayZ.bin` in Hollyhock.

The small `.bin` is an actual Hollyhock bootstrap, which reads `calcdayz.code` into the OS VRAM-backup work area at `8C052800`. The linker bounds code and static state to `8C0A5000`. The backend deliberately uses a heap-owned copy of the previous screen: calling Hollyhock's usual `calcInit()`/`LCD_VRAMBackup()` would overwrite the code image. This arrangement follows the documented memory usage of the existing [CPDoom port](https://github.com/diddyholz/CPDoom). The game draws directly to the 320×528 LCD VRAM, allocates the asset pack plus 337,920 bytes for screen restoration, and releases them on exit. Save names are `calcdayz.sav`, `calcdayz.bak` and transient `calcdayz.tmp` in `\\fls0\`.

Hollyhock's event API supplies touch coordinates; the SH7305 RTC provides actual elapsed time without reconfiguring OS timer interrupts. Touch panels support menu selection, the movement pad and action buttons. Keyboard controls remain available throughout.

## Controls

The same action can have different physical keys by target. Confirm also interacts with nearby objects while playing. Back opens/closes a menu; use the explicit exit chord to return to the calculator OS.

| Action | Desktop | TI-Nspire CX | TI-84 Plus CE | Casio CG | ClassPad II |
| --- | --- | --- | --- | --- | --- |
| Move / menu navigation | Arrows or WASD | Arrows | Arrows | Arrows | Arrows / touch pad |
| Confirm / interact | Enter / E | Enter / E | Enter | EXE | EXE |
| Fire / selected item action | Space | Space | 2nd | Shift | Z |
| Melee | F | F | 4 | 4 | X |
| Sneak | Ctrl | Ctrl | 7 | 7 | 7 |
| Reload | R | R | 5 | 5 | Y |
| Switch weapon / inventory focus | X | X | 0 | 0 | 0 |
| Inventory | I / Tab | I | Y= | F1 | Keyboard |
| Craft | C | C | Window | F2 | 1 |
| Map | M | M | Zoom | F3 | 2 |
| Perks | P | P | Trace | F4 | 3 |
| Save | F5 | S | Graph | F5 | 4 |
| Load | F9 / title menu | L / title menu | Title menu | Title menu | 5 / title menu |
| Help | H / F1 | H | Mode | F6 | 6 |
| Drop | Q | Q | Del | Del | Backspace |
| Back / pause | Escape | Esc | Clear | Exit | Clear |
| Exit to OS | Window close / quit menu | Ctrl+Esc | 2nd+Clear | Shift+Exit | Shift+Clear |

In Breach, the Melee key starts the next wave when the arena is ready; touch the displayed start-wave control on ClassPad II. Normal movement does not have a manual sprint action. Energy drinks supply the original temporary speed boost.

The fixed simulation step is 20 Hz and drawing is paced from measured clocks. At most five missed simulation steps are caught up; long saves or suspended execution do not fast-forward survival indefinitely. Whether a target renders every 50 ms under the required entity workload must be established on that target, including archive save/garbage-collection behavior.
