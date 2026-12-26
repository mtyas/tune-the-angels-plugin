# Changelog

## 1.2.0 — 2026-12-26

- **Velocity now matters**: a harder touch is louder and brighter in all three voice modes. Until now it changed the level by barely 1 dB. *Velocity* on the Play page sets how much; at 0 nothing changes. **Songs you already have will follow the velocity of their notes** if that setting is up (it is at 70% by default).
- **Fixed:** the mod wheel added vibrato to vowels only. It now also works on lyrics and speech.
- **Voice quality has a third choice, 48 kHz**, which is the new default. Saved songs keep the quality they had.
- **The CPU figure** now counts only time spent computing, as a share of the whole computer. It used to count waiting too, against a single core.
- **38 new factory presets** in place of the 21 old ones, with auto harmony, languages, speech, solos and expressive leads. All but *Web App Classic* use the 48 kHz voice.
- **Fixed:** Undo straight after a change could take back the change before it.
- **Preset browser**: groups, last used, your own presets, Random and rename. The arrows stay within the group.
- **Fixed: two ways the plugin could crash.** On Windows, when the computer was too busy for its helper threads to keep up; and on any system, when the reverb's space changed while playing.

## 1.1.0 — 2026-12-25

- **New interface**: calmer colours, the same layout at every window size (everything grows with the window), and pictures you can take hold of:
  - two maps for each angel's voice, showing where it is healthy;
  - every angel's range on a piano, with the note it sings;
  - the choir seen from above, for pan and volume;
  - the cathedral's echo over time, and the master tone curve;
  - output and compressor meters.
- Knobs: Shift for fine steps, click a value to type it, and a dot that shows how far your playing moves them. Controls without effect are drawn faintly.
- **Fixed:** typing a note name, a pan position or a cathedral's name set the wrong value. Values no longer read "-0".
- **Lighter at rest**: the cathedral stops computing once its last echo has faded, and the 3D stage draws less often while the choir sleeps.
- **Four more languages**: church Latin, Italian, German and Spanish. Words you don't hyphenate are split into syllables for you.
- **Words in time with the song**: write `[9]` before a line and the choir sings it from bar 9, wherever you start playback. Works for spoken lines too.
- **Auto harmony**: play a melody with one finger and the other angels add octaves, thirds, sixths, organum, close harmony or a four-part hymn, in the key and scale you choose.
- **Tuning**: built-in temperaments, Scala files (`.scl`, `.kbm`) and MTS-ESP.
- Opening an older project in an instance that is already in use now sets the newer controls to their defaults instead of leaving them as they were.
- **MPE support** for the ROLI Seaboard, Expressive E Osmose, LinnStrument and any other MPE controller. Each note's channel drives its own angel, with its own pitch bend (48 semitones by default, or the range the controller sends with RPN 0), pressure, mod wheel and CC74 slide. The slide moves the vowel from Ooh to Ee in Vowel mode, and the brightness with lyrics or speech. The master channel applies to the whole zone. Lower and upper zones follow MPE Configuration Messages. *Auto* switches MPE on when the controller announces it; *On* forces it on. The plugin also reports MPE support to the host (AU and Live).
- **Fixed:** Reset All Controllers (CC121) reset every channel and left the angels bent. It now resets only its own channel and re-centres the pitch.
- **Fixed:** poly aftertouch from a previous key carried over to the next note an angel sang.
- **Fixed:** full pitch bend up stopped one step short of the bend range.
- MIDI learn no longer captures RPN/NRPN messages (CC 6, 38, 96–101) or swallows them.

## 1.0.4 — 2026-12-07

- **Fixed: crackles in Vowel mode** when moving a singer's controls, the mod wheel or aftertouch, on any note not played at exactly full breath.
- **Fixed: freeze when choosing French** (also with Auto, on speech text containing French accents).

## 1.0.3 — 2026-12-07

- **Fewer clicks and glitches.**
  - Releasing a chord no longer makes the other angels slide to new notes while it dies away (Choir order and Choir spread). Releasing a key now stops only that angel; the order is restored at the next note.
  - Fixed audio-thread spikes at note-on (introduced in 1.0.1) that could cause dropouts with small buffers.
- **Vowel / Sing / Speak** is now on screen on every page, and **Vowel** is the default.

## 1.0.2 — 2026-12-07

- **Fixed: no sound on the main output.** Hosts that enable every plugin output (even on a stereo track) got a silent main mix, because each angel was moved to its direct output. The main output now always carries the full mix, and the direct outputs are dry copies of each angel.

## 1.0.1 — 2026-12-06

- **Smoother attacks and releases.** In Sing mode the mouth now takes the vowel's shape before the air arrives, and holds it while a note fades out. Before, the mouth snapped open at the start of a note and closed while the voice was still sounding, which made an unnatural click, or "mouth" noise. A voice starting from silence also settles its vocal tract before it sounds.
- **New Angels page**: one large page per singer, with a singer list (live note, glow, health, On/M/S) on the left. It replaces the four cramped cards of small knobs.

## 1.0.0 — 2026-12-06

First release of the plugin version of *Tune the Angels*.

- Four CHIMERA physically modelled voices with per-angel tuning (vowel, breath, purity, grace), body, range, pan, detune and octave.
- Sing (lyrics), Vowel and Speak (text to speech) modes; English (CMU dictionary), French, Turkish and Finnish pronunciation; lyric keyswitches.
- Nine voice allocation modes, six stealing modes, legato/glide, chord window, note memory, sustain/soft pedals, range folding.
- MIDI: velocity, pitch bend, mod wheel vibrato, channel/poly aftertouch, breath (CC2), expression (CC11), program changes, MIDI learn.
- Cathedral convolution reverb (13 stages) with shimmer; ensemble, warmth/silk EQ, width, glue compressor, safety limiter.
- Fun / Professional experience switch; harmony bloom, miracles, cathedral growth and host-synced festive backing, each switchable.
- 3D performance stage (three.js in a web view) with a 2D fallback.
- Preset system: 21 factory presets, categories, favourites, search, import/export, A/B, Init; full undo/redo.
- Optional per-angel direct outputs. VST3, CLAP, Standalone (+ AU on macOS, LV2 on Linux).
