# Building TRAP STARS

TRAP STARS is a CMake + JUCE 8 project. One `CMakeLists.txt` produces **VST3**, **AU** (macOS),
**AAX** (when the Avid SDK is supplied) and a **Standalone** app.

| Requirement | Version |
|---|---|
| CMake | 3.22 or newer |
| JUCE | 8.0.4 (fetched automatically, or point `JUCE_DIR` at a checkout) |
| macOS | Xcode 14+ (deployment target 10.13, universal arm64 + x86_64) |
| Windows | Visual Studio 2022 (MSVC v143), Windows 10 SDK |
| AAX (optional) | Avid AAX SDK 2.6+ and a PACE/iLok signing setup for distribution |

> JUCE is downloaded from GitHub during the first configure. To build offline, clone it once
> (`git clone --branch 8.0.4 https://github.com/juce-framework/JUCE.git`) and pass `-DJUCE_DIR=/path/to/JUCE`,
> or put it in `./JUCE` next to this file.

---

## macOS (Xcode)

```bash
cmake -S . -B build-mac -G Xcode
```

```bash
open build-mac/TRAP_STARS.xcodeproj
```

In Xcode choose the scheme **TrapStars_All** (or `TrapStars_VST3` / `TrapStars_AU` / `TrapStars_Standalone`),
set the configuration to **Release** and build. From the command line instead:

```bash
cmake --build build-mac --config Release --target TrapStars_All
```

Output: `build-mac/TrapStars_artefacts/Release/{VST3,AU,Standalone}/`.

Install for testing:

```bash
cp -R "build-mac/TrapStars_artefacts/Release/VST3/TRAP STARS.vst3" ~/Library/Audio/Plug-Ins/VST3/
```

```bash
cp -R "build-mac/TrapStars_artefacts/Release/AU/TRAP STARS.component" ~/Library/Audio/Plug-Ins/Components/
```

```bash
killall -9 AudioComponentRegistrar; auval -v aumf Tst1 Tsau
```

For distribution, code-sign with your Developer ID and notarize (`codesign --deep --options runtime ...`,
`xcrun notarytool submit ...`).

## Windows (Visual Studio 2022)

```bash
cmake -S . -B build-win -G "Visual Studio 17 2022" -A x64
```

Open `build-win\TRAP_STARS.sln`, select **Release | x64**, build **TrapStars_All**, or:

```bash
cmake --build build-win --config Release --target TrapStars_All
```

Output: `build-win\TrapStars_artefacts\Release\VST3\TRAP STARS.vst3`. Copy it to
`C:\Program Files\Common Files\VST3\` (or set `COPY_PLUGIN_AFTER_BUILD TRUE` in `CMakeLists.txt`
and run Visual Studio as administrator).

## AAX (Pro Tools)

```bash
cmake -S . -B build-aax -DTRAPSTARS_AAX_SDK=/path/to/aax-sdk-2-x-x
```

```bash
cmake --build build-aax --config Release --target TrapStars_AAX
```

Development builds run in Pro Tools Developer. Release builds must be signed with PACE `wraptool`.

## Linux (VST3 / Standalone)

```bash
sudo apt install libasound2-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxext-dev libfreetype-dev libfontconfig1-dev libgl1-mesa-dev
```

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build
```

## Tests, benchmark and generated docs

```bash
cmake -S . -B build -DTRAPSTARS_BUILD_TESTS=ON -DCMAKE_BUILD_TYPE=Release
```

```bash
cmake --build build --target TrapStarsTests
```

```bash
./build/TrapStarsTests_artefacts/Release/TrapStarsTests .
```

The test app renders every factory preset at 44.1 / 48 / 96 / 192 kHz (NaN/Inf and ceiling checks), measures
pitch-shift accuracy and formant independence, round-trips the plugin state (incl. macros, MIDI learn and v1→v2
migration), checks A/B, benchmarks CPU and regenerates `docs/PARAMETERS.md`.

Recommended before release: run [pluginval](https://github.com/Tracktion/pluginval) at strictness 10 on the
VST3/AU and `auval` on the AU.

## Regenerating factory presets

Presets live in `Presets/*.xml` and are embedded into the binary at build time. Edit `tools/make_presets.py`
and run:

```bash
python3 tools/make_presets.py
```
