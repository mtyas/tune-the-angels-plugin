# Credits

## Tune the Angels
- **Matthew Tyas**: concept, design and the original *Tune the Angels* web app. Website: [mtyas.com](https://mtyas.com). Support: [ko-fi.com/mtyas](https://ko-fi.com/mtyas).
- The plugin was developed with the help of Claude (Anthropic).

## Voice engine
- **[CHIMERA vocal synth](https://github.com/jamesondh/chimera-vocal-synth)** by **Jameson Hodge** (jamesondh). MIT licence, © 2026 Jameson Hodge.
  - CHIMERA is an articulatory voice model: lung pressure, a vocal fold model, a branched 2D vocal tract with nasal coupling, and a singing and speech planner.
  - Every angel is one CHIMERA voice. The plugin links CHIMERA as a Rust library, pinned to a fixed revision in `rust/tta_core/Cargo.toml`, through a small C ABI in `rust/tta_core`.

## Pronunciation
- **The CMU Pronouncing Dictionary**, Carnegie Mellon University. BSD-style licence: "Copyright (c) 1993-2015 Carnegie Mellon University. All rights reserved." The dictionary is redistributed compressed in `resources/cmudict.txt.gz`.

## Frameworks and libraries
- **[JUCE](https://juce.com)** by Raw Material Software. The plugin framework is dual-licensed: AGPLv3 or the JUCE commercial licence. Binaries you build from this source are covered by the JUCE licence you build them under.
- **[clap-juce-extensions](https://github.com/free-audio/clap-juce-extensions)** by the free-audio group, MIT. It provides the CLAP wrapper.
- **[CLAP](https://github.com/free-audio/clap)**, MIT.
- **[three.js](https://threejs.org)**, MIT. Used for the 3D performance stage.
- **Microsoft Edge WebView2 SDK** (Windows), under the Microsoft WebView2 SDK licence. The runtime ships with Windows.
- **[Vite](https://vitejs.dev)** and **TypeScript** are used to build the stage bundle.
- Rust crates: serde and serde_json (MIT/Apache-2.0), plus the crates CHIMERA depends on (see `rust/tta_core/Cargo.lock`).

## Ported from the web app
These parts are faithful C++ ports of the original *Tune the Angels* TypeScript code, © Matthew Tyas:
- the cathedral impulse responses
- the master bus
- the harmony detector
- the festive instruments and backing patterns

## Licence summary
The source code in this repository is under the MIT licence (see [LICENSE](LICENSE)). The third-party components above keep their own licences.
