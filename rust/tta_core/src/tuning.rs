//! The angels' five "tune" controls (Vowel, Breath, Purity, Grace + pitch) mapped onto CHIMERA's
//! articulators and glottal source. A faithful port of `computeAngelState` from the Tune the
//! Angels web app (src/choir/angelsConfig.ts), so presets sound the same in the plugin.

use chimera::anatomy::human::{ArticKey, ArticPatch, BodyMix, N_ARTIC, NEUTRAL};
use chimera::phonetics::planner::vowel_table;
use chimera::voice::human_voice::SourcePatch;

pub type Artic = [f64; N_ARTIC];

// articulator indices (ArticKey order)
const JAW: usize = 0;
const TB_X: usize = 1;
const TB_Y: usize = 2;
const TT_X: usize = 3;
const TT_Y: usize = 4;
const ROOT: usize = 6;
const LIP_AP: usize = 7;
const LIP_PROT: usize = 8;
const LIP_WIDTH: usize = 9;
const VELUM: usize = 11;
const LARYNX: usize = 12;
const EPILARYNX: usize = 13;
const VENTRICULAR: usize = 14;

fn clamp01(v: f64) -> f64 {
    if v.is_nan() { 0.0 } else { v.clamp(0.0, 1.0) }
}

/// Calibrated vowel posture for a continuous body mix (male/female/child blend).
pub fn blended_vowel(body: BodyMix, ipa: &str) -> Artic {
    let neutral = NEUTRAL.to_array();
    let table = vowel_table();
    let mut out = neutral;
    let weights = body.weights();
    for k in 0..N_ARTIC {
        let mut sum = 0.0;
        let mut total = 0.0;
        for (name, w) in weights.iter() {
            if *w <= 0.0001 {
                continue;
            }
            let key = match name {
                chimera::anatomy::human::BodyName::Male => "male",
                chimera::anatomy::human::BodyName::Female => "female",
                chimera::anatomy::human::BodyName::Child => "child",
            };
            let v = table.get(key).and_then(|t| t.get(ipa)).and_then(|t| t.artic.values[k]).unwrap_or(neutral[k]);
            sum += v * w;
            total += w;
        }
        out[k] = if total > 0.0 { sum / total } else { neutral[k] };
    }
    out
}

fn lerp(a: &Artic, b: &Artic, t: f64) -> Artic {
    let t = clamp01(t);
    let mut o = *a;
    for k in 0..N_ARTIC {
        o[k] = a[k] + (b[k] - a[k]) * t;
    }
    o
}

fn bell(x: f64, lo: f64, hi: f64, falloff: f64) -> f64 {
    if x >= lo && x <= hi {
        return 1.0;
    }
    let d = if x < lo { lo - x } else { x - hi };
    clamp01(1.0 - d / falloff)
}

#[derive(Clone, Copy, Debug, Default)]
pub struct TuneIn {
    pub vowel: f64,
    pub breath: f64,
    pub purity: f64,
    pub grace: f64,
}

/// Index of the vowel label shown in the UI.
#[repr(i32)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub enum VowelLabel {
    PinchedNasal = 0,
    #[default]
    Oo = 1,
    Oh = 2,
    Ah = 3,
    Eh = 4,
    Ee = 5,
    Grimace = 6,
}

/// Which problem the health hint reports (most severe first).
#[repr(i32)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub enum Hint {
    #[default]
    Heavenly = 0,
    AlmostPure = 1,
    PinchedNasal = 2,
    OverSpread = 3,
    Gasping = 4,
    OverBlown = 5,
    RaspyFry = 6,
    PinchedThroat = 7,
    DrunkenWobble = 8,
}

#[derive(Clone, Copy, Debug, Default)]
pub struct TuneOut {
    pub artic: Artic,
    pub pressure: f64,
    pub breathiness: f64,
    pub tension: f64,
    pub fry: f64,
    pub roughness: f64,
    pub brightness: f64,
    pub vibrato_depth: f64,
    pub vibrato_rate: f64,
    pub drift: f64,
    pub breath_trouble: f64,
    pub vowel_health: f64,
    pub breath_health: f64,
    pub purity_health: f64,
    pub grace_health: f64,
    pub vocal_health: f64,
    pub vowel_label: VowelLabel,
    pub hint: Hint,
}

impl TuneOut {
    pub fn artic_patch(&self) -> ArticPatch {
        let mut p = ArticPatch::default();
        for k in ArticKey::ALL {
            p.values[k.index()] = Some(self.artic[k.index()]);
        }
        p
    }

    /// The glottal source (no f0: the keys set it).
    pub fn source_patch(&self) -> SourcePatch {
        SourcePatch {
            pressure: Some(self.pressure),
            breathiness: Some(self.breathiness),
            tension: Some(self.tension),
            fry: Some(self.fry),
            roughness: Some(self.roughness),
            vibrato_depth: Some(self.vibrato_depth),
            vibrato_rate: Some(self.vibrato_rate),
            drift: Some(self.drift),
            voiced: Some(true),
            brightness: Some(self.brightness),
            ..Default::default()
        }
    }
}

struct Stop {
    pos: f64,
    ipa: &'static str,
    label: VowelLabel,
}

const STOPS: [Stop; 5] = [
    Stop { pos: 0.20, ipa: "u", label: VowelLabel::Oo },
    Stop { pos: 0.39, ipa: "o", label: VowelLabel::Oh },
    Stop { pos: 0.58, ipa: "ɑ", label: VowelLabel::Ah },
    Stop { pos: 0.74, ipa: "ɛ", label: VowelLabel::Eh },
    Stop { pos: 0.88, ipa: "i", label: VowelLabel::Ee },
];

/// The web app's `computeAngelState`, minus pitch (handled by the keys).
pub fn compute(body: BodyMix, input: TuneIn) -> TuneOut {
    let vowel = clamp01(input.vowel);
    let breath = clamp01(input.breath);
    let purity = clamp01(input.purity);
    let grace = clamp01(input.grace);

    // 1. vowel sculpture
    let u = blended_vowel(body, "u");
    let i = blended_vowel(body, "i");
    let mut artic: Artic;
    let label;
    if vowel < 0.20 {
        let t = vowel / 0.20;
        let mut pinched = u;
        pinched[JAW] = 0.16;
        pinched[TB_X] = 3.4;
        pinched[TB_Y] = 7.9;
        pinched[TT_X] = 6.5;
        pinched[TT_Y] = 7.8;
        pinched[ROOT] = -0.78;
        pinched[LIP_AP] = 0.18;
        pinched[LIP_PROT] = -0.05;
        pinched[LIP_WIDTH] = 0.72;
        pinched[VELUM] = 0.96;
        pinched[LARYNX] = 1.15;
        pinched[EPILARYNX] = 0.82;
        let mut target = u;
        target[VELUM] = -0.18;
        target[EPILARYNX] = 0.12;
        artic = lerp(&pinched, &target, t);
        label = if vowel < 0.13 { VowelLabel::PinchedNasal } else { VowelLabel::Oo };
    } else if vowel > 0.88 {
        let t = (vowel - 0.88) / 0.12;
        let mut target = i;
        target[VELUM] = -0.18;
        target[EPILARYNX] = 0.16;
        let mut grimace = i;
        grimace[JAW] = 2.35;
        grimace[TB_X] = 4.35;
        grimace[TB_Y] = 5.55;
        grimace[TT_X] = 7.2;
        grimace[TT_Y] = 6.4;
        grimace[ROOT] = -0.68;
        grimace[LIP_AP] = 2.15;
        grimace[LIP_PROT] = -0.12;
        grimace[LIP_WIDTH] = 1.0;
        grimace[VELUM] = 0.52;
        grimace[LARYNX] = 1.38;
        grimace[EPILARYNX] = 0.72;
        artic = lerp(&target, &grimace, t);
        label = if vowel > 0.925 { VowelLabel::Grimace } else { VowelLabel::Ee };
    } else {
        let mut l = 0;
        let mut r = STOPS.len() - 1;
        for k in 0..STOPS.len() - 1 {
            if vowel >= STOPS[k].pos && vowel <= STOPS[k + 1].pos {
                l = k;
                r = k + 1;
                break;
            }
        }
        let span = (STOPS[r].pos - STOPS[l].pos).max(0.001);
        let t = (vowel - STOPS[l].pos) / span;
        artic = lerp(&blended_vowel(body, STOPS[l].ipa), &blended_vowel(body, STOPS[r].ipa), t);
        artic[VELUM] = -0.18;
        artic[EPILARYNX] = 0.08 + 0.06 * vowel;
        label = if t < 0.5 { STOPS[l].label } else { STOPS[r].label };
    }

    // 2. breath steadiness
    let (pressure, mut breathiness, breath_trouble, strain);
    if breath < 0.42 {
        let bad = (0.42 - breath) / 0.42;
        pressure = 9.8 - bad * 4.3;
        breathiness = 0.13 + bad * 0.45;
        breath_trouble = clamp01(bad * 0.92);
        strain = 0.0;
    } else if breath > 0.84 {
        let over = (breath - 0.84) / 0.16;
        pressure = 12.2 + over * 3.8;
        breathiness = 0.08;
        breath_trouble = over * 0.45;
        strain = over * 0.24;
    } else {
        let u = (breath - 0.42) / 0.42;
        pressure = 9.8 + u * 2.4;
        breathiness = 0.13 - u * 0.06;
        breath_trouble = 0.0;
        strain = 0.0;
    }

    // 3. purity
    let (fry, roughness, mut tension, brightness, ventricular, extra_epi);
    if purity < 0.42 {
        let bad = (0.42 - purity) / 0.42;
        fry = bad * 0.30;
        roughness = 0.05 + bad * 0.23;
        tension = 0.50 - bad * 0.04;
        brightness = 0.26 - bad * 0.10;
        ventricular = bad * 0.20;
        extra_epi = 0.0;
    } else if purity > 0.86 {
        let pinch = (purity - 0.86) / 0.14;
        fry = 0.0;
        roughness = 0.04 + pinch * 0.10;
        tension = 0.52 + pinch * 0.04;
        brightness = 0.36 + pinch * 0.26;
        ventricular = 0.0;
        extra_epi = pinch * 0.34;
    } else {
        let u = (purity - 0.42) / 0.44;
        fry = 0.0;
        tension = 0.48 + u * 0.02;
        brightness = 0.22 + purity * 0.22;
        roughness = 0.03 - u * 0.015;
        ventricular = 0.0;
        extra_epi = 0.0;
    }
    tension = (tension + strain * 0.25).clamp(0.45, 0.58);
    artic[VENTRICULAR] = ventricular;
    artic[EPILARYNX] = (artic[EPILARYNX] + extra_epi).min(1.0);
    breathiness = breathiness.max(0.0);

    // 4. grace
    let (drift, vibrato_depth, vibrato_rate);
    if grace < 0.42 {
        let w = (0.42 - grace) / 0.42;
        drift = 4.0 + w * 42.0;
        vibrato_depth = 22.0 + w * 78.0;
        vibrato_rate = 5.6 + w * 3.8;
    } else if grace > 0.88 {
        let rigid = (grace - 0.88) / 0.12;
        drift = 0.6 * (1.0 - rigid * 0.5);
        vibrato_depth = 6.0 * (1.0 - rigid * 0.65);
        vibrato_rate = 5.4;
    } else {
        let u = (grace - 0.42) / 0.46;
        drift = 1.2 - u * 0.6;
        vibrato_depth = 9.0 - u * 3.0;
        vibrato_rate = 5.4 + u * 0.2;
    }

    let vowel_health = bell(vowel, 0.17, 0.90, 0.11);
    let breath_health = bell(breath, 0.38, 0.85, 0.20);
    let purity_health = bell(purity, 0.38, 0.87, 0.20);
    let grace_health = bell(grace, 0.38, 0.96, 0.22);
    let vocal_health = vowel_health * 0.27 + breath_health * 0.27 + purity_health * 0.25 + grace_health * 0.21;

    let mut worst = [
        (vowel_health, if vowel < 0.2 { Hint::PinchedNasal } else { Hint::OverSpread }),
        (breath_health, if breath < 0.4 { Hint::Gasping } else { Hint::OverBlown }),
        (purity_health, if purity < 0.4 { Hint::RaspyFry } else { Hint::PinchedThroat }),
        (grace_health, Hint::DrunkenWobble),
    ];
    worst.sort_by(|a, b| a.0.partial_cmp(&b.0).unwrap_or(core::cmp::Ordering::Equal));
    let hint = if worst[0].0 < 0.65 {
        worst[0].1
    } else if vocal_health > 0.88 {
        Hint::Heavenly
    } else {
        Hint::AlmostPure
    };

    TuneOut {
        artic,
        pressure,
        breathiness,
        tension,
        fry,
        roughness,
        brightness,
        vibrato_depth,
        vibrato_rate,
        drift,
        breath_trouble,
        vowel_health,
        breath_health,
        purity_health,
        grace_health,
        vocal_health,
        vowel_label: label,
        hint,
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn golden_defaults_are_healthy() {
        let o = compute(BodyMix::MALE, TuneIn { vowel: 0.4, breath: 0.65, purity: 0.65, grace: 0.65 });
        assert!(o.vocal_health > 0.95, "{}", o.vocal_health);
        assert_eq!(o.hint, Hint::Heavenly);
        assert_eq!(o.breath_trouble, 0.0);
    }

    #[test]
    fn broken_preset_reports_problems() {
        let o = compute(BodyMix::MALE, TuneIn { vowel: 0.07, breath: 0.14, purity: 0.16, grace: 0.14 });
        assert!(o.vocal_health < 0.3);
        assert!(o.breath_trouble > 0.5);
        assert_eq!(o.vowel_label, VowelLabel::PinchedNasal);
    }
}
