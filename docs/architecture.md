# Architecture

## Runtime boundaries

`include/cdz/game.h` is the game model contract. `src/core/` owns simulation and content rules; `src/render/` owns bitmap drawing and screen navigation; `platform/common/runtime.c` drives the application; one `platform/` backend supplies display, keys, timing and storage. The same core and UI are compiled into every target.

The game model uses fixed-capacity plain C structures, integer arithmetic and a deterministic random generator. It performs no allocation and calls no operating-system APIs. Content definitions are immutable tables. Mutable state, including inventory, entities, loot, structures, exploration and progression, belongs to `CdzGame`.

A platform calls `cdz_app_step()` once for each 50 ms simulation step. `cdz_ui_input()` dispatches the current screen and advances gameplay when appropriate; callers must not advance the model a second time. Rendering reads state and does not generate gameplay randomness. Input held across ticks and input edges are handled separately so opening a menu does not repeat an action every frame.

## World and coordinates

The overworld has 16 × 16 logical locations. Each location spans 32 × 32 collision tiles, giving a 512 × 512 playable grid. One collision tile represents 32 source pixels and is drawn at 16 pixels. Thus a location spans 1,024 source pixels, quantized from the original map generator’s 1,000-pixel placement interval. A Q6 tile coordinate stores 64 substeps per collision tile in a 16-bit position.

A 128 × 128 coarse terrain array supplies a bounded backing store. Location templates and building footprints provide finer collision geometry through `cdz_tile()`. Consumers use the query and exploration APIs rather than interpreting the coarse array as the full world. Buildings have traversable interiors and doors; rendering selects roof or interior artwork according to the player’s position. Static geography is separate from the active entity, ground-loot and player-built structure pools.

Source movement defaults are 100 source pixels/second, or 110 with the movement perk. An energy drink raises this to 125/135 for ten seconds. Integer phase alternation represents half-step speeds without floating point. Procedural generation uses the saved seed; gameplay randomness uses the saved generator state.

## Content

`data/items.csv` contains 199 playable source item IDs, excluding mushroom 97, and reviewed gameplay parameters. `data/attachments.csv` records the ten attachment types and compatible weapon IDs. `data/weapon_reference.json` contains all 37 ranged weapons’ reload and dispersion constants, and `data/ballistics.json` supplies projectile speed, range and noise. `tools/catalog.py` validates these inputs and produces compact C initializers. `--check` detects generated tables that no longer match their inputs.

A `CdzItem` stores identity, stack quantity, condition, loaded ammunition and packed attachment state. Primary, sidearm and melee equipment remain independent. Attachment scope, muzzle and belt slots occupy disjoint bits; the remaining bit records composite-arrow ammunition. Firearm delays use centiseconds, reloads use 20 Hz ticks, and dispersion tables use quarter degrees.

The original event representation is read only by offline inspection tools. No JavaScript, Construct object model, event interpreter or source `data.js` is linked into a native program.

## Rendering and assets

`CdDraw` supplies clipped rectangle fills and indexed scanline spans. The core and renderer own no framebuffer. The backend chooses the display representation: indexed graphics on the CE, or RGB565 on the other targets. Native display dimensions are passed to the shared screen layout.

`tools/assets.py` reads Original 1.4.1 sprite sheets and animation rectangles, creates a shared indexed palette and encodes frames into a seekable `CDZA` pack. Local palettes and sparse encoding reduce storage for small sprites. The generated manifest records source image identity, animation/frame mapping and integrity information. Equipment mapping uses original object IDs and item instance variables rather than guessed clothing order.

`CdzAssets.read` separates pack decoding from storage. Desktop, Nspire and ClassPad can provide memory-backed reads; the CG backend caches file blocks; the CE backend exposes archived AppVar chunks. Sprite decoding uses bounded buffers. Model state is independent of display buffers, asset storage and operating-system allocations.

CDZA version 2 also stores animation, equipment and building mapping tables in the resource pack. A fixed 16-record metadata cache occupies 385 bytes; the decoder stores 12 bytes of table offsets. An eight-tile terrain cache occupies 2,050 bytes. Moving metadata into the pack preserves every frame ID, directory entry, palette color and encoded sprite pixel.

## Persistence

The save codec writes explicit little-endian fields and checksums, not a compiler-specific raw struct. Readers validate the complete input before changing the live game. A short read, damaged checksum, unsupported version or invalid model state returns an error and preserves the existing session. Small streaming buffers avoid allocating another complete game state on constrained targets.

Platform storage adds a commit protocol around the codec. File-backed targets preserve a recoverable backup when replacing a save. The CE uses two alternating generations of archived chunks and commits its index last, so an incomplete replacement leaves the preceding generation addressable. Storage errors are returned to the shared UI.

## Verification boundaries

Core tests exercise rules and invariants; acceptance tests exercise catalog consistency, map reachability, deterministic stepping and hostile save inputs; renderer tests exercise clipping, screen layouts and user actions; platform tests exercise storage commit behavior. Cross-compilation verifies the native ABI and file format with each SDK.

Host timing, simulated endurance, emulator execution and physical-device execution are separate measurements. The [verification record](verification.md) identifies which evidence produced each reported result.
