// The four angels' stage configuration (from the Tune the Angels web app).
import type { AngelConfig } from '../types';

export const ANGELS: AngelConfig[] = [
  {
    index: 0,
    id: 'bass',
    name: 'Balthazar',
    title: 'Angel of the Deep Snow',
    voicePart: 'Bass',
    body: { female: 0.0, child: 0.0 },
    minMidi: 40, // E2
    maxMidi: 64, // E4
    pan: -0.58,
    colorHex: '#63b3ed',
    robeColor: '#1f4478',
    accentColor: '#f6d365',
    stageX: -2.85,
    stageZ: 0.65,
    heightScale: 1.08,
    brokenPreset: {
      midi: 48.43, // Detuned C3 +43c
      vowel: 0.07, // Pinched nasal squawk
      breath: 0.14, // Gasping for air
      purity: 0.16, // Morning vocal fry
      grace: 0.14, // Wobbly pitch
    },
    goodStartDefaults: {
      midi: 48.0, // C3
      vowel: 0.40, // Oh
      breath: 0.65,
      purity: 0.65,
      grace: 0.65,
    },
  },
  {
    index: 1,
    id: 'tenor',
    name: 'Gabriel',
    title: 'Herald of Starlight',
    voicePart: 'Tenor',
    body: { female: 0.28, child: 0.0 },
    minMidi: 48, // C3
    maxMidi: 69, // A4
    pan: -0.20,
    colorHex: '#68d391',
    robeColor: '#1d5b49',
    accentColor: '#f8e08e',
    stageX: -0.95,
    stageZ: -0.25,
    heightScale: 1.01,
    brokenPreset: {
      midi: 54.41, // Detuned F#3 +41c (clashing!)
      vowel: 0.96, // Over-spread quacky grimace
      breath: 0.18, // Wheezing lungs
      purity: 0.22, // Gravelly throat
      grace: 0.20, // Seasick vibrato
    },
    goodStartDefaults: {
      midi: 55.0, // G3
      vowel: 0.58, // Ah
      breath: 0.66,
      purity: 0.68,
      grace: 0.68,
    },
  },
  {
    index: 2,
    id: 'alto',
    name: 'Cassiel',
    title: 'Keeper of Hearthfire',
    voicePart: 'Alto',
    body: { female: 0.85, child: 0.05 },
    minMidi: 53, // F3
    maxMidi: 74, // D5
    pan: 0.20,
    colorHex: '#f687b3',
    robeColor: '#7a203e',
    accentColor: '#fbd38d',
    stageX: 0.95,
    stageZ: -0.25,
    heightScale: 0.95,
    brokenPreset: {
      midi: 59.58, // Detuned B3 -42c
      vowel: 0.09, // Pinched nasal honk
      breath: 0.95, // Over-blown choked breath
      purity: 0.93, // Harsh strained squeeze
      grace: 0.17, // Unsteady drift
    },
    goodStartDefaults: {
      midi: 60.0, // C4
      vowel: 0.44, // Warm Oh/Ah
      breath: 0.66,
      purity: 0.66,
      grace: 0.66,
    },
  },
  {
    index: 3,
    id: 'soprano',
    name: 'Seraphina',
    title: 'Star of Bethlehem',
    voicePart: 'Soprano',
    body: { female: 0.72, child: 0.38 },
    minMidi: 60, // C4
    maxMidi: 81, // A5
    pan: 0.58,
    colorHex: '#fbd38d',
    robeColor: '#d9d4ea',
    accentColor: '#ffe58f',
    stageX: 2.85,
    stageZ: 0.65,
    heightScale: 0.89,
    brokenPreset: {
      midi: 65.54, // Detuned F4 -46c
      vowel: 0.97, // Shrill spread grimace
      breath: 0.15, // Out of breath
      purity: 0.19, // Scratchy folds
      grace: 0.12, // Wild drunken wobble
    },
    goodStartDefaults: {
      midi: 64.0, // E4
      vowel: 0.60, // Ah
      breath: 0.68,
      purity: 0.70,
      grace: 0.70,
    },
  },
];
