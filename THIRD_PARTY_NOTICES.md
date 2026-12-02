# Third-party notices

## Mini DAYZ reference

Mini DAYZ and its original artwork are associated with Bohemia Interactive and the original Mini DAYZ creators. CalcDayZ is an independent native implementation and is not an official Bohemia Interactive release.

Reference mirror: [NextDev65/MiniDayZ](https://github.com/NextDev65/MiniDayZ), `original_docs/`, commit `40ac9cf58af806e2d7c1c0638f6c3214042239b7` (Original 1.4.1). Item and sprite identifiers in generated tables retain their source identity for interoperability and review. Original PNG files, Construct runtime code and the compiled artwork pack are not included in this source repository. The repository’s GPL-3.0 license covers its original implementation; it does not grant new rights to third-party artwork, names or trademarks.

The demonstration GIFs in `docs/media/` are captures produced by CalcDayZ’s actual native renderer on desktop, using deterministic prepared gameplay scenes. They show original Mini DAYZ artwork for documentation and retain that artwork’s original ownership. They are separate from the original resource files and compiled installation pack. Recording details and reproducible capture instructions are in [the media notes](docs/media/README.md).

## Platform software

The platform backends link against or are built with independently distributed SDKs. Their own license files govern those components:

- [SDL2](https://github.com/libsdl-org/SDL), zlib license.
- [CE Toolchain and CE libraries](https://github.com/CE-Programming/toolchain), see the toolchain and constituent library license files.
- [Ndless](https://github.com/ndless-nspire/Ndless), see the pinned SDK license files.
- [fxSDK](https://gitea.planet-casio.com/Lephenixnoir/fxsdk), [gint](https://gitea.planet-casio.com/Lephenixnoir/gint), fxlibc and OpenLibm, see the individual source repositories and pinned SDK license files.
- [Hollyhock 2](https://github.com/SnailMath/hollyhock-2), see its license and bundled SDK sources.
- [Pillow](https://github.com/python-pillow/Pillow), HPND license; used only by the offline asset importer and screenshot tooling.

No TI operating-system ROM is distributed with this project. The verification tools can use a separately supplied device ROM.
