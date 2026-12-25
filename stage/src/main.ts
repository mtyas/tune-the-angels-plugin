// The plugin's 3D performance stage: the web app's cathedral scene, driven by the plugin.
// The plugin streams the choir's state ~30 times a second through JUCE's native integration;
// opened in a normal browser (npm run dev) it plays a small demo instead.
import './style.css';
import { HARMONY_DEFS } from './choir/harmonies';
import { ChristmasStage3D } from './scene/ChristmasStage3D';
import type { AngelComputedState, AngelTelemetry, QualityMode } from './types';

interface AngelMsg {
  on: boolean;
  aud: boolean;
  voiced: boolean;
  sleep: boolean;
  f0: number;
  rms: number;
  pl: number;
  vo: number;
  ns: number;
  vp: number;
  gate: number;
  art: number[];
  ph: number[];
  or: number[];
  vh: number;
  bt: number;
  gh: number;
  dev: number;
}

interface StateMsg {
  a: AngelMsg[];
  prox: number;
  near: number;
  lock: number;
  chord: string;
  cel: number;
  celH: number;
  celName: string;
  rev: number;
  pre: string;
  cur: string;
  post: string;
  fun: boolean;
}

interface ConfigMsg {
  sel?: number;
  viewAll?: boolean;
  xray?: boolean;
  quality?: QualityMode;
  hud?: boolean;
}

interface JuceBackend {
  addEventListener(id: string, fn: (payload: unknown) => void): unknown;
  emitEvent(id: string, payload: unknown): void;
}

const juce = (window as unknown as { __JUCE__?: { backend?: JuceBackend } }).__JUCE__?.backend;

const stageEl = document.getElementById('stage') as HTMLElement;
const stage = new ChristmasStage3D(stageEl);
stage.setViewAllMode(true);

const chordName = document.getElementById('chordName') as HTMLElement;
const lockFill = document.getElementById('lockFill') as HTMLElement;
const lockBar = document.getElementById('lockBar') as HTMLElement;
const lyric = document.getElementById('lyric') as HTMLElement;
const banner = document.getElementById('banner') as HTMLElement;
const bannerTitle = document.getElementById('bannerTitle') as HTMLElement;
const bannerSub = document.getElementById('bannerSub') as HTMLElement;
const hud = document.getElementById('hud') as HTMLElement;

const states: AngelComputedState[] = [0, 1, 2, 3].map(() => ({
  f0: 0,
  noteName: '',
  centsOffNearest: 0,
  vowelIpa: 'ɑ',
  vowelLabel: 'Ah',
  artic: {},
  source: {},
  breathTrouble: 0,
  vocalHealth: 1,
  vowelHealth: 1,
  breathHealth: 1,
  purityHealth: 1,
  graceHealth: 1,
  statusHint: '',
}));
const teles: AngelTelemetry[] = [0, 1, 2, 3].map((i) => ({ index: i, f0: 0, voicing: 0, pLung: 0, outRms: 0, noiseLevel: 0, eco: false }));
const devs = [0, 0, 0, 0];
const awake = [false, false, false, false];
const muted = [false, false, false, false];
let lastCelebration = -1;
let lastReverb = -1;
let bannerTimer = 0;
let hudOn = true;

function applyState(s: StateMsg): void {
  for (let i = 0; i < 4; i++) {
    const a = s.a[i];
    if (!a) continue;
    const st = states[i];
    st.f0 = a.f0;
    st.vocalHealth = a.vh;
    st.breathTrouble = a.bt;
    st.graceHealth = a.gh;
    const t = teles[i];
    t.sleeping = a.sleep;
    t.f0 = a.f0;
    t.voicing = a.vo;
    t.pLung = a.pl;
    t.outRms = a.rms;
    t.noiseLevel = a.ns;
    t.velumPort = a.vp;
    t.gate = a.gate;
    t.artic = a.art;
    t.phAreas = a.ph;
    t.orAreas = a.or;
    devs[i] = a.dev;

    const isAwake = a.on && (!a.sleep || a.voiced);
    if (isAwake !== awake[i]) {
      awake[i] = isAwake;
      stage.setAngelAwake(i, isAwake);
    }
    const isMuted = !a.aud;
    if (isMuted !== muted[i]) {
      muted[i] = isMuted;
      stage.setAngelMuted(i, isMuted);
    }
  }

  stage.setHarmonyProximity(s.prox, s.near >= 0 ? HARMONY_DEFS[s.near] ?? null : null);
  if (s.rev !== lastReverb) {
    lastReverb = s.rev;
    stage.setReverbLevel(s.rev);
  }

  chordName.textContent = s.chord;
  lockBar.style.display = s.fun ? 'block' : 'none';
  lockFill.style.width = `${Math.round(Math.max(0, Math.min(1, s.lock)) * 100)}%`;

  lyric.innerHTML = '';
  if (s.pre || s.cur || s.post) {
    const pre = document.createElement('span');
    pre.className = 'sung';
    pre.textContent = s.pre;
    const cur = document.createElement('span');
    cur.className = 'current';
    cur.textContent = s.cur;
    const post = document.createElement('span');
    post.textContent = s.post;
    lyric.append(pre, cur, post);
  }

  if (lastCelebration < 0) lastCelebration = s.cel;
  if (s.cel !== lastCelebration) {
    lastCelebration = s.cel;
    const def = HARMONY_DEFS[s.celH];
    if (def) {
      stage.triggerHarmonyCelebration(def);
      bannerTitle.textContent = def.poeticName;
      bannerTitle.style.color = def.color;
      bannerSub.textContent = s.celName;
      banner.classList.add('show');
      window.clearTimeout(bannerTimer);
      bannerTimer = window.setTimeout(() => banner.classList.remove('show'), 3600);
    }
  }
}

function applyConfig(c: ConfigMsg): void {
  if (c.viewAll !== undefined) stage.setViewAllMode(c.viewAll);
  if (c.sel !== undefined) stage.setSelectedAngel(c.sel);
  if (c.xray !== undefined) stage.setShowTract(c.xray);
  if (c.quality !== undefined) stage.setQualityMode(c.quality);
  if (c.hud !== undefined) {
    hudOn = c.hud;
    hud.style.display = hudOn ? 'block' : 'none';
  }
}

stage.onAngelClick = (index: number) => {
  stage.setSelectedAngel(index);
  juce?.emitEvent('angelClick', { index });
};

if (juce) {
  juce.addEventListener('state', (p) => applyState(p as StateMsg));
  juce.addEventListener('config', (p) => applyConfig(p as ConfigMsg));
  juce.emitEvent('ready', {});
} else {
  // standalone preview: a slow demo chord so the scene can be developed in a browser
  const demoMidis = [48, 55, 64, 72];
  window.setInterval(() => {
    const t = performance.now() / 1000;
    const singing = Math.sin(t * 0.5) > -0.3;
    applyState({
      a: demoMidis.map((m, i) => ({
        on: true,
        aud: true,
        voiced: singing,
        sleep: !singing,
        f0: 440 * Math.pow(2, (m - 69) / 12),
        rms: singing ? 0.05 + 0.02 * Math.sin(t * 3 + i) : 0,
        pl: singing ? 8000 : 0,
        vo: singing ? 1 : 0,
        ns: 0,
        vp: 0,
        gate: singing ? 1 : 0,
        art: [],
        ph: [],
        or: [],
        vh: 0.9,
        bt: 0,
        gh: 0.9,
        dev: 0,
      })),
      prox: singing ? 0.8 : 0,
      near: 0,
      lock: (t * 0.2) % 1,
      chord: singing ? 'C Major Triad' : 'The choir is resting',
      cel: Math.floor(t / 12),
      celH: Math.floor(t / 12) % HARMONY_DEFS.length,
      celName: 'C Major Triad',
      rev: 4,
      pre: 'Glo',
      cur: 'ri',
      post: '-a in ex-cel-sis',
      fun: true,
    });
  }, 33);
}

let last = performance.now();
const start = last;
function frame(now: number): void {
  requestAnimationFrame(frame);
  // while every angel sleeps only the candles and the snow move: 30 pictures a second are plenty
  if (awake.every((a) => !a) && now - last < 30) return;
  const dt = Math.min(0.1, (now - last) / 1000);
  last = now;
  if (!document.hidden) stage.render(dt, (now - start) / 1000, states, teles, devs);
}
requestAnimationFrame(frame);
