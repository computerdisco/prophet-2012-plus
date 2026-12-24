# Prophet 2012 Plus

Editor and librarian for the Sequential Circuits Prophet 2000 and 2002 samplers, with Studio 440 tools. macOS 11 or later on Apple silicon.

## Layout
| Folder | What is in it |
|---|---|
| `src/` | The application (C++ with wxWidgets); `src/wavegen/` is the waveform engine |
| `tests/` | Standalone tests for the disk formats, DSP and file writers |
| `tools/` | `build_deps.sh`, icon rendering; `tools/studio440/` holds hardware probes for the 440 |
| `docs/` | User manual, operation manual (HTML, PDF, screenshots), working notes; `docs/original/` the original manual |
| `CHANGELOG.md` | What changed in each version |
| `packaging/` | Icon, Info.plist, the "Read Me First" note shipped in the DMG |
| `releases/` | Built DMGs (not tracked by git) |
| `attic/` | Original source files that are not part of the build |

## Building
1. `tools/build_deps.sh` downloads and builds wxWidgets 3.2, PortAudio, libsamplerate and RtMidi into `~/prophet-deps` (about 10 minutes).
2. `make` builds `Prophet2012.app`.
3. `make dmg` builds the installer in `dist/`.

The app is ad-hoc signed, not notarised. Share the DMG, never the loose app: copying a loose app can strip its permission to run.

The operation manual is rebuilt with `python3 -I docs/build_operation_manual.py`, then printed to PDF from a browser.

## Disk images (Gotek / HxC)
File > Import Disk Image... reads Prophet 2000/2002 floppy images (HxC `.hfe`, or raw 420KB/840KB `.img`);
dropping a disk image on the window or opening it with the app works too.
File > Export Disk Image... writes the current sounds, maps, presets and samples as a disk image
(`.hfe` for a Gotek/HxC, or raw `.img`). Single sided (256KW) or double sided (512KW) follows the
"Extended Memory" option.

Code: `src/floppyimage.*` (generic HFE <-> raw sector image, MFM encode/decode, reusable for other
Sequential disk formats), `src/p2000disk.*` (Prophet 2000 logical format), `src/proph2000disk.cpp` (glue to the editor model).
`tests/` has standalone tests (`c++ -std=c++14 tests/test_floppy.cpp src/floppyimage.cpp`).

The Prophet 2000 disk format knowledge comes from the p2000floppy documentation and tools by
Klaus Michael Indlekofer (http://sourceforge.net/projects/p2000floppy, GPL) - thank you! The code here is an independent implementation,
verified against p2000floppy2syx on a collection of 227 real disks.
Studio 440 disks use the same physical layout with their own logical format (`src/disk440.*`, `src/seq440.*`).

## Origin and licence
The words of the original author:

> I decided to make the Prophet 2012 Plus editor and librarian for the Sequential Circuits SCI Samplers 2000 and 2002 open source.
>
> Currently there are no build projects or scripts present. I and Bertil (RIP buddy!) have written this editor quite a while ago, and a lot of the toolchain has been lost. 
>
> Main current issue is that there is no new Apple Silicon build available. 
>
> Hopefully the project could be maintained by the community in order to have recent builds for recent platforms.
>
> The entire GUI of the editor is based on wxWidgets-2.8.12. The GUI layout had been created with wxFormBuilder_v3.3.4 (I believe) – but there might be some hardcoded tweaks in the implementation.
>
> Some parts were for testing purposes and have not been part in the released versions. So there is not really something cleaned up so far and I am going to provide everything as is.
>
> I am releasing this software under the license in order you have to release any changes as open source again. So further releases must be in addition free of any charge. No paywalls or payments for this software or final product are allowed.
