# Tune the Angels — User Manual

- [Getting started](#getting-started)
- [The window](#the-window)
- [Stage](#stage-page)
- [Angels](#angels-page)
- [Lyrics & Speech](#lyrics--speech-page)
- [Play & MIDI](#play--midi-page)
- [Effects](#effects-page)
- [Fun vs Professional](#fun-vs-professional)
- [Presets](#presets)
- [MIDI implementation](#midi-implementation)
- [Outputs and routing](#outputs-and-routing)
- [Performance tips](#performance-tips)
- [Troubleshooting](#troubleshooting)

---

## Getting started

1. Load **Tune the Angels** on an instrument track (VST3 or CLAP), or start the Standalone app.
2. Play a chord. The four angels share out your notes: the lowest goes to **Balthazar** (bass), then **Gabriel** (tenor), **Cassiel** (alto) and **Seraphina** (soprano).
3. Each chord sings the next syllable of the lyrics. To change the words, open **Lyrics & Speech**.
4. Use the mod wheel for vibrato and aftertouch for air and brightness. The sustain pedal holds the choir.

The voices are physical models of a human voice: lungs, vocal folds and a vocal tract. They are not samples. They respond to tuning the way a real singer does: push one too far and it gets breathy, nasal or hoarse.

## The window

| Area | What it does |
|---|---|
| **Header** | Preset name with ◀ ▶ (previous / next), ★ favourite, **Save**, **…** menu (Init, browse, rescan, open folder, copy A→B, panic). **A / B** compare slots. **Undo / Redo**. **Fun / Pro** switch. CPU meter. |
| **Tabs** | Stage, Angels, Lyrics & Speech, Play & MIDI, Effects, About. |
| **Voice** | **Vowel** (the default: pure sustained vowels), **Sing** (lyrics) or **Speak** (text to speech). At the right of the tab row, so it is on every page. |
| **Keyboard** | Played notes light up in the colour of the angel singing them. The lyric keyswitch zone is marked. You can click the keys to play. |

The window can be resized from the bottom-right corner, and everything in it grows with it. Its size, the current page and the stage view are all saved with your project.

Every knob and every picture works the same way:
- **Drag** to change it, with **Shift** held for fine steps. On a picture you drag the thing itself: a dot, an edge, a curve.
- **Double-click** for the default. **Click a knob's value** to type one (`C#3`, `L30` and `Gothic Cathedral` work too).
- **Right-click** for MIDI learn, forgetting a mapping, or resetting.
- A **white dot on a knob's ring** shows how far your playing is moving it right now (pitch bend, mod wheel, pressure, slide).
- Controls that have no effect with the present settings are drawn faintly.

**Ctrl+Z / Ctrl+Y** (⌘Z / ⌘⇧Z on macOS) undo and redo.

## Stage page

The web app's 3D cathedral, with the four angels alive on it. They open their mouths on the vowels they are singing, glow with their vocal health and celebrate when a harmony locks in Fun mode.

- **Click an angel**, or its name in the side panel, to select it.
- **The two maps** in the side panel hold the selected angel's voice: vowel and breath on the first, purity and grace on the second. Drag the dot. The lit area is where the voice is healthy; outside it, the words at the edges tell you what goes wrong. The small rings are the other three angels.
- **Volume** and **Pan** are below the maps.
- **Whole choir**: frames all four angels; when off, the camera follows the selected angel.
- **X-ray**: shows the vocal tract inside the selected angel.
- **Overlay**: shows or hides the chord and the words over the stage.
- **3D**: switches between the 3D stage and a light 2D view.
- **Quality**: the rendering quality of the 3D stage.

If the system cannot show a web view (for example when WebView2 or webkit2gtk is missing), the 2D stage is used automatically. It also stands in while the 3D stage loads.

## Angels page

The page has two parts:
- **The singer list** on the left shows the four angels. Each row shows the note the angel is singing, a light that glows while it sings, and its level. Click a row to open that singer. Clicking an angel on the stage opens it too.
- **The singer page** on the right holds every control for the selected angel, grouped into *Voice*, *Vocal tract and health*, *Body*, *Mix* and *Keys and MIDI channel*.

The four voice settings can be turned with their knobs or dragged on the two maps, as on the Stage page.

| Control | Meaning |
|---|---|
| **On / M / S** (singer list) | Enable the angel, mute, solo. A disabled angel takes no notes, so the allocation skips it. |
| **Vowel** | Oo → Oh → Ah → Eh → Ee. At the extremes, the sound pinches into a nasal whine or a grimace. |
| **Breath** | Lung pressure. Too little gasps; too much is over-blown. |
| **Purity** | How cleanly the vocal folds close. Low gives a raspy, fry-like voice; high gives a pinched throat. |
| **Grace** | Steadiness. Low grace wobbles like a tipsy caroller. |
| **Health meters** | How healthy each of those four aspects currently sounds. Green is good. |
| **Tract view** | A live picture of the vocal tract shape. |
| **Volume, Pan, Detune** | Mix level, stereo position, and detune in cents (±100). |
| **Octave** | Sing ±2 octaves from the played note. |
| **Femininity, Youth** | Body: the size and shape of the vocal tract. Changing these rebuilds the voice, which takes about 0.1 s and does not click. |
| **Keys** | The angel's comfortable range, drawn on a piano. Drag either end, or the middle to move all of it. It is used by Tessitura, Key split and Range fold, and drawn faintly when none of them is on. |
| **MIDI channel** | Used by the *MIDI channel* allocation (0 = omni). |
| **Tuning…** | Heavenly (factory tuning) · Broken (the web app's starting puzzle) · Scramble · Copy this tuning to every angel. |

## Lyrics & Speech page

### Sung lyrics
- Split words into syllables with hyphens: `Glo-ri-a in ex-cel-sis`.
- A lone `-`, `_` or `~` holds the previous vowel over extra notes (a melisma): `Glo - - - ri-a`.
- `/ipa/` writes exact sounds, for example `/ɡloːri.a/`.
- Each **line** is a phrase. The keyswitches and the buttons under *Jump to a place in the words* jump between lines.
- **Language**: *Auto* detects the language, but it doesn't recognise Latin, Italian, German or Spanish, so choose those yourself. English uses the CMU Pronouncing Dictionary, which loads in the background on first use. Every other language uses its own letter-to-sound rules:
  - **Latin** is sung the way choirs sing it in church: *caelum* is "che-lum", *Agnus* is "a-nyus", *gratia* is "gra-tsi-a".
  - **Spanish** uses the *s* of Latin America, not the *th* of Spain.
  - **Italian** and **German** follow the standard language. German spelling doesn't always show where a word is joined, so write a hyphen there if a sound comes out wrong (`Weih-nachts-tag`).
  - In these four languages, words you don't hyphenate are split into syllables for you: `Gloria` takes three notes. If you do hyphenate, each part is exactly one note.
  - For a word the rules get wrong, write its `/ipa/`.

#### Words in time with the song
Write a bar number in square brackets, and the words after it start at that bar while your DAW plays:

```
[1] Glo-ri-a in ex-cel-sis De-o
[9] Et in ter-ra pax
[17.3] ho-mi-ni-bus
```

- `[9]` is bar 9, `[17.3]` is bar 17, beat 3, and `[17.3.2]` is its second sixteenth. Count them as your DAW shows them.
- Start playback anywhere, loop, or jump: the choir always has the right line. Before the first bar number, the words start from the beginning.
- A note played up to 60 ms before the bar already sings the new words.
- When the song is stopped, the words advance as usual.
- If your song changes time signature, the count relies on your DAW reporting bar numbers. If the words come in at the wrong bar, adjust the numbers.
- This also works in **Spoken text**, where it chooses the line.

The chips under the editor show every syllable. The current one glows, and you can **click a chip to jump there**. A chip with a gold outline is where the next note will sing from.

**Lyric advance**:
- **Per chord**: notes started within the *chord window* share one syllable. This is the natural choir behaviour.
- **Per note**: every new note sings the next syllable.
- **Per angel**: each angel walks through the lyrics on its own, which gives counterpoint and canons.

### Spoken text (Speak mode)
Each line is one utterance. Each key press speaks the next line on the angel that receives the note. The pitch of the key sets the speaking pitch. **Speech rate** goes from 0.5× to 2×.

### Jump to a place in the words
The twelve buttons move the lyric cursor. With **Jump with keys on the keyboard** on, 12 keys starting at the **First key** (C1 by default) do the same, and don't sing. Each button names its key:

| Key | Action |
|---|---|
| first key | Restart from the first syllable |
| + 1 | Previous line |
| + 2 | Next line |
| + 3 | Previous syllable |
| + 4 | Repeat the current syllable |
| + 5 … + 11 | Jump to line 1 … 7 |

## Play & MIDI page

### Voice allocation
| Mode | Behaviour |
|---|---|
| **Choir order** | The held notes are sorted, so the lowest always sings on Angel 1, the next on Angel 2, and so on. Adding a lower note re-voices the choir smoothly, the way real singers share out a chord. With more keys than angels, the outer voices and the newest note win. Releasing a key never moves the other angels; the order is restored at your next note. |
| **Choir spread** | Like choir order, but the outer voices are pinned: two notes go to bass and soprano, three to bass, alto and soprano. |
| **Round robin** | Each new note goes to the next angel: 1, 2, 3, 4, 1… |
| **Sequential** | Each new note goes to the first free angel, starting from Angel 1. |
| **Tessitura** | Each note goes to the free angel whose range suits it best. |
| **Unison** | Every enabled angel sings the last note, for a huge monophonic lead. Use Detune for width. |
| **MIDI channel** | Each angel listens on its own channel, set on the Angels page. Good for driving four tracks or an MPE-style controller. |
| **Key split** | Each angel answers only the keys inside its own low/high range. |
| **Random** | A random free angel takes each note. |

**When every angel is busy** (stealing): Oldest, Newest, Lowest, Highest, Closest pitch, or None (the new note is ignored). When you release a note, an angel that was stolen goes back to a key you are still holding (note memory).

- **Legato**: a new note while an angel is still singing slurs to the new pitch instead of re-attacking.
- **Glide**: the portamento time used for legato and re-voicing.
- **Chord window**: notes struck within this time count as one chord. They share a syllable and re-voice without sliding.
- **Fold notes into range**: notes outside an angel's range are moved by octaves until they fit.
- **The four ranges** are drawn over a small piano. Drag an end, or the middle to move all of it. A bright mark shows the note each angel is singing.

### Auto harmony
Play a melody with one finger, and the other angels add the parts below it.

| Parts | What they sing |
|---|---|
| **Octave below** | The melody an octave lower |
| **Thirds**, **Sixths** | A third or a sixth below, in the key |
| **Organum** | A fourth and an octave below, like medieval chant |
| **Close harmony** | The next two notes of the chord under the melody |
| **Hymn** | Alto, tenor and bass, with the root of the chord in the bass |

- Set the **Key** and **Scale** of your song (major, minor, harmonic minor, Dorian, Mixolydian). All three can be automated, for a change of key.
- The parts follow your newest note. If you hold other keys, they keep singing too, and the usual stealing rules apply when there are more than four notes.
- **Choir order** suits it best: the bass goes to Angel 1 and the melody to the highest.
- It doesn't work with the **Unison** and **MIDI channel** allocations. With **Key split**, a part is only sung if an angel's range covers it.

### Expression
- **Bend range**: 0–24 semitones.
- **Sung vibrato**: the natural vibrato depth.
- **Wheel vibrato**: the extra vibrato the mod wheel adds, on vowels, lyrics and speech alike.
- **Pressure**: how much channel or poly aftertouch and CC2 push more air and brightness.
- **Velocity**: how much a harder touch makes a note louder and brighter. At 0 every note sounds the same; at 70% a very soft note is about 20 dB below a hard one. A note played at velocity 96 always sounds the same, whatever this setting.

### MPE (ROLI Seaboard, Expressive E Osmose, LinnStrument, and other MPE controllers)
An MPE controller plays each note on its own MIDI channel. Each angel then follows its own note's pitch bend, pressure and slide, so you can bend one singer while the others hold steady.

- **MPE**:
  - *Off*: plain MIDI. Pitch bend and pressure apply to every note on a channel.
  - *Auto* (default): MPE switches on when your controller or host sends an MPE Configuration Message.
  - *On*: always MPE. Choose this if your controller doesn't send a configuration message. The Seaboard and Osmose often don't.
- **Note bend**: the pitch-bend range of each note, in semitones. 48 is the MPE standard; set it to match your controller. If the controller sends its own range (RPN 0), that range is used. The ordinary **Bend range** applies to the zone's master channel, which bends every note in the zone.
- **Slide (CC74) moves**: what sliding your finger along the key (the Seaboard's Y axis) does:
  - *Vowel*: in Vowel mode, moves that angel's vowel from Ooh (down) to Ee (up). With lyrics or speech it brightens the voice instead.
  - *Brightness*: always brightens the voice.
  - *Off*: no effect.
- **Slide amount**: how far the slide reaches.

Zones follow the MPE standard. Without a configuration message the choir assumes a lower zone: master channel 1, notes on channels 2–16. Upper zones (master 16) and split lower/upper zones work when the controller announces them. Channel 1 (or 16) pitch bend, pressure, mod wheel and CC11 apply to every note in the zone, on top of each note's own.

Tips:
- **Round robin**, **Sequential** or **Tessitura** keep each finger on one angel. **Choir order** re-sorts the angels as you add notes, so a finger's expression can pass from one angel to another.
- The choir has four angels. A fifth simultaneous note steals one, following **When every angel is busy**.
- The MPE settings belong to your controller, not to a sound: loading a preset doesn't change them.

### Tuning and engine
- **Transpose**, **Fine tune**, **A4**: global tuning (A4 from 415 to 466 Hz, for baroque or modern pitch).
- **Scale**: sing in other temperaments and scales.
  - Choose a built-in scale, or load a Scala file (`.scl`, with an optional `.kbm` keyboard map).
  - If an **MTS-ESP** master runs in your session, the choir follows it. You can turn that off in the same menu.
  - The tuning is saved with the project, not in presets.
- **Brilliance**: smooths the voice's top end. The web app used 3770 Hz.
- **Voice quality**:
  - *Classic* renders the voices at 30.5 kHz, exactly like the web app, and is the cheapest.
  - *48 kHz* (the default) renders at 48 kHz whatever rate your song uses.
  - *High* renders at the host's sample rate. In a 96 kHz song it takes twice the work of *48 kHz*.
- **Multicore rendering**: renders the four angels in parallel. Leave it on unless your host already spreads plugins across cores and you see dropouts.

### MIDI learn
1. Right-click a control and choose **MIDI learn**.
2. Move a knob or fader on your controller. The mapping appears in the list on this page.

Click **forget** on a row to remove a mapping, or **Forget all** to remove them all. Learned controllers are consumed: they don't also reach the choir as expression. Mappings are saved with the project.

## Effects page

### Cathedral
The picture shows how the building rings: the first echoes, the tail, and the shimmer as a dashed line. Drag it left or right for a smaller or larger building, and up or down for the amount. In Fun mode a thin line shows how far a harmony is making it bloom.

- The **menu** chooses one of 13 spaces: Snowy Clearing, Wooden Nativity Chapel, Village Parish Church, Ancient Stone Abbey, Gothic Cathedral, Crystal Ice Basilica, Sanctuary of Northern Lights, Firmament of Stars, and Infinite Celestial Choir (with four even larger "+" stages).
  - Each is a convolution impulse response generated exactly like the web app's.
- **Amount** sets the wet level.
- **Shimmer** adds a bright, airy tail.
- **Ensemble** is a gentle chorus that makes four voices sound like more.

### Stage plan
The choir seen from above. Drag an angel left or right for its pan, and towards the front to make it louder.

### Tone and master
The curve is the real response of the master tone. Drag its left handle for Warmth and its right one for Silk. The meters show the output level and how much the glue compressor is holding back.

- **Warmth**: a low shelf at 180 Hz.
- **Silk**: a high shelf at 4.4 kHz.
- **Stereo width**.
- **Master**: the output volume.
- **Glue compressor**: gentle bus compression (−14 dB threshold, 2.4:1, with automatic makeup gain).
- **Safety limiter**: a −1.5 dB ceiling.

### Harmony game
These controls are used in **Fun** mode only; see below. The grid shows the 12 harmonies, and those you have discovered are lit. **Forget discoveries** resets the grid.

## Fun vs Professional

Use the **Fun / Pro** switch in the header, or the **Experience** setting on the Effects page.

**Professional** is the default. Nothing that depends on the detected harmony touches the audio, so the choir is a plain, predictable instrument. The harmony is still analysed and shown on the stage for information.

**Fun** is the original web app's game. Each part can be switched off on its own:

| Switch | What it does |
|---|---|
| **Reverb blooms near a harmony** | The cathedral swells as the choir approaches a pure, healthy chord. |
| **Cathedral grows with discoveries** | The first time you lock each of the 12 harmonies, the *Cathedral* setting goes up one step. This writes the parameter, so it is undoable and shows in your host's automation. |
| **Miracles on a pure harmony** | Celesta, harp, bells, organ, glockenspiel or sleigh bells ring out when a harmony locks. The angels celebrate on stage. |
| **Festive band** | Bass, pad and chimes join in while you hold a locked harmony, in time with the host tempo when the transport is playing. |

**Miracles** and **Band** set the levels of these sounds.

A harmony is "locked" when every singing angel is within a few cents of a recognised chord and all of them are vocally healthy. The 12 recognised harmonies are:
- major, minor, major 7th, dominant 7th, minor 7th
- diminished, half-diminished, augmented
- sus4, major 6th
- tritone, open fifth

## Presets

The **preset name** in the header opens the browser, where you can:
- choose a group on the left: all presets, your favourites, the last ones used, your own, or a category
- search in the names, categories and descriptions
- click a preset, or move with the up and down keys, to load it while the browser stays open. Return, a double-click or a click outside closes it
- click a star to mark a favourite
- load a **Random** preset of the group
- rename or delete your own presets, import or export `.ttapreset` files, and open the preset folder

◀ ▶ in the header stay within the group chosen in the browser, for example your favourites.

User presets are saved to `Documents/Tune the Angels/Presets`. A preset stores every parameter and the lyrics, speech text and language. It does not store your MIDI learn mappings or the window layout, which belong to the project.

- **A / B**: click **A** or **B** to switch between two complete sounds. Use *Copy A to B* in the **…** menu.
- **Init** returns every setting and text to the defaults.
- Every preset load can be undone.
- MIDI **program change** 0–37 loads the factory presets in order.

## MIDI implementation

| Message | Effect |
|---|---|
| Note on / off | Sing, speak or keyswitch. Velocity shapes loudness and brightness. |
| Pitch bend | ± bend range, per channel. With MPE: ± note bend range on member channels, plus the master channel's bend for the whole zone. |
| RPN 0 pitch-bend sensitivity | With MPE, sets the zone's note or master bend range. |
| RPN 6 MPE configuration | Sets the MPE zones. With MPE on *Auto*, switches MPE on. |
| CC1 mod wheel | Extra vibrato. |
| CC2 breath | More air and brightness (scaled by Pressure/breath). |
| CC11 expression | Volume, per channel. |
| CC74 slide / timbre | With MPE: each note's vowel or brightness (see *Slide*). |
| CC64 sustain | Holds notes; the angels keep singing. |
| CC67 soft pedal | A softer, breathier choir. |
| CC120 all sound off | Silences everything at once. |
| CC121 reset controllers | Resets bend, mod, pressure, breath, slide and expression on its channel (with MPE, a master channel resets its whole zone). |
| CC123 all notes off | Releases every note. |
| Channel pressure / poly aftertouch | More air and brightness. |
| Program change | Loads factory preset *n*. |
| Any CC | Can be MIDI-learned to any parameter. |

All parameters can also be automated from the host.

## Outputs and routing

The plugin has one main stereo output and **four optional stereo direct outputs**, one per angel. Enable them in your host's output or bus configuration. Each direct output is a dry copy of one angel, taken before the ensemble, cathedral reverb and master bus. The main output always carries the full mix, so it never goes silent when your host enables the extra outputs. To process the voices separately and rebuild the mix yourself, mute or disconnect the main output in your host.

## Performance tips

- **Classic** quality and **Multicore** on are the lightest settings.
- The **CPU** figure in the header is the share of the whole computer the choir uses, all cores together. Rest the pointer on it to see the same work as a share of one core.
- Silent angels go to sleep and cost almost nothing.
- Hide the 3D stage, or switch it to 2D, on slow graphics hardware. The audio does not depend on it.
- The reverb tail is up to about 14 s, and the plugin reports this to the host so that bounces are not cut short.

## Troubleshooting

| Problem | Fix |
|---|---|
| English lyrics sound spelled out letter by letter for a few seconds after loading | The pronouncing dictionary is still loading in the background. It finishes within a second or two. |
| The 3D stage is blank | Install the Microsoft Edge WebView2 Runtime (Windows) or `libwebkit2gtk-4.1` (Linux), or use the **3D** button to switch to 2D. |
| Notes are ignored | Check the allocation mode. In MIDI channel mode, each angel listens only on its own channel; in Key split mode, only inside its range. Also check that keyswitches are not covering the notes you play. |
| The cathedral keeps getting bigger | You are in **Fun** mode with growth on. Switch to **Pro**, or turn growth off. |
| Clicks when moving Femininity or Youth quickly | The voice body is rebuilt in the background and cross-faded. Automate these gently, or use separate presets. |
