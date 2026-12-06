//! The C ABI the JUCE plugin calls (see include/tta_core.h). Handles are boxed Rust objects.
//! Functions marked "message thread" allocate; the angel functions are real-time safe.

use core::ffi::c_char;
use core::ptr::NonNull;

use chimera::voice::human_voice::HumanVoice;

use crate::angel::{Angel, Mode, Telemetry};
use crate::text::{Lang, Lyrics, Speech, cmudict_loaded, load_cmudict, make_lyrics, make_speech};
use crate::tuning::{TuneIn, compute};

pub struct TtaVoice(Box<HumanVoice>);

#[repr(C)]
pub struct TtaTune {
    pub vowel: f64,
    pub breath: f64,
    pub purity: f64,
    pub grace: f64,
    pub glide: f64,
    pub sung_vibrato: f64,
}

#[repr(C)]
pub struct TtaTuneInfo {
    pub vowel_health: f64,
    pub breath_health: f64,
    pub purity_health: f64,
    pub grace_health: f64,
    pub vocal_health: f64,
    pub breath_trouble: f64,
    pub vowel_label: i32,
    pub hint: i32,
    pub artic: [f32; 17],
}

#[repr(C)]
pub struct TtaSyllableInfo {
    pub line: u32,
    pub start: u32,
    pub end: u32,
    pub melisma: i32,
    pub word_end: i32,
    /// display text and IPA ("onset.nucleus.coda"), NUL-terminated UTF-8
    pub text: [u8; 64],
    pub ipa: [u8; 64],
}

fn copy_str(dst: &mut [u8; 64], s: &str) {
    let mut n = s.len().min(63);
    while n > 0 && !s.is_char_boundary(n) {
        n -= 1;
    }
    dst[..n].copy_from_slice(&s.as_bytes()[..n]);
    dst[n] = 0;
}

unsafe fn str_arg<'a>(p: *const c_char, len: usize) -> &'a str {
    if p.is_null() || len == 0 {
        return "";
    }
    let b = unsafe { core::slice::from_raw_parts(p as *const u8, len) };
    core::str::from_utf8(b).unwrap_or("")
}

macro_rules! r {
    ($p:expr) => {
        unsafe { &*$p }
    };
}
macro_rules! m {
    ($p:expr) => {
        unsafe { &mut *$p }
    };
}

#[unsafe(no_mangle)]
pub extern "C" fn tta_init() {
    chimera::init();
    let _ = chimera::phonetics::planner::vowel_table();
}

#[unsafe(no_mangle)]
pub extern "C" fn tta_version() -> *const c_char {
    concat!(env!("CARGO_PKG_VERSION"), "\0").as_ptr() as *const c_char
}

// ------------------------------------------------------------------ text (message thread)

/// # Safety
/// `text..text+len` must be readable UTF-8.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tta_load_cmudict(text: *const c_char, len: usize) {
    load_cmudict(unsafe { str_arg(text, len) });
}

#[unsafe(no_mangle)]
pub extern "C" fn tta_cmudict_loaded() -> i32 {
    cmudict_loaded() as i32
}

/// # Safety
/// `text..text+len` must be readable UTF-8.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tta_lyrics_new(text: *const c_char, len: usize, lang: i32) -> *mut Lyrics {
    Box::into_raw(Box::new(make_lyrics(unsafe { str_arg(text, len) }, Lang::from_i32(lang))))
}

/// # Safety
/// `l` from `tta_lyrics_new`.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tta_lyrics_free(l: *mut Lyrics) {
    if !l.is_null() {
        drop(unsafe { Box::from_raw(l) });
    }
}

/// # Safety
/// `l` live.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tta_lyrics_count(l: *const Lyrics) -> u32 {
    r!(l).syls.len() as u32
}

/// # Safety
/// `l` live.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tta_lyrics_line_count(l: *const Lyrics) -> u32 {
    r!(l).line_starts.len() as u32
}

/// # Safety
/// `l` live.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tta_lyrics_line_start(l: *const Lyrics, line: u32) -> u32 {
    r!(l).line_starts.get(line as usize).copied().unwrap_or(0)
}

/// # Safety
/// `l` live, `out` writable.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tta_lyrics_syllable(l: *const Lyrics, i: u32, out: *mut TtaSyllableInfo) -> i32 {
    let l = r!(l);
    let Some(s) = l.info.get(i as usize) else { return 0 };
    let o = m!(out);
    o.line = s.line;
    o.start = s.start;
    o.end = s.end;
    o.melisma = s.spec.melisma as i32;
    o.word_end = s.spec.word_end as i32;
    copy_str(&mut o.text, &s.spec.text);
    let ipa = format!("{}{}{}", s.spec.onset.concat(), s.spec.nucleus, s.spec.coda.concat());
    copy_str(&mut o.ipa, &ipa);
    1
}

/// # Safety
/// `text..text+len` must be readable UTF-8.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tta_speech_new(text: *const c_char, len: usize, lang: i32, female: f64, child: f64, rate: f64) -> *mut Speech {
    Box::into_raw(Box::new(make_speech(unsafe { str_arg(text, len) }, Lang::from_i32(lang), female, child, rate)))
}

/// # Safety
/// `s` from `tta_speech_new`, no longer set on any angel.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tta_speech_free(s: *mut Speech) {
    if !s.is_null() {
        drop(unsafe { Box::from_raw(s) });
    }
}

/// # Safety
/// `s` live.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tta_speech_count(s: *const Speech) -> u32 {
    r!(s).lines.len() as u32
}

/// # Safety
/// `s` live.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tta_speech_duration(s: *const Speech, i: u32) -> f64 {
    r!(s).durations.get(i as usize).copied().unwrap_or(0.0)
}

// ------------------------------------------------------------------ tuning (pure)

/// # Safety
/// `t` readable, `out` writable.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tta_compute_tune(female: f64, child: f64, t: *const TtaTune, out: *mut TtaTuneInfo) {
    let t = r!(t);
    let o = compute(chimera::anatomy::human::BodyMix::new(female, child), TuneIn { vowel: t.vowel, breath: t.breath, purity: t.purity, grace: t.grace });
    let out = m!(out);
    out.vowel_health = o.vowel_health;
    out.breath_health = o.breath_health;
    out.purity_health = o.purity_health;
    out.grace_health = o.grace_health;
    out.vocal_health = o.vocal_health;
    out.breath_trouble = o.breath_trouble;
    out.vowel_label = o.vowel_label as i32;
    out.hint = o.hint as i32;
    for k in 0..17 {
        out.artic[k] = o.artic[k] as f32;
    }
}

// ------------------------------------------------------------------ voices (message thread)

#[unsafe(no_mangle)]
pub extern "C" fn tta_voice_prepare(internal_rate: f64, female: f64, child: f64) -> *mut TtaVoice {
    Box::into_raw(Box::new(TtaVoice(Angel::prepare_voice(internal_rate, female, child))))
}

/// # Safety
/// `v` from `tta_voice_prepare` (or returned by an install).
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tta_voice_free(v: *mut TtaVoice) {
    if !v.is_null() {
        drop(unsafe { Box::from_raw(v) });
    }
}

// ------------------------------------------------------------------ angels

#[unsafe(no_mangle)]
pub extern "C" fn tta_angel_new(index: i32, host_rate: f64, internal_rate: f64, female: f64, child: f64) -> *mut Angel {
    Box::into_raw(Box::new(Angel::new(index.max(0) as usize, host_rate, internal_rate, female, child)))
}

/// # Safety
/// `a` from `tta_angel_new`.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tta_angel_free(a: *mut Angel) {
    if !a.is_null() {
        drop(unsafe { Box::from_raw(a) });
    }
}

/// Real time. `v` receives the old voice: free it with `tta_voice_free` on the message thread.
///
/// # Safety
/// `a`, `v` live; `v` prepared at this angel's internal rate.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tta_angel_install_voice(a: *mut Angel, v: *mut TtaVoice, female: f64, child: f64) {
    let v = m!(v);
    m!(a).install_voice(&mut v.0, female, child);
}

/// # Safety
/// `a` live.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tta_angel_internal_rate(a: *const Angel) -> f64 {
    r!(a).internal_rate()
}

/// # Safety
/// `a` live.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tta_angel_set_mode(a: *mut Angel, mode: i32) {
    m!(a).set_mode(Mode::from_i32(mode));
}

/// # Safety
/// `a` live, `t` readable.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tta_angel_set_tune(a: *mut Angel, t: *const TtaTune) {
    let t = r!(t);
    m!(a).set_tune(TuneIn { vowel: t.vowel, breath: t.breath, purity: t.purity, grace: t.grace }, t.glide, t.sung_vibrato);
}

/// Copies the syllables (no allocation).
///
/// # Safety
/// `a`, `l` live.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tta_angel_set_lyrics(a: *mut Angel, l: *const Lyrics) {
    if !l.is_null() {
        m!(a).set_lyrics(r!(l));
    }
}

/// Keeps a pointer: `s` must outlive its use (until replaced).
///
/// # Safety
/// `a` live, `s` live or null.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tta_angel_set_speech(a: *mut Angel, s: *const Speech) {
    let a = m!(a);
    unsafe { a.set_speech(NonNull::new(s as *mut Speech)) };
}

/// # Safety
/// `a` live.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tta_angel_set_bend(a: *mut Angel, ratio: f64) {
    m!(a).set_bend(ratio);
}

/// # Safety
/// `a` live.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tta_angel_set_expression(a: *mut Angel, pressure_mul: f64, bright_add: f64, vib_add: f64) {
    m!(a).set_expression(pressure_mul, bright_add, vib_add);
}

/// # Safety
/// `a` live.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tta_angel_set_post(a: *mut Angel, lp_hz: f64, drive: f64) {
    m!(a).set_post(lp_hz, drive);
}

/// # Safety
/// `a` live.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tta_angel_note_on(a: *mut Angel, midi: f64, velocity: f64, gate: f64, syllable: i32, legato: i32) -> i32 {
    m!(a).note_on(midi, velocity, gate, syllable, legato != 0)
}

/// # Safety
/// `a` live.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tta_angel_retarget(a: *mut Angel, from: f64, to: f64) {
    m!(a).retarget(from, to);
}

/// # Safety
/// `a` live.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tta_angel_note_off(a: *mut Angel, midi: f64, next_is_melisma: i32) {
    m!(a).note_off(midi, next_is_melisma != 0);
}

/// # Safety
/// `a` live.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tta_angel_is_melisma(a: *const Angel, syllable: i32) -> i32 {
    r!(a).is_melisma(syllable) as i32
}

/// # Safety
/// `a` live.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tta_angel_all_off(a: *mut Angel, hard: i32) {
    m!(a).all_off(hard != 0);
}

/// # Safety
/// `a` live, `out..out+n` writable.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tta_angel_render(a: *mut Angel, out: *mut f32, n: usize) {
    if out.is_null() || n == 0 {
        return;
    }
    let buf = unsafe { core::slice::from_raw_parts_mut(out, n) };
    let a = m!(a);
    for chunk in buf.chunks_mut(2048) {
        a.render(chunk);
    }
}

/// # Safety
/// `a` live.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tta_angel_is_active(a: *const Angel) -> i32 {
    r!(a).is_active() as i32
}

/// # Safety
/// `a` live, `out` writable.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tta_angel_telemetry(a: *mut Angel, out: *mut Telemetry) {
    m!(a).telemetry(m!(out));
}
