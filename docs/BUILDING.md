# Building from source

## Requirements

| Tool | Version | Used for |
|---|---|---|
| CMake | 3.22+ | the build |
| C++ compiler | C++20: MSVC 2022+, Xcode 15+, GCC 11+ or Clang 15+ | the plugin |
| Rust | stable (edition 2024, Rust 1.85+) | the CHIMERA voice engine (`rust/tta_core`) |
| Node.js | 18+ | building the 3D stage bundle (`stage/`) |
| git | any | CMake and cargo fetch the dependencies |

On **Linux**, install the JUCE dependencies first:

```sh
sudo apt install libasound2-dev libjack-jackd2-dev libcurl4-openssl-dev libfreetype6-dev \
  libx11-dev libxcomposite-dev libxcursor-dev libxext-dev libxinerama-dev libxrandr-dev libxrender-dev \
  libgtk-3-dev libwebkit2gtk-4.1-dev libglu1-mesa-dev mesa-common-dev
```

## Steps

```sh
git clone https://github.com/mtyas/tune-the-angels-plugin.git
cd tune-the-angels-plugin

# 1. the 3D stage (three.js); the output in stage/dist is zipped into the plugin
cd stage && npm ci && npm run build && cd ..

# 2. configure (downloads JUCE, clap-juce-extensions and, on Windows, the WebView2 SDK)
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release

# 3. build every format (cargo builds the Rust core automatically)
cmake --build build --config Release --parallel
```

The plugins end up in `build/TuneTheAngels_artefacts/Release/` (VST3, Standalone, AU, LV2) and in `build/TuneTheAngels_artefacts/Release/CLAP/` (CLAP).

On a Linux machine without a display (a server or CI), run the build under a virtual one: `xvfb-run -a cmake --build build --config Release`. The LV2 step loads the plugin, which needs a display.

### Options

| Option | Default | Meaning |
|---|---|---|
| `TTA_BUILD_TESTS` | `ON` | Builds `TuneTheAngelsTests` (allocator and harmony tests). Run them with `ctest -C Release`. |
| `TTA_COPY_AFTER_BUILD` | `OFF` | Copies the plugins into the system plugin folders after building. |
| `FETCHCONTENT_SOURCE_DIR_JUCE` | — | Uses a local JUCE checkout instead of downloading it. |
| `FETCHCONTENT_SOURCE_DIR_CLAP_JUCE_EXTENSIONS` | — | Uses a local clap-juce-extensions checkout (with its submodules). |
| `CMAKE_OSX_ARCHITECTURES` | host | Set to `"arm64;x86_64"` for a universal macOS build. The Rust core is built for both and merged with `lipo`. |

### Rust core alone

```sh
cd rust/tta_core
cargo test --release
cargo run --release --example dump -- "Glo - - - ri-a"   # prints the parsed lyric tokens
```

### Developing the stage

`cd stage && npm run dev` serves the stage at the URL Vite prints. With no plugin attached it runs in a demo mode, with the angels singing on their own. Run `npm run build` again before rebuilding the plugin.

## Notes

- **WebView2 (Windows)**: the SDK is linked statically, so no DLL ships with the plugin. The Edge WebView2 *runtime* is part of Windows 10 and 11.
- **JUCE licence**: JUCE is AGPLv3 or commercial. Make sure your use complies before distributing binaries.
- **macOS signing**: the CI builds are ad-hoc signed only. For distribution, sign and notarise them with your own Developer ID.
