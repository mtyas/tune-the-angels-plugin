//! Live singing for one angel. Adapted from CHIMERA's `control::singer::Singer` (MIT, © Jameson
//! Hodge) for a choir: the plugin, not the singer, decides which syllable each note sings (so a
//! chord's notes share one syllable across four angels), and a held note can be moved to a new
//! pitch on the same vowel ([`ChoirSinger::retarget`]) when the voice allocator re-sorts the choir.
//!
//! Real time: nothing here allocates once built.

use chimera::anatomy::human::BodyMix;
use chimera::control::score::{ControlKey, Gesture};
use chimera::engine::Engine;
use chimera::phonetics::planner::{EXHALE_LABEL, held_vowel, vowel_artic};
use chimera::phonetics::sing::{LiveNoteOn, LiveSyllable, MelismaOptions, plan_melisma_into, plan_note_off_into, plan_note_on_into};

const LEAD: f64 = 0.006;
const MAX_TAILS: usize = 8;
const SCRATCH: usize = 256;
pub const MAX_SYLLABLES: usize = 4096;

#[derive(Clone, Copy)]
struct Sounding {
    midi: f64,
    syl: LiveSyllable,
    tag: f64,
}

/// Breath level for a MIDI velocity (1 at 96), as CHIMERA's singer.
fn breath_for(velocity: f64) -> f64 {
    0.62 + 0.4 * (velocity / 96.0).clamp(0.0, 1.0) + 0.12 * ((velocity - 96.0) / 31.0).max(0.0)
}

pub struct ChoirSinger {
    syllables: Vec<LiveSyllable>,
    sounding: Option<Sounding>,
    next_tag: f64,
    tails: Vec<f64>,
    exhales_live: bool,
    scratch: Vec<Gesture>,
    pub body: BodyMix,
    /// vibrato depth on held vowels (cents)
    pub vibrato: f64,
    /// breath scale on top of velocity (expression)
    pub breath_scale: f64,
}

impl ChoirSinger {
    pub fn new() -> ChoirSinger {
        let mut syllables = Vec::with_capacity(MAX_SYLLABLES);
        syllables.push(LiveSyllable::ah());
        ChoirSinger {
            syllables,
            sounding: None,
            next_tag: 2.0,
            tails: Vec::with_capacity(MAX_TAILS + 1),
            exhales_live: false,
            scratch: Vec::with_capacity(SCRATCH),
            body: BodyMix::MALE,
            vibrato: 35.0,
            breath_scale: 1.0,
        }
    }

    pub fn len(&self) -> usize {
        self.syllables.len()
    }

    /// Replace the lyrics by copying (no allocation: capacity is reserved).
    pub fn set_syllables(&mut self, syls: &[LiveSyllable]) {
        self.syllables.clear();
        let n = syls.len().min(MAX_SYLLABLES);
        self.syllables.extend_from_slice(&syls[..n]);
        if self.syllables.is_empty() {
            self.syllables.push(LiveSyllable::ah());
        }
    }

    pub fn is_sounding(&self) -> bool {
        self.sounding.is_some()
    }

    pub fn sounding_midi(&self) -> Option<f64> {
        self.sounding.map(|s| s.midi)
    }

    fn take_tag(&mut self) -> f64 {
        let t = self.next_tag;
        self.next_tag += 2.0;
        t
    }

    fn parent_of(&self, i: usize) -> LiveSyllable {
        self.syllables[..=i].iter().rev().find(|s| !s.melisma).copied().unwrap_or_else(LiveSyllable::ah)
    }

    fn start_note(&mut self, e: &mut Engine, syl: LiveSyllable, midi: f64, velocity: f64, legato: bool) {
        let tag = self.take_tag();
        if self.exhales_live {
            for t in &self.tails {
                e.release(t + 1.0);
            }
        }
        self.exhales_live = false;
        let from = self.sounding.take();
        if let Some(f) = &from {
            e.release(f.tag);
            e.release(f.tag + 1.0);
        }
        self.scratch.clear();
        let legato_from = if legato { from.map(|f| (f.syl, f.midi)) } else { None };
        let o = LiveNoteOn { body: self.body, vibrato: self.vibrato, tag, legato_from };
        plan_note_on_into(&syl, midi, &o, &mut self.scratch);
        let breath = breath_for(velocity) * self.breath_scale;
        for g in self.scratch.iter_mut() {
            if let Some(b) = g.targets.get(ControlKey::BREATH) {
                g.targets.set(ControlKey::BREATH, b * breath);
            }
        }
        e.schedule(&self.scratch, LEAD, false);
        self.sounding = Some(Sounding { midi, syl, tag });
    }

    /// Move the held vowel to a new pitch (melisma, re-voicing).
    pub fn retarget(&mut self, e: &mut Engine, midi: f64) {
        let vibrato = self.vibrato;
        let Some(s) = self.sounding.as_mut() else { return };
        e.release(s.tag + 1.0);
        s.midi = midi;
        let tag = s.tag;
        self.scratch.clear();
        plan_melisma_into(midi, &MelismaOptions { vibrato, tag }, &mut self.scratch);
        e.schedule(&self.scratch, LEAD, false);
    }

    /// The vowel syllable `index` will hold (a melisma holds its parent's).
    fn vowel_of(&self, index: usize) -> LiveSyllable {
        if self.syllables.is_empty() {
            return LiveSyllable::ah();
        }
        let i = index % self.syllables.len();
        if self.syllables[i].melisma { self.parent_of(i) } else { self.syllables[i] }
    }

    /// Point the performer's resting posture at the vowel syllable `index` holds. A singer sets the
    /// vowel's shape before the voice starts and keeps it while the voice dies away; without this
    /// the tract relaxed to a neutral, wide-open rest whenever a note's gestures were released (an
    /// audible "mouth opening" during every release) and came back from it at the next attack.
    /// The base posture joins the gesture blend with a tiny weight, so it does not colour notes.
    pub fn set_posture(&self, e: &mut Engine, index: usize) {
        let syl = self.vowel_of(index);
        if let Some(p) = vowel_artic(held_vowel(syl.nucleus.as_str()), self.body) {
            e.set_artic(&p, None);
        }
    }

    /// Sing syllable `index` at `midi`. `legato`: slur from the note still sounding (if any).
    pub fn note_on(&mut self, e: &mut Engine, index: usize, midi: f64, velocity: f64, legato: bool) -> usize {
        if self.syllables.is_empty() {
            // no lyrics: sing on "ah"
            self.start_note(e, LiveSyllable::ah(), midi, velocity, legato);
            return 0;
        }
        let i = index % self.syllables.len();
        let syl = self.syllables[i];
        if syl.melisma && self.sounding.is_some() {
            self.retarget(e, midi);
        } else if syl.melisma {
            let parent = LiveSyllable { onset: Default::default(), ..self.parent_of(i) };
            self.start_note(e, parent, midi, velocity, legato);
        } else {
            self.start_note(e, syl, midi, velocity, legato);
        }
        i
    }

    /// Release the sounding note. `next_is_melisma`: the vowel carries on into the next note.
    pub fn note_off(&mut self, e: &mut Engine, next_is_melisma: bool) {
        let Some(s) = self.sounding else { return };
        self.sounding = None;
        e.release(s.tag);
        e.release(s.tag + 1.0);
        if next_is_melisma {
            return;
        }
        self.scratch.clear();
        plan_note_off_into(&s.syl, s.midi, self.body, &mut self.scratch);
        if self.scratch.is_empty() {
            return;
        }
        let tag = self.take_tag();
        for g in self.scratch.iter_mut() {
            g.tag = Some(if g.label.is_some_and(|l| l.as_str() == EXHALE_LABEL) { tag + 1.0 } else { tag });
        }
        e.schedule(&self.scratch, LEAD, false);
        self.tails.push(tag);
        if self.tails.len() > MAX_TAILS {
            self.tails.remove(0);
        }
        self.exhales_live = true;
    }

    pub fn is_melisma(&self, index: usize) -> bool {
        !self.syllables.is_empty() && self.syllables[index % self.syllables.len()].melisma
    }

    pub fn stop_all(&mut self, e: &mut Engine) {
        if let Some(s) = self.sounding.take() {
            e.release(s.tag);
            e.release(s.tag + 1.0);
        }
        for t in &self.tails {
            e.release(*t);
            e.release(t + 1.0);
        }
        self.tails.clear();
        self.exhales_live = false;
    }
}

impl Default for ChoirSinger {
    fn default() -> Self {
        Self::new()
    }
}
