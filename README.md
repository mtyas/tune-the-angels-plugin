# Tune the Angels — choir instrument plugin

**A physically modelled singing choir you play from a MIDI keyboard.** Four angels, each a complete simulated human voice (lungs, vocal folds and a vocal tract), sing your lyrics, speak your text, or hold pure vowels. You get a cathedral reverb, a 3D stage, and an optional harmony game.

VST3 · CLAP · Standalone · (AU on macOS, LV2 on Linux) — Windows, macOS, Linux — free and open source (MIT).

Created by **Matthew Tyas** ([mtyas.com](https://mtyas.com) · [Ko-fi](https://ko-fi.com/mtyas)). Voice engine: **[CHIMERA vocal synth](https://github.com/jamesondh/chimera-vocal-synth)** by Jameson Hodge.

![The Stage page, with the 2D stage](docs/images/stage.png)

This plugin is the instrument version of the *Tune the Angels* web app. It keeps the voices, text-to-voice, effects and performance stage, and drops the sequencer and song player. In their place it adds what playing from a keyboard needs.

---

## Features

### Voices and text
- **Four physically modelled angels**: Balthazar (bass), Gabriel (tenor), Cassiel (alto) and Seraphina (soprano).
  - Every voice is synthesised from first principles; there are no samples.
  - Each angel has its own vowel, breath, purity, grace, body (femininity, youth), range, pan, detune and octave.
- **Three modes**, switched from the top of every page (Vowel is the default):
  - **Sing** (one syllable per note, with lyrics).
  - **Vowel** (pure sustained vowels, which make great pads).
  - **Speak** (text to speech: each key speaks a line).
- **Lyrics**:
  - Hyphenate words into syllables, and use `-` to hold a vowel over several notes (melisma).
  - `/ipa/` sets exact sounds, and each new line is a phrase.
  - English pronunciation comes from the CMU dictionary. French, Turkish, Finnish, church Latin, Italian, German and Spanish have their own rules.
  - Bar numbers in the lyrics (`[9]`) keep the words in time with your song.
  - Auto harmony: play a melody with one finger and the choir adds the parts, up to a four-part hymn.
  - Scala scales and MTS-ESP tuning.
  - Lyrics can advance per chord, per note, or per angel (for counterpoint).
- **Lyric keyswitches** (12 keys, C1 by default): restart, previous or next line, previous syllable, repeat, and jump to lines 1–7. Click any syllable in the editor to jump to it.

### Playing
- **Nine voice allocation modes**:
  - Choir order: the lowest note always goes to Angel 1.
  - Choir spread.
  - Round robin.
  - Sequential.
  - Tessitura: the best-fitting range wins.
  - Unison.
  - MIDI channel: each angel has its own channel, MPE-style.
  - Key split.
  - Random.
- **Voice stealing**: oldest, newest, lowest, highest, closest, or none. Released notes come back from note memory.
- **Expression**:
  - Legato and glide, and a chord window that treats notes struck together as one chord.
  - Velocity sensitivity.
  - Pitch bend (0–24 semitones), and the mod wheel for vibrato.
  - Channel or poly aftertouch and breath controller (CC2) for air and brightness.
  - Expression (CC11), sustain (CC64) and soft pedal (CC67).
  - Transpose, fine tune and A4 (415–466 Hz).
  - Range folding.
- Optional **per-angel direct outputs** (four extra stereo buses, dry), alongside the full main mix.

### Sound
- **Cathedral reverb** in 13 stages, from a dry chapel to an infinite cathedral. It uses convolution, with shimmer.
- **Mix**: ensemble chorus, warmth and silk EQ, stereo width, a glue compressor and a safety limiter.
- **Engine quality**:
  - *Classic* runs at 30.5 kHz, exactly like the web app, and is light on the CPU.
  - *48 kHz* is the default. *High* runs at the host rate.
  - Rendering is multicore.

### Stage
- **The performance stage** is the web app's 3D scene, with the four angels animated live: they sing, glow and celebrate. Click an angel to select it.
- If 3D isn't available, and while the 3D scene loads, a 2D stage takes over.

![The 3D stage](docs/images/stage-3d.png)
*The 3D stage. This picture of the scene was taken before the window was redesigned.*

### Editing by hand
- **Two maps for each angel**: drag a dot for vowel and breath, and another for purity and grace.
- **More pictures to drag**: the key ranges on a piano, the places of the angels on the stage, the cathedral's echo and the tone curve.
- Every value has a unit and can be typed. The window can be resized and remembers its size with your project.

### Fun or Professional
- **Professional** (the default): the choir is a plain, predictable instrument. Nothing reacts to the harmony on its own.
- **Fun** is the web app's game:
  - Tuning a pure, healthy chord makes the reverb bloom and "miracles" ring out.
  - Every new harmony you discover enlarges the cathedral.
  - A festive backing band can join in, in time with your host's tempo.
  - Each of these can be switched off on its own.

### Workflow
- **Presets**:
  - 38 factory presets, with categories, favourites, last used, random and search.
  - Save, import and export (`.ttapreset`, plain XML).
  - A/B comparison and Init. Program changes load factory presets.
- **MIDI learn**: right-click any control, then move a knob on your controller.
- **Undo and redo** for every change, including preset loads and lyric edits (Ctrl+Z / Ctrl+Y).
- Everything is saved with your project, including the lyrics, MIDI mappings and page.

## Screenshots

| Angels | Play & MIDI |
|---|---|
| ![Angels](docs/images/angels.png) | ![Play & MIDI](docs/images/play.png) |
| **Lyrics & Speech** | **Effects** |
| ![Lyrics](docs/images/lyrics.png) | ![Effects](docs/images/effects.png) |

## Download

Prebuilt binaries are attached to each [GitHub release](https://github.com/mtyas/tune-the-angels-plugin/releases).
- **Windows**: copy `Tune the Angels.vst3` to `C:\Program Files\Common Files\VST3` and `Tune the Angels.clap` to `C:\Program Files\Common Files\CLAP`.
  - The 3D stage uses the Microsoft Edge WebView2 runtime, which is already part of Windows 10 and 11.
- **macOS**: copy the files to `~/Library/Audio/Plug-Ins/VST3`, `.../CLAP` or `.../Components`.
  - The builds are not notarised. Run `xattr -dr com.apple.quarantine <plugin>` if macOS blocks them.
- **Linux**: copy the files to `~/.vst3`, `~/.clap` or `~/.lv2`. The 3D stage needs `libwebkit2gtk-4.1`.

## Documentation

- [User manual](docs/MANUAL.md): every control, the lyric syntax, allocation modes, MIDI implementation, and Fun vs Professional.
- [Building from source](docs/BUILDING.md).
- [Architecture](docs/ARCHITECTURE.md): how the real-time engine works.
- [Credits and licences](CREDITS.md).

## Building (short version)

You need CMake 3.22+, a C++20 compiler, Rust (stable) and Node.js 18+.

```sh
cd stage && npm ci && npm run build && cd ..
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

JUCE, clap-juce-extensions, CHIMERA and the WebView2 SDK are downloaded automatically. See [docs/BUILDING.md](docs/BUILDING.md) for the details.

## Licence

MIT, © 2026 Matthew Tyas. Third-party components are listed in [CREDITS.md](CREDITS.md) and keep their own licences.

When the plugin is built with JUCE under the AGPLv3 option, the **distributed binaries** fall under the AGPLv3, because they include JUCE. The source code in this repository stays MIT. See CREDITS.md.

If you enjoy the angels, you can [buy me a coffee on Ko-fi](https://ko-fi.com/mtyas).
