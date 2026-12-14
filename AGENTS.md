# PixelPom development guide

This guide applies to the whole repository. Start with [the assembly and installation overview](README.md). Keep filenames in English and preserve both Chinese and English in the device UI and web app. Use relative paths so a checkout can live anywhere.

## Choose the smallest change

| Goal | Edit | Regenerate |
| --- | --- | --- |
| Change stock shell dimensions or hardware fit | `model/case.py` and matching geometry in `model/jc3248w535-case.scad` | `model/jc3248w535-case.stl` |
| Change MakerWorld sliders or automatic fit adjustments | `model/jc3248w535-case.scad` | Check the default and affected combinations in OpenSCAD |
| Change the clock face, touch targets or timing | `firmware/src/desk.c`, `clock_engine.c` and their headers | Glyphs if needed, WebAssembly, firmware images, installer |
| Modify Wi-Fi, NTP, alarms or audio output | `firmware/src/network.c`, `bing.c`, `clock_engine.c`, `chime.c` | Device images and installer, plus WebAssembly for shared timer changes |
| Change a saved setting or USB command | `firmware/src/config.c`, `protocol.c`, `serial.c`, `main.c` and the matching web client | Relevant tests, firmware images and installer |
| Edit the website | `firmware/web/index.html` and `firmware/web/src/` | Standalone installer |
| Redraw a built-in scene | `firmware/tools/art/` or a 240 × 160 PNG in `firmware/web/public/scenes/` | `scenes.bin`, device images and installer |

Keep unrelated deliverables unchanged. The STL, device images, prebuilt assets and standalone HTML are intentionally included so people can print and install from a fresh checkout.

## Case design

Run these commands from the repository root using Python 3.12 in a virtual environment.

```sh
python -m pip install -r model/requirements.txt
python model/case.py --check
```

Edit the constants in [case.py](model/case.py). `python model/case.py -o my-case.stl` exports a trial part. `python model/case.py` updates the supplied STL. Both export modes run the geometry checks. Keep only the intended printable part in the project.

The [MakerWorld file](model/jc3248w535-case.scad) is self-contained. Use literal defaults and standard Customizer comments above `/* [Hidden] */`, and keep calculations below it. Keep bilingual captions. Avoid external libraries, mesh imports and local paths. Preserve the automatic base height, foot clearance and speaker offset when changing the slider ranges. The OpenSCAD and Python implementations are independent. Compare default dimensions, access holes, rear bevel and speaker fit after changes. To check a custom combination from the repository root, use `openscad -o /tmp/pixelpom-test.stl -D tilt_angle=30 -D speaker_shape=2 -D speaker_width=28 -D pad_layout=5 model/jc3248w535-case.scad`.

- Use millimetres. In the front view the four mounting posts define the origin, +X points right, +Y points up and +Z points toward the viewer. `build_case()` applies the tilt to features fixed to the board. `on_bed()` places the rear face at Z = 0.
- The stock design leans back 18°. Keep the microSD slot on top, the four M2 hole centres 84.5 × 52.5 mm apart, USB-C accessible and the shared BOOT / RST slot aligned with the inner cover. The stock back omits a power switch opening and ventilation slits.
- Adjust `SPK_CLEAR` for fit, `SPK_X` for position and `SPK_HOLE_PITCH` for grille spacing. The pocket and grille share a centre. Preserve room for the speaker lead and the four screw paths.
- Inspect the first layer, angled USB-C lip and overhangs in a slicer after geometry changes. The checks use simplified hardware envelopes. Record physical fit only when a printed part was actually tried. See [case notes](model/README.md).

## Firmware and web app

Run the remaining commands from `firmware/`. The target is `jc3248w535` with an ESP32-S3, 16 MB flash, 8 MB octal PSRAM and AXS15231B touch display. PlatformIO Core 6 reads [platformio.ini](firmware/platformio.ini) and the local board definition. Use Node.js 24 and the committed npm lockfile.

For browser development, `npm --prefix web ci` installs dependencies and `npm --prefix web run dev` starts Vite with the Bing middleware. The checked-in firmware and preview are sufficient for web-only work.

### Shared UI and assets

- `src/desk.c` and `src/clock_engine.c` run on the board and in the web demo. Keep them independent of ESP-IDF. The logical canvas is 240 × 160 RGB565. `src/main.c` scales to 480 × 320, rotates the panel with `LV_DISP_ROT_270` and maps touch coordinates. Check both display and touch when adjusting orientation.
- Use the existing two-language helpers in `src/desk.c` and `web/src/i18n.js`. Web language and device language are independent. A website language change must leave device settings and unsaved inputs intact.
- After `npm --prefix web ci`, install `pillow fonttools brotli` in a Python virtual environment for art and font changes. `python3 tools/assets.py` extracts characters from string literals in `src/desk.c` and packs the scene PNGs into `src/scenes.bin`. Keep scene order aligned with `web/src/clock.js`. Slots 6 and 7 are custom and Bing wallpapers.
- `python3 tools/art/generate.py` redraws all six PNGs and overwrites direct PNG edits. `python3 tools/art/coast.py` redraws the website panorama. Run only the relevant generator before packing assets.
- After changes to shared C, glyphs or `tools/wasm/preview.c`, run `tools/preview.sh` with a wasm32-capable Clang and `wasm-ld`. This updates `web/public/clock.wasm`.

### Build and distribute

```sh
npm --prefix web ci
pio run -e jc3248w535
python3 tools/package_firmware.py
npm --prefix web run portable
```

Run any needed asset and WebAssembly steps before `pio run`. The packager reads `.pio/build/jc3248w535/flasher_args.json` and updates `web/public/firmware/`. The last command builds the site and embeds the installer, images, artwork, preview and notices in `PixelPom-Installer.html`. For a web-only edit, reuse the checked-in images and skip the PlatformIO and packaging commands.

- Treat `partitions.csv`, `sdkconfig.defaults` and the generated manifest as a set. The app image starts at `0x10000`. A full install also needs the bootloader, partition table and OTA metadata. Regenerate the local `sdkconfig.jc3248w535` after changing defaults.
- USB uses newline-delimited `PP1 ` JSON frames with request IDs. Keep `web/src/serial.js`, `web/src/main.js`, `tests/mock-serial.js` and device validation in sync. Wi-Fi-only saves preserve other settings. Never echo a password, even in errors or logs. Use synthetic values in fixtures.
- On a version bump, update `src/config.h`, the web package and lockfile, installer label, notices, docs and version assertions. Regenerate the manifest and standalone HTML through the build commands.

## Checks and publication

- Run checks relevant to the edit. `tools/test.sh` covers host C and Node tests. Add `--web` after a portable build to exercise the website and offline file with mock serial ports. The suite needs a C11 compiler with ASan/UBSan, `nm`, Chrome and ESP-IDF sources including cJSON and Mbed TLS. Set `IDF_PATH` or `CHROME_PATH` when needed. [Firmware notes](firmware/README.md) include setup and troubleshooting.
- Report what was built, simulated, printed or verified on hardware separately. Flash or erase physical hardware only when requested.
- Keep credentials, private photos, device backups, flash dumps, dependency trees and temporary builds out of commits. Review the files selected by Git. Retain source attribution and [third-party notices](firmware/web/public/licenses/index.txt).
- For a published release, inspect the final CI result, release status and attachment list. Do not download CI, GitHub Actions or release artifacts just to verify or compare hashes.
