//! One angel: a CHIMERA engine, its live singer, and everything the web app's AudioWorklet did
//! around it (breath-trouble gate waver, DC blocker, slew limiter, soft saturation, top-end
//! smoothing, resampling from the synthesis rate to the host's). Real time once built: rendering,
//! notes, tuning, expression and telemetry neither allocate nor block.

use core::ptr::NonNull;

use chimera::anatomy::human::{ArticKey, ArticPatch, BodyMix};
use chimera::control::score::{Gesture, Targets};
use chimera::engine::{Engine, SUB_BLOCK};
use chimera::math::midi_to_hz;
use chimera::voice::human_voice::{HumanVoice, SourcePatch, VoiceTelemetry};

use crate::singer::ChoirSinger;
use crate::text::{Lyrics, Speech};
use crate::tuning::{TuneIn, TuneOut, compute};

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Mode {
    /// keys set the pitch of the angel's tuned vowel (the web app's stage)
    Vowel = 0,
    /// each note sings the next lyric syllable
    Sing = 1,
    /// each note says the next line of text
    Speak = 2,
}

impl Mode {
    pub fn from_i32(x: i32) -> Mode {
        match x {
            1 => Mode::Sing,
            2 => Mode::Speak,
            _ => Mode::Vowel,
        }
    }
}

const MAX_KEYS: usize = 16;
const EXPR_STEP: usize = 64;
const SPEECH_LEAD: f64 = 0.03;
/// How long the tract gets to take its shape before a note that starts from silence (s).
const SETTLE_SECONDS: f64 = 0.024;
/// Silence this long (s) with nothing held puts the angel to sleep (no CPU).
const SLEEP_AFTER: f64 = 0.75;
pub const TELE_AREAS: usize = 160;

/// Telemetry for the editor (C layout, see tta_core.h).
#[repr(C)]
#[derive(Clone, Copy)]
pub struct Telemetry {
    pub f0: f64,
    pub out_rms: f64,
    pub level_rms: f64,
    pub p_lung: f64,
    pub voicing: f64,
    pub gate: f64,
    pub noise: f64,
    pub velum_port: f64,
    pub ph_len: f64,
    pub or_len: f64,
    pub sleeping: i32,
    pub n_ph: i32,
    pub n_or: i32,
    pub mode: i32,
    pub artic: [f32; 17],
    pub areas: [f32; TELE_AREAS],
}

impl Default for Telemetry {
    fn default() -> Self {
        Telemetry {
            f0: 0.0,
            out_rms: 0.0,
            level_rms: 0.0,
            p_lung: 0.0,
            voicing: 0.0,
            gate: 0.0,
            noise: 0.0,
            velum_port: 0.0,
            ph_len: 0.0,
            or_len: 0.0,
            sleeping: 1,
            n_ph: 0,
            n_or: 0,
            mode: 0,
            artic: [0.0; 17],
            areas: [0.0; TELE_AREAS],
        }
    }
}

pub struct Angel {
    pub index: usize,
    engine: Engine,
    singer: ChoirSinger,
    mode: Mode,
    host_rate: f64,
    internal_rate: f64,
    // resampler (internal → host), Catmull-Rom as the web worklet
    resample: bool,
    step: f64,
    buf: Vec<f32>,
    buf_count: usize,
    read_pos: f64,
    scratch: Vec<f32>,
    // post chain
    dc_x: f32,
    dc_y: f32,
    prev: f32,
    lp: f32,
    lp_coef: f32,
    drive: f32,
    // tuning
    body: BodyMix,
    tune_in: TuneIn,
    tune: TuneOut,
    glide: f64,
    sung_vibrato: f64,
    // vowel mode keys (most recent last)
    keys: [f64; MAX_KEYS],
    n_keys: usize,
    base_gate: f64,
    smoothed_gate: f64,
    last_gate: f64,
    breath_phase: f64,
    // expression
    expr_target: [f64; 3],
    expr_now: [f64; 3],
    expr_moving: bool,
    expr_left: usize,
    expr_coef: f64,
    bend: f64,
    key_bend: f64,
    // speech
    speech: Option<NonNull<Speech>>,
    speaking_until: f64,
    // sleep
    silent: usize,
    sleep_after: usize,
    sleeping: bool,
    settle_left: usize,   // silent samples still to run so the tract reaches the next posture
    last_syllable: usize,
    sub_phase: usize,
    // telemetry
    tele: VoiceTelemetry,
    level_acc: f64,
    level_n: usize,
}

// The raw speech pointer is owned by the host, which keeps it alive while set.
unsafe impl Send for Angel {}

fn reserve_tele(t: &mut VoiceTelemetry) {
    t.artic.reserve(32);
    t.ph_areas.reserve(512);
    t.or_areas.reserve(512);
    t.pressure_rms.reserve(1024);
    t.flow.reserve(1024);
    t.glottal_area.reserve(1024);
    t.glottal_flow.reserve(1024);
    t.active.reserve(8);
}

impl Angel {
    /// Allocates: build on the message thread.
    pub fn new(index: usize, host_rate: f64, internal_rate: f64, female: f64, child: f64) -> Angel {
        chimera::init();
        let internal_rate = if internal_rate > 1000.0 { internal_rate } else { host_rate };
        let body = BodyMix::new(female, child);
        let mut engine = Engine::new(internal_rate);
        engine.set_body(body);
        let mut singer = ChoirSinger::new();
        singer.body = body;
        let resample = (internal_rate - host_rate).abs() > 0.5;
        let mut tele = VoiceTelemetry::default();
        reserve_tele(&mut tele);
        let mut a = Angel {
            index,
            engine,
            singer,
            mode: Mode::Vowel,
            host_rate,
            internal_rate,
            resample,
            step: internal_rate / host_rate,
            buf: vec![0.0; 16384],
            buf_count: 4,
            read_pos: 1.0,
            scratch: vec![0.0; SUB_BLOCK],
            dc_x: 0.0,
            dc_y: 0.0,
            prev: 0.0,
            lp: 0.0,
            lp_coef: 0.54,
            drive: 0.75,
            body,
            tune_in: TuneIn { vowel: 0.58, breath: 0.65, purity: 0.65, grace: 0.65 },
            tune: TuneOut::default(),
            glide: 0.12,
            sung_vibrato: 35.0,
            keys: [0.0; MAX_KEYS],
            n_keys: 0,
            base_gate: 0.0,
            smoothed_gate: 0.0,
            last_gate: -1.0,
            breath_phase: index as f64 * 1.73,
            expr_target: [1.0, 0.0, 0.0],
            expr_now: [1.0, 0.0, 0.0],
            expr_moving: false,
            expr_left: 0,
            expr_coef: 1.0 - (-(EXPR_STEP as f64 / internal_rate) / 0.012).exp(),
            bend: 1.0,
            key_bend: 1.0,
            speech: None,
            speaking_until: 0.0,
            silent: 0,
            sleep_after: (SLEEP_AFTER * internal_rate) as usize,
            sleeping: true,
            settle_left: 0,
            last_syllable: 0,
            sub_phase: 0,
            tele,
            level_acc: 0.0,
            level_n: 0,
        };
        a.set_post(3770.0, 0.75);
        a.apply_tune();
        // a voice's first control step sizes some buffers: do it here, not on the audio thread
        let mut tmp = [0.0f32; SUB_BLOCK];
        a.engine.render(&mut tmp);
        a.engine.telemetry(&mut a.tele);
        a
    }

    pub fn internal_rate(&self) -> f64 {
        self.internal_rate
    }

    /// A voice for `install_voice` (allocates: message thread).
    pub fn prepare_voice(internal_rate: f64, female: f64, child: f64) -> Box<HumanVoice> {
        Engine::prepare_voice(internal_rate, BodyMix::new(female, child))
    }

    /// Swap in a prepared voice; `v` receives the old one (free it on the message thread).
    pub fn install_voice(&mut self, v: &mut HumanVoice, female: f64, child: f64) {
        let body = BodyMix::new(female, child);
        self.singer.stop_all(&mut self.engine);
        self.engine.install_voice(v, body);
        self.body = body;
        self.singer.body = body;
        self.apply_tune();
        self.wake();
    }

    pub fn set_mode(&mut self, m: Mode) {
        if m == self.mode {
            return;
        }
        self.all_off(false);
        self.mode = m;
        self.apply_tune();
    }

    pub fn mode(&self) -> Mode {
        self.mode
    }

    /// The web worklet's post chain: `lp_hz` top-end smoothing, `drive` into tanh.
    pub fn set_post(&mut self, lp_hz: f64, drive: f64) {
        let fc = lp_hz.clamp(500.0, self.internal_rate * 0.45);
        self.lp_coef = (1.0 - (-2.0 * core::f64::consts::PI * fc / self.internal_rate).exp()) as f32;
        self.drive = drive.clamp(0.2, 3.0) as f32;
    }

    pub fn set_tune(&mut self, t: TuneIn, glide: f64, sung_vibrato: f64) {
        let changed = (t.vowel - self.tune_in.vowel).abs() > 1e-6
            || (t.breath - self.tune_in.breath).abs() > 1e-6
            || (t.purity - self.tune_in.purity).abs() > 1e-6
            || (t.grace - self.tune_in.grace).abs() > 1e-6
            || (glide - self.glide).abs() > 1e-6
            || (sung_vibrato - self.sung_vibrato).abs() > 1e-6;
        if !changed {
            return;
        }
        self.tune_in = t;
        self.glide = glide.clamp(0.0, 2.0);
        self.sung_vibrato = sung_vibrato.clamp(0.0, 200.0);
        self.apply_tune();
    }

    pub fn tune(&self) -> &TuneOut {
        &self.tune
    }

    fn apply_tune(&mut self) {
        self.tune = compute(self.body, self.tune_in);
        self.singer.vibrato = self.sung_vibrato;
        self.engine.set_sung_vibrato(self.sung_vibrato);
        let mut src = self.tune.source_patch();
        src.glide = Some(self.glide.max(0.015));
        let [pm, ba, va] = self.expr_now;
        src.pressure = Some(self.tune.pressure * pm);
        src.brightness = Some((self.tune.brightness + ba).clamp(0.0, 1.0));
        match self.mode {
            Mode::Vowel => {
                src.vibrato_depth = Some(self.tune.vibrato_depth + va);
                self.engine.set_artic(&self.tune.artic_patch(), Some(true));
            }
            Mode::Sing | Mode::Speak => {
                // the notes' own gestures carry the vibrato and the vowels; purity keeps its folds
                src.vibrato_depth = Some(va);
                let mut p = ArticPatch::default();
                p.set(ArticKey::Ventricular, self.tune.artic[ArticKey::Ventricular.index()]);
                p.set(ArticKey::Epilarynx, self.tune.artic[ArticKey::Epilarynx.index()]);
                self.engine.set_artic(&p, None);
            }
        }
        self.set_source(&src);
        if self.sleeping {
            self.request_settle();
        }
    }

    pub fn set_lyrics(&mut self, l: &Lyrics) {
        self.singer.set_syllables(&l.syls);
        self.last_syllable = 0;
        if self.sleeping && self.mode == Mode::Sing {
            self.singer.set_posture(&mut self.engine, 0);
            self.request_settle();
        }
    }

    /// # Safety
    /// `s` must stay alive until replaced (or the angel is dropped).
    pub unsafe fn set_speech(&mut self, s: Option<NonNull<Speech>>) {
        if self.mode == Mode::Speak {
            self.engine.stop_speech();
        }
        self.speech = s;
    }

    /// Pitch bend ratio from the host (wheel, tuning, detune).
    pub fn set_bend(&mut self, ratio: f64) {
        let r = if ratio.is_finite() && ratio > 0.0 { ratio } else { 1.0 };
        if (r - self.bend).abs() > 1e-9 {
            self.bend = r;
            self.engine.set_bend(self.bend * self.key_bend);
        }
    }

    /// Continuous expression: lung pressure ×, brightness +, vibrato + (cents).
    pub fn set_expression(&mut self, pressure_mul: f64, bright_add: f64, vib_add: f64) {
        let t = [pressure_mul.clamp(0.2, 2.5), bright_add.clamp(-1.0, 1.0), vib_add.clamp(0.0, 200.0)];
        if t != self.expr_target {
            self.expr_target = t;
            self.expr_moving = true;
        }
    }

    fn step_expression(&mut self) {
        let mut done = true;
        for k in 0..3 {
            let d = self.expr_target[k] - self.expr_now[k];
            if d.abs() > 1e-3 {
                self.expr_now[k] += d * self.expr_coef;
                done = false;
            } else {
                self.expr_now[k] = self.expr_target[k];
            }
        }
        let [pm, ba, va] = self.expr_now;
        let depth = if self.mode == Mode::Vowel { self.tune.vibrato_depth + va } else { va };
        self.set_source(&SourcePatch {
            pressure: Some(self.tune.pressure * pm),
            brightness: Some((self.tune.brightness + ba).clamp(0.0, 1.0)),
            vibrato_depth: Some(depth),
            ..Default::default()
        });
        if done {
            self.expr_moving = false;
        }
    }

    /// Every source change goes through here. With nothing scheduled (the normal state in Vowel
    /// mode), CHIMERA resets the vocal effort to the full-breath value on each change, ignoring how
    /// open the breath gate is, and its next control step puts it back: a click for every step of a
    /// knob, the mod wheel, aftertouch or a new pitch. While anything is scheduled it leaves the
    /// effort to the control step, so keep one gesture that targets nothing and never starts.
    fn set_source(&mut self, patch: &SourcePatch) {
        if self.engine.score().size() == 0 {
            let never = Gesture {
                t0: 1e12,
                t1: 2e12,
                ramp_in: 0.0,
                ramp_out: 0.0,
                strength: 0.0,
                targets: Targets::default(),
                speed: None,
                release_hold: None,
                label: None,
                tag: None,
            };
            self.engine.schedule(&[never], 0.0, false);
        }
        self.engine.set_source(patch);
    }

    fn wake(&mut self) {
        self.silent = 0;
        self.sleeping = false;
    }

    fn vowel_gate(&mut self, level: f64) {
        self.base_gate = level;
        if self.tune.breath_trouble <= 0.12 {
            self.smoothed_gate = level;
            self.engine.set_gate(level);
            self.last_gate = level;
        }
    }

    /// A note starts. `syllable`: lyric syllable / speech line to use (Sing, Speak).
    /// `gate`: the vowel's breath level (Vowel mode). Returns the syllable or line used (−1: none).
    pub fn note_on(&mut self, midi: f64, velocity: f64, gate: f64, syllable: i32, legato: bool) -> i32 {
        self.wake();
        if self.mode == Mode::Sing {
            let idx = syllable.max(0) as usize;
            let melisma_held = self.singer.is_sounding() && self.singer.is_melisma(idx);
            if !melisma_held {
                self.singer.set_posture(&mut self.engine, idx);
            }
        }
        match self.mode {
            Mode::Vowel => {
                let was_held = self.n_keys > 0;
                self.push_key(midi);
                let glide = if legato && was_held { self.glide.max(0.015) } else { 0.008 };
                self.set_source(&SourcePatch { f0: Some(midi_to_hz(midi)), glide: Some(glide), ..Default::default() });
                self.vowel_gate(gate.clamp(0.0, 1.5));
                -1
            }
            Mode::Sing => {
                let idx = syllable.max(0) as usize;
                self.last_syllable = idx;
                self.singer.breath_scale = 1.0;
                self.singer.note_on(&mut self.engine, idx, midi, velocity, legato) as i32
            }
            Mode::Speak => {
                let Some(sp) = self.speech else { return -1 };
                // SAFETY: the host keeps the speech alive while it is set
                let sp = unsafe { sp.as_ref() };
                if sp.lines.is_empty() {
                    return -1;
                }
                let line = (syllable.max(0) as usize) % sp.lines.len();
                let semis = (midi - 60.0).clamp(-24.0, 24.0);
                self.key_bend = 2f64.powf(semis / 12.0);
                self.engine.set_bend(self.bend * self.key_bend);
                let t0 = self.engine.schedule(&sp.lines[line], SPEECH_LEAD, true);
                self.speaking_until = t0 + sp.durations[line] + 0.5;
                line as i32
            }
        }
    }

    /// Let a silent angel's articulators reach the posture of its next note. A sleeping angel
    /// renders nothing, so its tract would freeze wherever it was (fully closed before the first
    /// note) and then move while the first breath came through: a pop on attack. The work is
    /// spread over the idle blocks, never done at note-on (that spike caused dropouts).
    fn settle_step(&mut self, host_samples: usize) {
        let mut n = ((host_samples as f64 * self.step).ceil() as usize).min(self.settle_left);
        self.settle_left -= n;
        let mut tmp = core::mem::take(&mut self.scratch);
        while n > 0 {
            let m = n.min(tmp.len());
            self.engine.render(&mut tmp[..m]);
            n -= m;
        }
        self.scratch = tmp;
    }

    fn request_settle(&mut self) {
        self.settle_left = (SETTLE_SECONDS * self.internal_rate) as usize;
    }

    /// Move the sounding note to a new pitch without a new syllable.
    pub fn retarget(&mut self, from: f64, to: f64) {
        self.wake();
        match self.mode {
            Mode::Vowel => {
                if let Some(k) = self.keys[..self.n_keys].iter_mut().rev().find(|k| (**k - from).abs() < 1e-6) {
                    *k = to;
                }
                self.set_source(&SourcePatch { f0: Some(midi_to_hz(to)), glide: Some(self.glide.max(0.015)), ..Default::default() });
            }
            Mode::Sing => self.singer.retarget(&mut self.engine, to),
            Mode::Speak => {
                self.key_bend = 2f64.powf((to - 60.0).clamp(-24.0, 24.0) / 12.0);
                self.engine.set_bend(self.bend * self.key_bend);
            }
        }
    }

    fn push_key(&mut self, midi: f64) {
        self.remove_key(midi);
        if self.n_keys == MAX_KEYS {
            self.keys.copy_within(1.., 0);
            self.n_keys -= 1;
        }
        self.keys[self.n_keys] = midi;
        self.n_keys += 1;
    }

    fn remove_key(&mut self, midi: f64) {
        if let Some(p) = self.keys[..self.n_keys].iter().position(|k| (*k - midi).abs() < 1e-6) {
            self.keys.copy_within(p + 1..self.n_keys, p);
            self.n_keys -= 1;
        }
    }

    /// A note ends. `next_is_melisma` (Sing): keep the vowel for the next note.
    pub fn note_off(&mut self, midi: f64, next_is_melisma: bool) {
        match self.mode {
            Mode::Vowel => {
                self.remove_key(midi);
                if self.n_keys > 0 {
                    let last = self.keys[self.n_keys - 1];
                    self.set_source(&SourcePatch { f0: Some(midi_to_hz(last)), glide: Some(self.glide.max(0.015)), ..Default::default() });
                } else {
                    self.vowel_gate(0.0);
                }
            }
            Mode::Sing => {
                if self.singer.sounding_midi().is_some_and(|m| (m - midi).abs() < 1e-6) {
                    self.singer.note_off(&mut self.engine, next_is_melisma);
                }
            }
            Mode::Speak => {}
        }
    }

    pub fn is_melisma(&self, syllable: i32) -> bool {
        syllable >= 0 && self.singer.is_melisma(syllable as usize)
    }

    pub fn all_off(&mut self, hard: bool) {
        self.singer.stop_all(&mut self.engine);
        self.n_keys = 0;
        self.vowel_gate(0.0);
        self.base_gate = 0.0;
        self.smoothed_gate = 0.0;
        self.engine.set_gate(0.0);
        if self.mode == Mode::Speak || hard {
            self.engine.stop_speech();
            self.speaking_until = 0.0;
        }
        self.key_bend = 1.0;
        self.engine.set_bend(self.bend);
    }

    fn busy(&self) -> bool {
        self.n_keys > 0 || self.base_gate > 0.001 || self.singer.is_sounding() || self.engine.clock() < self.speaking_until
    }

    /// The web worklet's breath-trouble diaphragm waver (Vowel mode only).
    fn breath_modulation(&mut self, dt: f64) {
        if self.mode != Mode::Vowel || self.base_gate <= 0.01 || self.tune.breath_trouble <= 0.12 {
            return;
        }
        self.breath_phase += dt;
        let t = self.breath_phase;
        let trouble = self.tune.breath_trouble;
        let cycle = (t * 0.56 + self.index as f64 * 0.27).rem_euclid(1.0);
        let mut gasp = 1.0;
        if cycle > 0.72 && cycle < 0.90 {
            let u = (cycle - 0.72) / 0.18;
            gasp = 1.0 - trouble * 0.52 * (core::f64::consts::PI * u).sin();
        } else if cycle >= 0.90 {
            let u = (cycle - 0.90) / 0.10;
            gasp = 1.0 + trouble * 0.18 * (core::f64::consts::PI * u).sin();
        }
        let flutter = 1.0 + trouble * 0.14 * ((t * 17.5 + self.index as f64).sin() * 0.6 + (t * 27.3).sin() * 0.4);
        let target = (self.base_gate * gasp * flutter).clamp(0.12, 1.22);
        let alpha = (dt * 18.0).min(1.0);
        self.smoothed_gate += (target - self.smoothed_gate) * alpha;
        if (self.smoothed_gate - self.last_gate).abs() > 0.0025 {
            self.engine.set_gate(self.smoothed_gate);
            self.last_gate = self.smoothed_gate;
        }
    }

    /// Render internal-rate samples (post-processed) into `out`.
    fn generate(&mut self, out: &mut [f32]) {
        let mut i = 0;
        while i < out.len() {
            if self.sub_phase == 0 {
                self.breath_modulation(SUB_BLOCK as f64 / self.internal_rate);
            }
            let mut n = (SUB_BLOCK - self.sub_phase).min(out.len() - i);
            if self.expr_moving {
                if self.expr_left == 0 {
                    self.step_expression();
                    self.expr_left = EXPR_STEP;
                }
                n = n.min(self.expr_left);
                self.expr_left -= n;
            }
            self.engine.render(&mut out[i..i + n]);
            self.sub_phase = (self.sub_phase + n) % SUB_BLOCK;
            i += n;
        }
        let mut max_abs = 0f32;
        for s in out.iter_mut() {
            let x = if s.is_finite() { *s } else { 0.0 };
            // DC blocker, one-sample slew limiter, soft saturation, top-end smoothing
            let dc = x - self.dc_x + 0.996 * self.dc_y;
            self.dc_x = x;
            self.dc_y = dc;
            let diff = dc - self.prev;
            let slewed = if diff > 0.24 { self.prev + 0.24 } else if diff < -0.24 { self.prev - 0.24 } else { dc };
            self.prev = slewed;
            let soft = (slewed * self.drive).tanh() * 0.85;
            self.lp += self.lp_coef * (soft - self.lp);
            if self.lp.abs() < 1e-20 {
                self.lp = 0.0;
            }
            *s = self.lp;
            max_abs = max_abs.max(self.lp.abs());
        }
        if !self.busy() && max_abs < 1e-5 {
            self.silent += out.len();
            if self.silent > self.sleep_after {
                self.sleeping = true;
                if self.mode == Mode::Sing {
                    self.singer.set_posture(&mut self.engine, self.last_syllable + 1);
                }
                self.request_settle();
            }
        } else {
            self.silent = 0;
        }
    }

    pub fn is_active(&self) -> bool {
        !self.sleeping
    }

    /// Render `out.len()` host-rate samples (mono).
    pub fn render(&mut self, out: &mut [f32]) {
        if self.sleeping {
            if self.settle_left > 0 {
                self.settle_step(out.len());
            }
            out.fill(0.0);
            return;
        }
        if !self.resample {
            self.generate(out);
        } else {
            let end = self.read_pos + out.len() as f64 * self.step;
            let needed = end.ceil() as usize + 3;
            while self.buf_count < needed && self.buf_count < self.buf.len() {
                let chunk = (needed - self.buf_count).clamp(32, SUB_BLOCK).min(self.buf.len() - self.buf_count);
                let mut tmp = core::mem::take(&mut self.scratch);
                self.generate(&mut tmp[..chunk]);
                self.buf[self.buf_count..self.buf_count + chunk].copy_from_slice(&tmp[..chunk]);
                self.scratch = tmp;
                self.buf_count += chunk;
            }
            let mut pos = self.read_pos;
            let b = &self.buf;
            for o in out.iter_mut() {
                let idx = pos as usize;
                let frac = (pos - idx as f64) as f32;
                let i0 = idx.saturating_sub(1);
                let (y0, y1, y2, y3) = (b[i0], b[idx], b[(idx + 1).min(b.len() - 1)], b[(idx + 2).min(b.len() - 1)]);
                let a0 = -0.5 * y0 + 1.5 * y1 - 1.5 * y2 + 0.5 * y3;
                let a1 = y0 - 2.5 * y1 + 2.0 * y2 - 0.5 * y3;
                let a2 = -0.5 * y0 + 0.5 * y2;
                *o = ((a0 * frac + a1) * frac + a2) * frac + y1;
                pos += self.step;
            }
            let consume = (pos as usize).saturating_sub(1);
            if consume < self.buf_count {
                self.buf.copy_within(consume..self.buf_count, 0);
                self.buf_count -= consume;
                self.read_pos = pos - consume as f64;
            } else {
                self.buf_count = 4;
                self.buf[..4].fill(0.0);
                self.read_pos = 1.0;
            }
            if self.sleeping {
                // went to sleep mid-block: start clean next time
                self.buf_count = 4;
                self.buf[..4].fill(0.0);
                self.read_pos = 1.0;
            }
        }
        let mut acc = 0.0;
        for s in out.iter() {
            acc += (*s as f64) * (*s as f64);
        }
        self.level_acc += acc;
        self.level_n += out.len();
    }

    /// Take a telemetry snapshot (resets the interval levels).
    pub fn telemetry(&mut self, t: &mut Telemetry) {
        t.mode = self.mode as i32;
        t.sleeping = self.sleeping as i32;
        t.level_rms = if self.level_n > 0 { (self.level_acc / self.level_n as f64).sqrt() } else { 0.0 };
        self.level_acc = 0.0;
        self.level_n = 0;
        if self.sleeping {
            t.out_rms = 0.0;
            t.p_lung = 0.0;
            t.voicing = 0.0;
            t.gate = 0.0;
            return;
        }
        self.engine.telemetry(&mut self.tele);
        let v = &self.tele;
        t.f0 = v.f0;
        t.out_rms = v.out_rms;
        t.p_lung = v.p_lung;
        t.voicing = v.voicing;
        t.gate = v.gate;
        t.noise = v.noise_level;
        t.velum_port = v.velum_port;
        t.ph_len = v.ph_len;
        t.or_len = v.or_len;
        for (k, a) in v.artic.iter().take(17).enumerate() {
            t.artic[k] = *a;
        }
        let n_ph = v.ph_areas.len().min(TELE_AREAS);
        let n_or = v.or_areas.len().min(TELE_AREAS - n_ph);
        t.areas[..n_ph].copy_from_slice(&v.ph_areas[..n_ph]);
        t.areas[n_ph..n_ph + n_or].copy_from_slice(&v.or_areas[..n_or]);
        t.n_ph = n_ph as i32;
        t.n_or = n_or as i32;
    }

    pub fn host_rate(&self) -> f64 {
        self.host_rate
    }
}
