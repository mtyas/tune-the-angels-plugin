export type AngelId = 'bass' | 'tenor' | 'alto' | 'soprano';

export interface BodyMix {
  female: number;
  child: number;
}

export type ArticKey =
  | 'jaw'
  | 'tbX'
  | 'tbY'
  | 'ttX'
  | 'ttY'
  | 'ttCurl'
  | 'root'
  | 'lipAp'
  | 'lipProt'
  | 'lipWidth'
  | 'labiodental'
  | 'velum'
  | 'larynx'
  | 'epilarynx'
  | 'ventricular'
  | 'lateral'
  | 'dorsum';

export type HumanArtic = Record<ArticKey, number>;

export interface VoiceSource {
  f0: number;
  glide: number;
  pressure: number;
  breathiness: number;
  tension: number;
  fry: number;
  roughness: number;
  vibratoDepth: number;
  vibratoRate: number;
  drift: number;
  voiced: boolean;
  brightness: number;
}

export interface VowelTargetEntry {
  artic: Partial<HumanArtic>;
  formants: number[];
}

export interface ChimeraCatalog {
  neutral: HumanArtic;
  bodies: {
    male: unknown;
    female: unknown;
    child: unknown;
  };
  articKeys: ArticKey[];
  articSpecs: Record<ArticKey, { min: number; max: number; hz: number }>;
  defaultSource: VoiceSource;
  vowelTargets: Record<'male' | 'female' | 'child', Record<string, VowelTargetEntry>>;
}

export interface Gesture {
  t0: number;
  t1: number;
  rampIn: number;
  rampOut: number;
  strength: number;
  targets: Partial<Record<ArticKey | 'abduction' | 'closure' | 'breath' | 'f0' | 'vibrato', number>>;
  speed?: number;
  releaseHold?: number;
  label?: string;
  tag?: number;
}

/** Core 5 synthesis variables tuned per angel */
export interface AngelTuningValues {
  /** Continuous MIDI note across the angel's tessitura */
  midi: number;
  /** 0..1: 0..0.15 pinched nasal -> 0.20..0.90 pure vowels (u/o/ɑ/ɛ/i) -> 0.92..1.0 quacky grimace */
  vowel: number;
  /** 0..1: <0.30 gasping/wheezing -> 0.50..0.82 golden choral breath -> >0.88 overblown choke */
  breath: number;
  /** 0..1: <0.30 raspy vocal fry -> 0.50..0.85 pure bell-clear silk -> >0.90 pinched strain */
  purity: number;
  /** 0..1: <0.30 wild drunken pitch wobble -> 0.48..0.88 serene angelic shimmer -> >0.95 rigid */
  grace: number;
}

/** Full per-singer runtime state including volume & wake state */
export interface AngelTuneParams extends AngelTuningValues {
  /** 0..1.2 individual singer fader gain */
  volume: number;
  /** False = sleeping/silent at startup until tapped or woken */
  awake: boolean;
}

export interface AngelComputedState {
  f0: number;
  noteName: string;
  centsOffNearest: number;
  vowelIpa: string;
  vowelLabel: string;
  artic: Partial<HumanArtic>;
  source: Partial<VoiceSource>;
  breathTrouble: number;
  /** 0..1 overall health across vowel, breath, purity, grace */
  vocalHealth: number;
  /** Detailed breakdown 0..1 */
  vowelHealth: number;
  breathHealth: number;
  purityHealth: number;
  graceHealth: number;
  /** Status tag for gentle guidance without jargon */
  statusHint: string;
}

export interface AngelConfig {
  index: number;
  id: AngelId;
  name: string;
  title: string;
  voicePart: string;
  body: BodyMix;
  minMidi: number;
  maxMidi: number;
  pan: number;
  colorHex: string;
  robeColor: string;
  accentColor: string;
  stageX: number;
  stageZ: number;
  heightScale: number;
  brokenPreset: AngelTuningValues;
  goodStartDefaults: AngelTuningValues;
}

export interface AngelTelemetry {
  index: number;
  sleeping?: boolean;
  f0: number;
  voicing: number;
  pLung: number;
  outRms: number;
  noiseLevel: number;
  velumPort?: number;
  phLen?: number;
  orLen?: number;
  gate?: number;
  clock?: number;
  artic?: number[];
  phAreas?: number[];
  orAreas?: number[];
  eco: boolean;
}

export type HarmonyCategory = 'radiant' | 'warm' | 'mysterious' | 'tense' | 'celestial';

export type FestiveInstrument = 'celesta' | 'harp' | 'bells' | 'organ' | 'sleigh' | 'glockenspiel';

export type HarmonyId =
  | 'major'
  | 'minor'
  | 'major7'
  | 'dominant7'
  | 'minor7'
  | 'diminished'
  | 'halfDim7'
  | 'augmented'
  | 'sus4'
  | 'major6'
  | 'tritone'
  | 'organum5';

export interface HarmonyDef {
  id: HarmonyId;
  name: string;
  shortLabel: string;
  poeticName: string;
  description: string;
  hint: string;
  intervals: number[];
  /** Example MIDI voicing [bass, tenor, alto, soprano] for audition/preview */
  exampleMidis: [number, number, number, number];
  color: string;
  secondaryColor: string;
  category: HarmonyCategory;
  instrument: FestiveInstrument;
  lyric: string;
}

export interface AngelTuningDiagnostic {
  angelIndex: number;
  isPitchOff: boolean;
  isHealthOff: boolean;
  cents: number;
  /** Short badge like 'Pure', 'Sharp +22c', 'Flat -18c', 'Fix Breath & Vowel' */
  statusLabel: string;
  targetMidi: number;
}

export interface HarmonyEvaluation {
  detected: HarmonyDef | null;
  nearMatch: HarmonyDef | null;
  nearRootName: string;
  rootName: string;
  rootPc: number;
  bassPc: number;
  bassName: string;
  isInverted: boolean;
  inversionAlias?: string;
  chordDisplayName: string;
  /** 0..1 how accurately the active pitches match the harmonic intervals */
  pitchPrecision: number;
  /** 0..1 average vocal health of singing angels */
  choirHealth: number;
  /** 0..1 combined readiness to lock in */
  harmonyQuality: number;
  /** 0..1 continuous proximity for swelling reverb & aura effects before locking */
  harmonyProximity: number;
  /** 0..1 accumulated hold timer toward unlocking celebration */
  lockProgress: number;
  /** Per-angel cents deviation from nearest ideal harmonic target */
  angelDeviationsCents: number[];
  /** Ideal snapped MIDI note per angel when near or locked on a harmony */
  targetMidis: number[];
  /** Detailed per-angel diagnostics indicating who needs tuning or vocal care */
  diagnostics: AngelTuningDiagnostic[];
  activeCount: number;
  /** Reason chord hasn't locked yet if close */
  feedbackMessage: string;
}

export interface ReverbStageInfo {
  level: number;
  name: string;
  rt60: number;
  wetMix: number;
  shimmerMix: number;
  preDelayMs: number;
}

export type QualityMode = 'auto' | 'high' | 'eco';

export interface PhonemeSegment {
  ipa: string;
  stress: number;
}

export interface Syllable {
  text: string;
  onset: PhonemeSegment[];
  nucleus: PhonemeSegment;
  coda: PhonemeSegment[];
  wordEnd?: boolean;
  phraseEnd?: boolean;
}

export interface SequencerStep {
  /** MIDI note within the angel's tessitura (or null for rest) */
  midi: number | null;
  /** Syllable or vowel text (e.g. 'glo', 'ri', 'a', 'ah', 'rest') */
  lyric: string;
  /** Optional explicit syllable structure from G2P */
  syllable?: Syllable;
  /** Duration in beats (usually 1) */
  beats: number;
}

export type VocalToneMood = 'pure' | 'warm' | 'bright' | 'airy';

export interface SeqNoteTimbre {
  vowel?: number;
  breath?: number;
  purity?: number;
  mood?: VocalToneMood;
}

export interface SeqNoteEvent {
  id: string;
  /** 0-based start step index */
  startStep: number;
  /** Duration in sequencer steps (>= 1) */
  lengthSteps: number;
  /** MIDI pitch within the angel's tessitura */
  midi: number;
  /** Lyric word/syllable/vowel for this sustained note */
  lyric: string;
  /** Optional explicit G2P syllable */
  syllable?: Syllable;
  /** Optional captured stage vocal timbre */
  timbre?: SeqNoteTimbre;
}

export interface SequencerTrack {
  angelIndex: number;
  notes: SeqNoteEvent[];
  steps: SequencerStep[];
}

export interface SequencerPreset {
  id: string;
  title: string;
  subtitle: string;
  bpm: number;
  stepCount: 8 | 16 | 32 | 64;
  /** Shared lyric phrase string for quick re-parsing */
  sharedLyrics: string;
  tracks: [SequencerTrack, SequencerTrack, SequencerTrack, SequencerTrack];
}

export interface SequencerPattern {
  id: string;
  name: string;
  stepCount: 8 | 16 | 32 | 64;
  sharedLyrics: string;
  tracks: [SequencerTrack, SequencerTrack, SequencerTrack, SequencerTrack];
}

export type PlaybackMode = 'pattern' | 'song';
export type SequencerTab = 'roll' | 'song' | 'library';

export interface SavedSong {
  id: string;
  title: string;
  author: string;
  description: string;
  bpm: number;
  glide?: number;
  createdAt: string;
  isBuiltin?: boolean;
  patterns: SequencerPattern[];
  songOrder: string[];
}

export interface SequencerState {
  isOpen: boolean;
  isPlaying: boolean;
  loop: boolean;
  bpm: number;
  glide: number;
  stepCount: 8 | 16 | 32 | 64;
  currentStep: number;
  selectedStep: number;
  selectedTrack: number;
  selectedNoteId: string | null;
  defaultNoteLength: number;
  showGhostNotes: boolean;
  backingAccompaniment: boolean;
  trackMuted: [boolean, boolean, boolean, boolean];
  trackSolo: number | null;
  captureTargetStep: number;
  captureLengthSteps: number;
  cmudictLoaded: boolean;
  cmudictLoading: boolean;
  sharedLyrics: string;
  tracks: [SequencerTrack, SequencerTrack, SequencerTrack, SequencerTrack];
  activeTab: SequencerTab;
  playbackMode: PlaybackMode;
  patterns: SequencerPattern[];
  activePatternIndex: number;
  songOrder: string[];
  playingSongSlot: number;
  currentSongTitle: string;
  currentSongAuthor: string;
  stagePlayerActive: boolean;
  isExportingWav: boolean;
  exportProgress: number;
}
