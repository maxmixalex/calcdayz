# Artwork provenance

The sprites, environmental textures, character layers, interface illustrations,
and native calculator menu icons in this directory derive from **Mini DAYZ
Original 1.4.1**, created by Bohemia Interactive and its original artists. They
retain their original ownership. The repository's software license applies to
CalcDayZ's independent source code; it does **not** relicense this artwork.

The analyzed preservation source was
[NextDev65/MiniDayZ, original_docs](https://github.com/NextDev65/MiniDayZ/tree/40ac9cf58af806e2d7c1c0638f6c3214042239b7/original_docs),
at commit `40ac9cf58af806e2d7c1c0638f6c3214042239b7`. Its README identifies the
directory as Original 1.4.1 and separately identifies Plus and Reloaded builds.
That preservation repository does not contain a license granting redistribution
of Bohemia's artwork. Public availability and this attribution are not a license
grant. Distribution of an artwork pack must respect the rights holder's terms.

The official [Mini DAYZ App Store version history](https://apps.apple.com/us/app/mini-dayz-zombie-survival/id1141343378)
corroborates the Original game's weapon additions, survivor systems, vehicles,
bunkers, special scenarios, and the 1.4.0 content baseline. The 2015 browser game
with the similarly numbered 1.4.0 release is a different baseline.

`calcdayz.manifest.json` records the precise SHA-256 of each consumed original
image and the original `data.js` metadata. It also records the independent pack's
hash and codec version. This allows a locally obtained copy to be checked without
shipping the original JavaScript runtime.

To rebuild from a lawfully obtained Original 1.4.1 extracted `www` directory:

```sh
python tools/assets.py compile /path/to/original-1.4.1/www
python tools/assets.py verify assets/calcdayz.cdza
python tools/assets_ce.py --convbin /path/to/CEdev/bin/convbin
```

`data.js` is read only by the **offline compiler**, as JSON. It is never evaluated
or copied into the native program. Native code reads only the CDZA binary format.

CDZA v2 stores a fixed 256-entry RGB565 palette, a little-endian frame directory,
deduplicated raw or sparse row streams, and immutable animation, equipment and
building geometry records. Those records stay in the asset archive; the native
renderer caches only 16 recently used records in 385 bytes. Small palettes use a local 4-bit
index table. World artwork uses consistent 50% nearest-neighbor sampling, with
32 original pixels represented by one 16-pixel terrain cell. Building collision
footprints round interior dimensions to these cells; generated source dimensions
and shared-anchor offsets preserve the roof's overhang above that footprint.
The original exterior switches to its matching interior when the player enters.

The GIFs in `docs/media/` are documentation captures made from the shared native
renderer on desktop. They show the game artwork in prepared gameplay scenes;
their inclusion does not change ownership of the depicted artwork. The
[recording notes](../docs/media/README.md) identify the capture path and describe
how to reproduce them.
