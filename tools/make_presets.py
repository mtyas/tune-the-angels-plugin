#!/usr/bin/env python3
"""Generates the factory presets in ../presets. Parameters not listed keep their default value.
Run:  python tools/make_presets.py"""
import os
from xml.sax.saxutils import quoteattr

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "presets")

# choice indices
SING, VOWEL, SPEAK = 1, 0, 2
CHOIR, SPREAD, RR, SEQ, TESS, UNISON, CHANNEL, SPLIT, RANDOM = range(9)
FUN, PRO = 0, 1

def angels(**per):
    """per-angel values: name=[a1, a2, a3, a4]"""
    out = {}
    for k, vals in per.items():
        for i, v in enumerate(vals):
            if v is not None:
                out[f"a{i+1}_{k}"] = v
    return out

GLORIA = "Glo - - - ri-a in ex-cel-sis De - o\nGlo-ry to God in the high-est\nPeace on earth, good will to all"
HALLELUJAH = "Hal-le-lu-jah\nHal-le-lu-jah\nA - - men"
KYRIE = "Ky-ri-e e-le-i-son\nChris-te e-le-i-son"
SPEECH = "Hark! The herald angels sing\nGlory to the newborn King\nPeace on earth and mercy mild\nGod and sinners reconciled"

PRESETS = [
    # name, category, comment, params, text
    ("Heavenly Choir", "Choir", "The web app's tuned choir: lowest note on Balthazar, highest on Seraphina.", {}, None),
    ("Gloria in the Cathedral", "Choir", "Big stone hall, slow glides, per-chord lyrics.",
     {"reverbLevel": 9, "reverbMix": 1.25, "glide": 180.0, "vibrato": 40.0}, {"lyrics": GLORIA}),
    ("Hallelujah Chorus", "Choir", "Bright, quick and punchy.",
     {"reverbLevel": 6, "glide": 60.0, "velSens": 0.85, "silk": -1.5}, {"lyrics": HALLELUJAH}),
    ("Chapel Close-up", "Choir", "Small chapel, dry and intimate.",
     {"reverbLevel": 1, "reverbMix": 0.7, "shimmer": 0.3, "ensemble": 0.04}, {"lyrics": KYRIE}),
    ("Round Robin Carollers", "Choir", "Each new note goes to the next angel: lively counterpoint from block chords.",
     {"alloc": RR, "lyricAdvance": 2, "reverbLevel": 5}, None),
    ("Tessitura Choir", "Choir", "Each note goes to the angel whose range suits it best.",
     {"alloc": TESS, "rangeFold": 1}, None),
    ("Seraphina Solo", "Solo", "Only the soprano, sequential lead line with legato glides.",
     {"alloc": SEQ, "glide": 140.0, "vibrato": 45.0, **angels(on=[0, 0, 0, 1], pan=[None, None, None, 0.0])}, {"lyrics": "A - ve Ma - ri - a"}),
    ("Balthazar Basso", "Solo", "A deep solo bass.",
     {"alloc": SEQ, "reverbLevel": 7, **angels(on=[1, 0, 0, 0], pan=[0.0, None, None, None])}, {"lyrics": "Oh - - - ho - ly night"}),
    ("Unison Lead", "Lead", "All four angels on one note, spread and detuned: a huge mono lead.",
     {"alloc": UNISON, "glide": 90.0, "legato": 1, **angels(detune=[-7.0, -2.5, 2.5, 7.0])}, None),
    ("Ahh Pad", "Pad", "Vowel mode: sustained ahh, long reverb and shimmer.",
     {"mode": VOWEL, "reverbLevel": 10, "reverbMix": 1.4, "shimmer": 1.6, "ensemble": 0.18, "glide": 300.0, **angels(vowel=[0.5, 0.5, 0.5, 0.5])}, None),
    ("Ooh Pad", "Pad", "Dark round vowels, wide and soft.",
     {"mode": VOWEL, "reverbLevel": 8, "width": 1.35, "silk": -6.0, "ensemble": 0.14, **angels(vowel=[0.08, 0.1, 0.1, 0.12])}, None),
    ("Heavenly Drone", "Pad", "Infinite cathedral, glacial glides, sustain-friendly.",
     {"mode": VOWEL, "reverbLevel": 12, "reverbMix": 1.6, "shimmer": 1.8, "glide": 800.0, "vibrato": 15.0}, None),
    ("Herald Speaks", "Speech", "Speak mode: each key speaks the next line of text, angels in turn.",
     {"mode": SPEAK, "alloc": RR, "speechRate": 1.0, "reverbLevel": 3}, {"speech": SPEECH}),
    ("Choir Speech", "Speech", "All angels speak together, low and slow.",
     {"mode": SPEAK, "alloc": UNISON, "speechRate": 0.8, "reverbLevel": 6, **angels(detune=[-5.0, -2.0, 2.0, 5.0])}, {"speech": SPEECH}),
    ("Tune the Angels (game)", "Fun", "The web app experience: tune broken angels until the harmony locks and miracles happen.",
     {"experience": FUN, "bloom": 1, "growth": 1, "harmonyFx": 1, "reverbLevel": 2,
      **angels(vowel=[0.07, 0.96, 0.09, 0.97], breath=[0.14, 0.18, 0.95, 0.15], purity=[0.16, 0.22, 0.93, 0.19], grace=[0.14, 0.20, 0.17, 0.12])}, None),
    ("Festive Miracles", "Fun", "Fun mode with the festive backing band following your host tempo.",
     {"experience": FUN, "backing": 1, "reverbLevel": 6}, None),
    ("Children's Choir", "Experimental", "Every angel gets a younger, smaller body.",
     {"transpose": 12, **angels(child=[0.7, 0.8, 0.9, 0.95], female=[0.6, 0.7, 0.9, 0.9])}, None),
    ("Monks", "Experimental", "All-male, an octave down, Gregorian stone.",
     {"alloc": SPREAD, "reverbLevel": 11, "vibrato": 8.0, **angels(female=[0, 0, 0, 0], child=[0, 0, 0, 0], octave=[0, -1, -1, -1])},
     {"lyrics": KYRIE}),
    ("Tipsy Carollers", "Experimental", "Low grace and purity: wobbly, raspy, merry.",
     {"vibrato": 70.0, **angels(grace=[0.2, 0.25, 0.22, 0.18], purity=[0.35, 0.4, 0.38, 0.3])}, None),
    ("Split: Bass + Choir", "Experimental", "Key split: Balthazar answers keys below C4, the three upper angels share the keys above.",
     {"alloc": SPLIT, **angels(low=[21, 60, 60, 60], high=[59, 108, 108, 108])}, None),
    ("Four Channels", "Experimental", "Each angel listens on its own MIDI channel 1-4: drive them from four tracks.",
     {"alloc": CHANNEL}, None),
]

def main():
    os.makedirs(OUT, exist_ok=True)
    for f in os.listdir(OUT):
        if f.endswith(".ttapreset"):
            os.remove(os.path.join(OUT, f))
    for idx, (name, cat, comment, params, text) in enumerate(PRESETS):
        lines = [f'<?xml version="1.0" encoding="UTF-8"?>',
                 f'<TuneTheAngelsPreset name={quoteattr(name)} category={quoteattr(cat)} author="Matthew Tyas" comment={quoteattr(comment)}>']
        if name != "Heavenly Choir":  # the one preset that follows the default (Vowel)
            params = {"mode": SING, **params}
        for k, v in params.items():
            lines.append(f'  <PARAM id="{k}" value="{float(v):g}"/>')
        if text:
            attrs = " ".join(f'{k}={quoteattr(v)}' for k, v in text.items())
            lines.append(f'  <TEXT {attrs}/>')
        lines.append('</TuneTheAngelsPreset>')
        fn = f"{idx+1:02d} {name.replace(':', '').replace('/', '-')}.ttapreset"
        with open(os.path.join(OUT, fn), "w", encoding="utf-8", newline="\n") as fh:
            fh.write("\n".join(lines) + "\n")
    print(f"{len(PRESETS)} presets written to {os.path.normpath(OUT)}")

if __name__ == "__main__":
    main()
