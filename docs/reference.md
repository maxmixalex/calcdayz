# Original 1.4.1 reference

## Pinned input

The development reference is the `original_docs/` directory of [NextDev65/MiniDayZ](https://github.com/NextDev65/MiniDayZ/tree/40ac9cf58af806e2d7c1c0638f6c3214042239b7/original_docs), commit `40ac9cf58af806e2d7c1c0638f6c3214042239b7`. Its project metadata names **Mini DAYZ**, version **1.4.1**. The same repository also contains Plus and Reloaded material; those directories are excluded from this reference.

The pinned source supplies item identities and localized names, sprite/animation metadata, world-generation constants, consumable effects, weapon definitions and interaction rules. This repository implements those mechanics as native C behavior. The original JavaScript engine is neither a dependency nor an alternate gameplay path.

## Reproduce the extracted facts

```sh
python3 tools/reference_data.py /path/to/original_docs \
  --output build/reference-items.json \
  --attachments-output build/reference-attachments.csv \
  --weapons-output build/reference-weapons.json \
  --ballistics-output build/reference-ballistics.json
cmp data/attachments.csv build/reference-attachments.csv
cmp data/weapon_reference.json build/reference-weapons.json
cmp data/ballistics.json build/reference-ballistics.json
python3 tools/catalog.py --check
```

The inspector rejects a different project version. It reads JSON/XML as data and does not execute it. It traces item IDs through layout instance variables, ammunition capacities through reload branches, projectile damage through weapon-selection branches, and attachment compatibility through original equip actions. The reference facts become compact tables through a separate compiler. Imported data cannot inject executable game code.

## Numerical conventions

| Quantity | Native representation |
| --- | --- |
| Health, hunger, thirst, warmth | 0–1,000 integer scale |
| Item food/water and damage constants | Source percentage values in catalog |
| Position | Q6 collision tiles; 32 source pixels per tile |
| Simulation | Fixed 20 ticks/second |
| Firing interval | Centiseconds, accumulated across 50 ms ticks |
| Reload duration | 20 Hz ticks |
| Weapon dispersion | Quarter degrees |
| Item condition | 0–100 |

For example, canned beans restore 30 food points and five water points; cooked steak restores 50 food, ten water and 15 blood points. The Mosin projectile damage is 90, the M4 magazine capacity is 30, and the MP5 firing interval is seven centiseconds. Shotguns fire five 20-damage pellets. These constants are covered by catalog and behavior checks.

## Attachments and reloads

The scope, muzzle and belt slots retain their separate identities. RDS, PU, PSO-1, ACOG and long-range scopes reduce default spread by one, two, two, two and three degrees respectively. A choke reduces shotgun default spread by five degrees. Compatibility is checked for each firearm, not inferred solely from ammunition caliber.

The reference aiming event `8302847616092333` reduces dispersion every 0.1 seconds while the player is stationary and not firing. `dispersion_cooldown_step` is a step per such interval, not a rate per second. The native model applies that step every two 20 Hz ticks and clamps it to the weapon's current minimum spread.

Reload durations are weapon-specific. The M4 takes 2.5 seconds, reduced to 1.75 with Magpull; the L85 takes three seconds, reduced to two; the Mosin takes four seconds, reduced to 2.8 with a bandolier; the RPK takes three seconds, reduced to 2.25 with Magpull. The data records the source conditional value explicitly. In Original 1.4.1, Groza/VSS/SV98 reload branches test belt value 1 even though their attachment-equip branches permit Magpull value 2 or no belt; extraction preserves this source behavior rather than silently rewriting the reference.

## Geometry and art

The source generator uses 16 × 16 locations and 1,000-pixel location spacing. The native grid quantizes this to 1,024 source pixels per location. Collision and movement use that declared conversion; enlarging the world does not require a full 512 × 512 byte array in RAM.

World artwork is compiled at 50% of source size. The original 30-pixel player is therefore 15 pixels tall; original roof and interior dimensions retain their proportions and shared-anchor offsets. The converter retains source animation and item identities. Original on-ground equipment artwork supplies exact inventory equipment icons; consumables use their original indexed GUI frames. Roof/interior rendering and player body layers are selected from the corresponding original objects. Generated manifests make this mapping inspectable.

## Projectile simulation

`data/ballistics.json` records the source projectile speed and gunshot noise for all 37 ranged weapons. The source `Range_destroy` group removes bullets and arrows at 360 pixels. Native projectiles advance each 20 Hz tick and sweep their movement for collisions; the final segment is limited by remaining distance, so lifetime rounding cannot extend their range. The Mosin travels at 1,000 source pixels/second, the M4 at 800 and arrows at 550. The source's five naturally silent weapons and suppressed firing branches do not call its `noice` function.

The source reduces the penetration state at 100 and 220 pixels. Buildings stop a projectile; trees and designated bunker cover use the penetration state to decide whether it stops. An actor hit consumes the projectile. This is separate from weapon spread, recoil recovery and per-pellet shotgun damage.

Ranged critical hits require fully recovered aim. The four shotgun variants never set the source headshot-eligibility flag. Against infected, the source critical-roll threshold is 20, 10 or five according to the projectile's range state, plus ten for Sharpshooter and the actual weapon/optic bonus. Critical damage is three times the source damage roll. [headshot_reference.json](../data/headshot_reference.json) records all 37 weapon branches, their event IDs and optic bonuses. Those bonuses are not a uniform ten: for example, the Mosin's PU scope adds 15 and its long scope adds 30; the SV-98's long scope adds 40. AUG and Madsen have an integral five-point bonus. The native projectile stores the aiming eligibility and bonus at firing time without enlarging the save record.

## Provenance and ownership

Original artwork and game names are credited to Mini DAYZ and their respective rights holders. The GPL license of the newly written implementation does not relicense the reference game’s artwork. The source repository contains the importer and metadata tables, while original and compiled artwork remain external inputs. See [third-party notices](../THIRD_PARTY_NOTICES.md).

## Content exclusion

Mushroom item 97 is excluded from playable content by project decision. In the reference it clears browser local storage and `_C2SaveStates` before reloading the game. CalcDayZ does not expose this consumable, include it in loot tables or implement its save-reset action. The offline inspector still reports the reference’s 200 original definitions; the native catalog deliberately contains 199.

## Native-port decisions

The independently implemented generator, town templates and AI steering are not an event-by-event copy of Construct. The 16 × 16 location structure is retained, with the coordinate quantization described above. Building collision footprints use 32-source-pixel cells; original roof overhangs are preserved in rendering. A fixed 20 Hz integer simulation quantizes movement and action timing. The model maintains at most 96 active actors and 64 projectiles, recycling distant actors as locations activate.

Trunk Digger supplies one additional item when searching a vehicle or wreck. This realizes the original perk description: the pinned source's `perk_trunkster` variable appears in the purchase interface, achievements and reset logic, but has no vehicle-loot behavior in its event sheets. That extra item is an explicit native-port rule, not a source-derived probability.

Native lighting uses a 0–255 scale with daylight 220, night 45 and a 35-point Nightcrawler increase; these are palette-rendering choices implementing the source's qualitative night-visibility effect. Scout immediately marks bandits within 1,500 source pixels. The older source shooter/puncher variants instead acquire a marker at 850 pixels and retain it until 1,500. These adaptations are distinct from the event-derived weapon constants above.

The original 64 KiB CE code/static goal is advisory under the project’s updated requirements. Actual memory layout, required libraries, temporary save storage and installation size remain checked independently. Host tests and cross-compilation do not establish physical-device frame rate or battery endurance.
