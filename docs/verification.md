# Verification record — CalcDayZ 1.0.0

Recorded on 2026-12-02. These results cover the shared native implementation, the converted Original 1.4.1 resources and four SDK-produced installation formats. The machine-readable section and container measurements are in [native-artifacts.json](native-artifacts.json), with the portable test output in [test-results.txt](test-results.txt).

## Functional and integrity checks

`make test` runs the core, acceptance, renderer/UI, CE storage, filesystem storage, save-semantics, catalog-loading and special-scenario suites. The release build also passes strict compiler warnings. Core, acceptance and all three rendering viewports have been exercised with AddressSanitizer and UndefinedBehaviorSanitizer; leak detection is disabled because this execution environment does not support its process-tracing requirement.

| Check | Observed result |
| --- | --- |
| Content | 199 playable Original item IDs; mushroom 97 excluded; 12 crafting recipes; 37 ranged-weapon reload/fire/eject paths |
| Weapon behavior | Source reload timing, attachment compatibility/replacement/detachment, finite projectile motion, cover, dodging and in-flight save continuation pass |
| World generation | Breadth-first reachability checks find water and the island exit on 128 independent seeds |
| Determinism | 144,000 paired simulation ticks, including death/restart transitions, produce matching state hashes |
| Continuous state | Another 144,000 ticks keep one world running without restart, reach game day 8 and pass 40 save checkpoints |
| Capacity | 96 actor slots; 64 projectile slots; continuous-world stress initializes the actor pool at capacity |
| Save codec | Round trips, truncations, corrupt bytes, short writes and 23 valid-checksum but semantically invalid inputs are handled without replacing valid live state |
| CE save transactions | 980 interrupted-write boundaries pass; corrupt newest generation falls back to the preceding generation; largest unarchived save chunk is 4,096 bytes |
| Filesystem saves | Partial writes and backup recovery pass |
| CE readonly catalog | All 199 item records and names match the source table; missing, stale and corrupt data are rejected before play; four simulated archive relocations poison old pointers and verify resource refresh |
| Special scenarios | All nine mode states round-trip; circular multi-stage Battle Royale, 12 Breach waves with queued spawns, Public Enemy delay, Casual respawn, Radiation and Wildlife rules pass |
| UI/rendering | 320×240, 384×216 and 320×528 clipping and navigation tests pass, including combined calculator action/confirm input and inventory actions |

The continuous-world test replenishes survival resources so it measures long-lived state, timers and persistence without restarting. It is not an unattended two-hour survival achievement. Simulated duration is distinct from wall-clock duration on hardware.

## Final native artifacts

The final installation files come from [GitHub Actions run 46884659832](https://github.com/maxmixalex/calcdayz/actions/runs/46884659832), built from source commit `9c556a407bcad22aa2e214dc2668ab8770961d87`. Its host, CE, Nspire, SH and inventory jobs all completed successfully. [native-artifacts.json](native-artifacts.json) preserves the unmodified report from the run's [inventory artifact](https://github.com/maxmixalex/calcdayz/actions/runs/46884659832/artifacts/15609513719).

All native artifact downloads were checked against their GitHub SHA-256 digests, associated source commit and ZIP CRCs before extraction into an isolated directory. Re-running the strict artifact report against those downloaded files reproduces every cloud measurement; only local file-path prefixes differ. The final packages use these files from the same successful run. Nspire's measurements below replace the earlier local-build measurements.

| Target | Native file(s) | Program file bytes | Code/static bytes from ELF | BSS bytes from ELF |
| --- | --- | ---: | ---: | ---: |
| TI-Nspire CX | `CalcDayZ.tns` | 112,452 | 107,584 | 33,032 |
| Casio fx-CG | `CalcDayZ.g3a` | 138,640 | 109,952 | 37,312 |
| TI-84 Plus CE | `CDZ.8xp`, `CDZ.8xp.0.8xv`, `CDZ.8xp.1.8xv` | 72,297 | 127,873 | 36,394 |
| ClassPad II | `CalcDayZ.bin`, `calcdayz.code` | 83,661 | 83,652 | 32,148 |

Program-file sizes exclude artwork and separately installed runtime libraries. ELF measurements describe decompressed native sections. They are not interchangeable with compressed transfer size.

The report checks ARM/SH/eZ80 ELF machine types, native transport headers and checksums, archived CE assets, the ClassPad bootstrap load address and target-specific memory bounds. Installation archives contain each target’s program, artwork, required library package where applicable, installation instructions and per-file SHA-256 checksums.

## CE memory and installation accounting

The CE installation is **1,766,524 bytes**, including 28 archived artwork AppVars and the 37,540-byte runtime-library group. It passes the 2.5 MiB installation budget.

| Memory component | Bytes |
| --- | ---: |
| Decompressed program code/static | 127,873 |
| Actual BSS | 36,394 |
| Fixed BSS/heap arena | 49,152 |
| Separate private stack capacity | 11,538 |
| Required runtime library code upper bound | 12,809 |
| Temporary save AppVar maximum | 4,096 |
| Reserved user RAM for VAT/OS data | 8,192 |
| Additional user-RAM margin after those reservations | 502 |
| Two LCD buffers outside general application RAM | 153,600 |

The 64 KiB code/static figure is an advisory optimization goal under the updated project requirements. The linker and report enforce the actual address layout and memory reservations. The CE application keeps its fixed item table in BSS, item names in archived CDZDATA and artwork in archived chunks. It does not allocate a game framebuffer, copy the artwork pack into RAM or allocate heap objects. Its entry wrapper explicitly installs a private stack and restores the original OS stack. The complete address ranges are in the machine-readable report and [platform guide](platforms.md).

Static layout checks cannot measure the deepest runtime stack or OS garbage-collection transient. Existing unrelated unarchived variables can also reduce available user RAM. OS allocation failures are handled through the platform API.

## Assets and source facts

The final palette-indexed artwork pack contains **8,352 frames** in **1,648,821 bytes**. Its SHA-256 is `e9d50c7d438168a53c79a52488125ebbba14e37e08ccda5f3ddf054b11870c29`. An independent rebuild using Pillow 13.0.0 produces identical pack, palette and generated mapping files. CDZA v2 metadata relocation preserves all 8,352 frame payloads and 72 complete rendered captures; the subsequent Sharpshooter correction intentionally changes only its three perk-page text captures.

The item, attachment, reload/spread and projectile fact tools use the pinned Original 1.4.1 directory. Re-extraction reproduces the reviewed attachment, weapon and ballistic tables byte for byte. The original event engine is not present in any native executable. [Reference notes](reference.md) identify coordinate quantization, active-entity limits, the Trunk Digger interpretation and the mushroom exclusion.

## Evidence boundaries

All four native formats were cross-compiled and structurally checked. This record does **not** claim calculator frame rate, a physical-device two-hour run, battery endurance or a measured CE peak stack. No user ROM was supplied for execution in CEmu. Host timing and the simulated endurance checks above do not substitute for those measurements.

The original browser reference remained on its loading screen in the available browser environment. Visual verification therefore uses the pinned source sprite dimensions, animation mappings, roof/interior anchors and rendered native captures; it is not a claimed live side-by-side browser gameplay comparison.

## Reproduce

```sh
python3 tools/catalog.py --check
make test
make desktop
make ce
make nspire
make cg
make classpad
python3 tools/artifact_report.py --strict --output build/artifact-report.json
python3 tools/package.py --version 1.0.0
```

Install the pinned SDKs and prepare the artwork first as described in [platforms.md](platforms.md). The GitHub Actions workflow repeats portable verification and all four SDK builds from a clean checkout.
