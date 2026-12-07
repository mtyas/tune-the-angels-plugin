//! Text → what the angels sing or say. Runs on the message thread (it allocates).
//!
//! Lyrics: one syllable per note. Words split on whitespace; a hyphen splits a word into the
//! syllables the user chose ("Glo-ri-a"); a lone "-", "_" or "~" holds the previous vowel onto
//! the next note (melisma); `/ipa/` gives a syllable in IPA. English goes through CHIMERA's
//! CMUdict G2P (with the web app's carol-Latin syllable table first), French through the web
//! app's French rules, and CHIMERA's other front ends (Turkish, Finnish, and by script: Japanese
//! kana, Korean, Russian, pinyin) are reached through `lyrics_in`.
//!
//! Speech: each non-empty line becomes a planned spoken utterance (CHIMERA's phrase planner).

use std::sync::Mutex;
use std::sync::OnceLock;

use chimera::anatomy::human::BodyMix;
use chimera::control::score::Gesture;
use chimera::engine::default_f0;
use chimera::phonetics::english::EnglishG2P;
use chimera::phonetics::ipa::tokenize_ipa;
use chimera::phonetics::mandarin::MandarinLexicon;
use chimera::phonetics::planner::{PhraseInput, PlanOptions, plan_phrases};
use chimera::phonetics::sing::LiveSyllable;
use chimera::phonetics::syllables::{Lang as ChLang, lyrics_in};
use chimera::phonetics::{Intonation, Syllable};
use serde_json::json;

/// Lyric language. Auto reads French when the text has French accents, English otherwise.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Lang {
    Auto = 0,
    English = 1,
    French = 2,
    Turkish = 3,
    Finnish = 4,
}

impl Lang {
    pub fn from_i32(x: i32) -> Lang {
        match x {
            1 => Lang::English,
            2 => Lang::French,
            3 => Lang::Turkish,
            4 => Lang::Finnish,
            _ => Lang::Auto,
        }
    }
}

struct Front {
    g2p: EnglishG2P,
    zh: MandarinLexicon,
}

fn front() -> &'static Mutex<Front> {
    static F: OnceLock<Mutex<Front>> = OnceLock::new();
    F.get_or_init(|| Mutex::new(Front { g2p: EnglishG2P::new(), zh: MandarinLexicon::new() }))
}

/// Load the CMU Pronouncing Dictionary (plain text) into the English G2P.
pub fn load_cmudict(text: &str) {
    let mut f = front().lock().unwrap_or_else(|e| e.into_inner());
    f.g2p.load_dict(text);
}

pub fn cmudict_loaded() -> bool {
    front().lock().map(|f| f.g2p.is_loaded()).unwrap_or(false)
}

/// A syllable before it becomes CHIMERA's.
#[derive(Clone, Debug, Default, PartialEq)]
pub struct SylSpec {
    pub text: String,
    pub onset: Vec<String>,
    pub nucleus: String,
    pub stress: u8,
    pub coda: Vec<String>,
    pub word_end: bool,
    pub melisma: bool,
}

pub fn syl(text: &str, onset: &[&str], nucleus: &str, stress: u8, coda: &[&str]) -> SylSpec {
    SylSpec {
        text: text.to_string(),
        onset: onset.iter().map(|s| s.to_string()).collect(),
        nucleus: nucleus.to_string(),
        stress,
        coda: coda.iter().map(|s| s.to_string()).collect(),
        word_end: true,
        melisma: false,
    }
}

impl SylSpec {
    fn to_chimera(&self) -> Option<Syllable> {
        let seg = |ipa: &String, stress: u8| json!({ "ipa": ipa, "stress": stress });
        let v = json!({
            "text": self.text,
            "onset": self.onset.iter().map(|o| seg(o, 0)).collect::<Vec<_>>(),
            "nucleus": seg(&self.nucleus, self.stress),
            "coda": self.coda.iter().map(|o| seg(o, 0)).collect::<Vec<_>>(),
            "melisma": if self.melisma { Some(true) } else { None },
            "wordEnd": self.word_end,
            "phraseEnd": false,
        });
        serde_json::from_value(v).ok()
    }
}

/// The web app's English syllable table: carol and Latin syllables CMUdict reads badly alone.
fn english_override(w: &str) -> Option<SylSpec> {
    let (o, n, c, st): (&[&str], &str, &[&str], u8) = match w {
        "he" => (&["h"], "ɛ", &[], 1),
        "her" => (&["h"], "ɛ", &[], 1),
        "rald" => (&["ɹ"], "ə", &["l", "d"], 0),
        "ald" => (&[], "ə", &["l", "d"], 0),
        "an" => (&[], "eɪ", &["n"], 1),
        "gels" => (&["dʒ"], "ə", &["l", "z"], 0),
        "glo" => (&["g", "l"], "ɔ", &[], 1),
        "ry" => (&["ɹ"], "i", &[], 0),
        "ri" => (&["ɹ"], "i", &[], 0),
        "new" => (&["n"], "u", &[], 1),
        "born" => (&["b"], "ɔ", &["ɹ", "n"], 0),
        "mer" => (&["m"], "ɝ", &[], 1),
        "cy" => (&["s"], "i", &[], 0),
        "sin" => (&["s"], "ɪ", &["n"], 1),
        "ners" => (&["n"], "ɝ", &["z"], 0),
        "re" => (&["ɹ"], "ɛ", &[], 1),
        "con" => (&["k"], "ə", &["n"], 0),
        "ciled" => (&["s"], "aɪ", &["l", "d"], 1),
        "si" => (&["s"], "aɪ", &[], 1),
        "lent" => (&["l"], "ə", &["n", "t"], 0),
        "ho" => (&["h"], "oʊ", &[], 1),
        "ly" => (&["l"], "i", &[], 0),
        "hea" => (&["h"], "ɛ", &[], 1),
        "ven" => (&["v"], "ə", &["n"], 0),
        "lul" => (&["l"], "ʌ", &["l"], 1),
        "lay" => (&["l"], "eɪ", &[], 0),
        "sil" => (&["s"], "ɪ", &["l"], 1),
        "ver" => (&["v"], "ɝ", &[], 0),
        "a" => (&[], "ə", &[], 0),
        "way" => (&["w"], "eɪ", &[], 1),
        "christ" => (&["k", "ɹ"], "aɪ", &["s", "t"], 1),
        "mas" => (&["m"], "ə", &["s"], 0),
        "faith" => (&["f"], "eɪ", &["θ"], 1),
        "ful" => (&["f"], "ə", &["l"], 0),
        "joy" => (&["dʒ"], "ɔɪ", &[], 1),
        "tri" => (&["t", "ɹ"], "aɪ", &[], 0),
        "um" => (&[], "ʌ", &["m"], 1),
        "phant" => (&["f"], "ə", &["n", "t"], 0),
        "dore" => (&["d"], "ɔ", &["ɹ"], 1),
        "na" => (&["n"], "eɪ", &[], 1),
        "ture" => (&["tʃ"], "ɚ", &[], 0),
        "ex" => (&[], "ɛ", &["k", "s"], 1),
        "cel" => (&["s"], "ɛ", &["l"], 0),
        "sis" => (&["s"], "ɪ", &["s"], 0),
        "de" => (&["d"], "eɪ", &[], 1),
        "o" => (&[], "oʊ", &[], 1),
        "dul" => (&["d"], "ʌ", &["l"], 1),
        "ci" => (&["s"], "i", &[], 0),
        "ju" => (&["dʒ"], "u", &[], 1),
        "bi" => (&["b"], "i", &[], 0),
        "lo" => (&["l"], "oʊ", &[], 0),
        "al" => (&[], "æ", &["l"], 1),
        "le" => (&["l"], "eɪ", &[], 0),
        "lu" => (&["l"], "u", &[], 1),
        "ia" => (&["j"], "ɑ", &[], 0),
        "pha" => (&["f"], "ə", &[], 0),
        "lit" => (&["l"], "ɪ", &["t"], 1),
        "tle" => (&["t"], "ə", &["l"], 0),
        "ti" => (&["t"], "aɪ", &[], 1),
        "ny" => (&["n"], "i", &[], 0),
        "ah" => (&[], "ɑ", &[], 1),
        "aah" => (&[], "ɑ", &[], 1),
        "oh" => (&[], "o", &[], 1),
        "ooh" | "oo" => (&[], "u", &[], 1),
        "ee" => (&[], "i", &[], 1),
        "eh" => (&[], "ɛ", &[], 1),
        "mm" | "mmm" | "hm" | "hmm" => (&[], "ə", &["m"], 1),
        "la" => (&["l"], "ɑ", &[], 1),
        "lo-" => (&["l"], "o", &[], 1),
        "da" => (&["d"], "ɑ", &[], 1),
        "doo" => (&["d"], "u", &[], 1),
        "ky" => (&["k"], "i", &[], 1),
        "e" => (&[], "eɪ", &[], 0),
        "san" => (&["s"], "ɑ", &["n"], 1),
        "ctus" => (&["k", "t"], "u", &["s"], 0),
        "men" => (&["m"], "ɛ", &["n"], 0),
        "no" => (&["n"], "oʊ", &[], 1),
        "el" => (&[], "ɛ", &["l"], 0),
        "lux" => (&["l"], "u", &["k", "s"], 1),
        "ve" => (&["v"], "eɪ", &[], 1),
        _ => return None,
    };
    Some(syl(w, o, n, st, c))
}

/// Sung vocalises: always read from the table, never through the dictionary.
const VOCALISE: [&str; 16] = ["ah", "aah", "oh", "ooh", "oo", "ee", "eh", "mm", "mmm", "hm", "hmm", "la", "da", "doo", "lux", "o"];

fn clean_word(w: &str) -> String {
    w.to_lowercase().chars().filter(|c| c.is_alphabetic() || *c == '\'').collect()
}

fn melisma() -> SylSpec {
    SylSpec { text: "~".into(), nucleus: "ə".into(), stress: 1, melisma: true, word_end: false, ..Default::default() }
}

fn from_chimera(s: &Syllable) -> SylSpec {
    SylSpec {
        text: s.text.clone(),
        onset: s.onset.iter().map(|x| x.ipa.clone()).collect(),
        nucleus: s.nucleus.ipa.clone(),
        stress: s.nucleus.stress.unwrap_or(1),
        coda: s.coda.iter().map(|x| x.ipa.clone()).collect(),
        word_end: s.word_end,
        melisma: s.melisma.unwrap_or(false),
    }
}

const IPA_VOWELS: &str = "aeiouyæøœɐɑɒɔəɛɝɚɤɨɪɯɿʅʊʌ";

/// `/ipa/`: consonants before the first vowel are the onset, the rest after it the coda.
fn ipa_syllable(display: &str, ipa: &str) -> Option<SylSpec> {
    let segs = tokenize_ipa(ipa);
    let first_v = segs.iter().position(|s| s.ipa.chars().next().is_some_and(|c| IPA_VOWELS.contains(c)))?;
    let onset: Vec<&str> = segs[..first_v].iter().map(|s| s.ipa.as_str()).collect();
    let coda: Vec<&str> = segs[first_v + 1..].iter().map(|s| s.ipa.as_str()).collect();
    Some(syl(display, &onset, &segs[first_v].ipa, 1, &coda))
}

fn chimera_lang(lang: Lang) -> ChLang {
    match lang {
        Lang::Turkish => ChLang::Tr,
        Lang::Finnish => ChLang::Fi,
        _ => ChLang::En,
    }
}

fn has_french_accents(t: &str) -> bool {
    t.chars().any(|c| "éèêëàâäôöùûüîïÿçœÉÈÊËÀÂÔÙÛÎÏÇŒ".contains(c))
}

/// One lyric syllable with where it is in the text, for the editor to highlight.
#[derive(Clone, Debug)]
pub struct LyricSyl {
    pub spec: SylSpec,
    pub line: u32,
    /// byte range in the source text
    pub start: u32,
    pub end: u32,
}

/// Parse lyrics. Lines are kept so key switches can jump between them.
pub fn parse_lyrics(text: &str, lang: Lang) -> Vec<LyricSyl> {
    let f = front().lock().unwrap_or_else(|e| e.into_inner());
    let mut out = Vec::new();
    let mut line_no = 0u32;
    let mut offset = 0usize;
    for line in text.split_inclusive('\n') {
        let line_lang = if lang == Lang::Auto { if has_french_accents(line) { Lang::French } else { Lang::English } } else { lang };
        let mut any = false;
        // words with their byte positions
        let mut pos = 0usize;
        for word in line.split_whitespace() {
            let rel = line[pos..].find(word).map(|p| p + pos).unwrap_or(pos);
            pos = rel + word.len();
            let w_start = offset + rel;
            if matches!(word, "-" | "_" | "~" | "--" | "__") {
                out.push(LyricSyl { spec: melisma(), line: line_no, start: w_start as u32, end: (w_start + word.len()) as u32 });
                any = true;
                continue;
            }
            if word.len() > 2 && word.starts_with('/') && word.ends_with('/') {
                if let Some(s) = ipa_syllable(word, &word[1..word.len() - 1]) {
                    out.push(LyricSyl { spec: s, line: line_no, start: w_start as u32, end: (w_start + word.len()) as u32 });
                    any = true;
                }
                continue;
            }
            // hyphenated syllables (the user's own split), else the whole word
            let frags: Vec<(usize, &str)> = {
                let mut v = Vec::new();
                let mut p = 0;
                for frag in word.split('-') {
                    if !frag.is_empty() {
                        v.push((p, frag));
                    }
                    p += frag.len() + 1;
                }
                v
            };
            let hyphenated = frags.len() > 1;
            let n = frags.len();
            for (fi, (fp, frag)) in frags.into_iter().enumerate() {
                let start = (w_start + fp) as u32;
                let end = start + frag.len() as u32;
                let key = clean_word(frag);
                if key.is_empty() {
                    continue;
                }
                let mut specs: Vec<SylSpec> = Vec::new();
                match line_lang {
                    Lang::French => specs.push(crate::french::word_to_syllable(frag)),
                    Lang::English | Lang::Auto => {
                        if let Some(mut o) = english_override(&key).filter(|_| hyphenated || VOCALISE.contains(&key.as_str())) {
                            o.text = frag.to_string();
                            specs.push(o);
                        } else {
                            let syls = lyrics_in(frag, &f.g2p, &f.zh, ChLang::En);
                            if hyphenated && !syls.is_empty() {
                                // the user said this is one syllable: keep the first nucleus,
                                // gather the remaining consonants into the coda
                                let mut s = from_chimera(&syls[0]);
                                s.text = frag.to_string();
                                specs.push(s);
                            } else {
                                specs.extend(syls.iter().map(from_chimera));
                            }
                        }
                    }
                    _ => {
                        let syls = lyrics_in(frag, &f.g2p, &f.zh, chimera_lang(line_lang));
                        specs.extend(syls.iter().map(from_chimera));
                    }
                }
                let last = specs.len().saturating_sub(1);
                for (si, mut s) in specs.into_iter().enumerate() {
                    if s.text.is_empty() || s.text == "~" && !s.melisma {
                        s.text = frag.to_string();
                    }
                    s.word_end = fi == n - 1 && si == last;
                    out.push(LyricSyl { spec: s, line: line_no, start, end });
                    any = true;
                }
            }
        }
        offset += line.len();
        if any || !line.trim().is_empty() {
            line_no += 1;
        }
    }
    out
}

/// Lyrics ready for the audio thread.
pub struct Lyrics {
    pub syls: Vec<LiveSyllable>,
    pub info: Vec<LyricSyl>,
    /// first syllable of each line
    pub line_starts: Vec<u32>,
}

pub fn make_lyrics(text: &str, lang: Lang) -> Lyrics {
    let info = parse_lyrics(text, lang);
    let mut syls = Vec::with_capacity(info.len());
    let mut kept = Vec::with_capacity(info.len());
    for s in info {
        if let Some(c) = s.spec.to_chimera() {
            syls.push(LiveSyllable::from(&c));
            kept.push(s);
        }
    }
    let mut line_starts: Vec<u32> = Vec::new();
    let mut last_line = u32::MAX;
    for (i, s) in kept.iter().enumerate() {
        if s.line != last_line {
            line_starts.push(i as u32);
            last_line = s.line;
        }
    }
    if syls.is_empty() {
        syls.push(LiveSyllable::ah());
        kept.push(LyricSyl { spec: syl("ah", &[], "ɑ", 1, &[]), line: 0, start: 0, end: 0 });
        line_starts.push(0);
    }
    Lyrics { syls, info: kept, line_starts }
}

/// Spoken lines, planned for one body. `gestures[i]` is line i's plan (time 0 = its start).
pub struct Speech {
    pub lines: Vec<Vec<Gesture>>,
    pub texts: Vec<String>,
    pub durations: Vec<f64>,
}

pub fn make_speech(text: &str, lang: Lang, female: f64, child: f64, rate: f64) -> Speech {
    let body = BodyMix::new(female, child);
    let mut lines = Vec::new();
    let mut texts = Vec::new();
    let mut durations = Vec::new();
    for line in text.lines().map(str::trim).filter(|l| !l.is_empty()) {
        // French has no phrase front end in CHIMERA: speak its syllables as a flat phrase
        let french = lang == Lang::French || (lang == Lang::Auto && has_french_accents(line));
        let phrases: Vec<PhraseInput> = if french {
            let syls = parse_lyrics(line, Lang::French);
            let mut segments = Vec::new();
            for s in syls {
                let mut sy = s.spec.to_chimera();
                if let Some(c) = sy.take() {
                    segments.extend(c.onset.into_iter());
                    let mut n = c.nucleus;
                    n.stress = Some(if s.spec.word_end { 1 } else { 0 });
                    segments.push(n);
                    segments.extend(c.coda.into_iter());
                }
            }
            if segments.is_empty() {
                Vec::new()
            } else {
                vec![PhraseInput { segments, intonation: Some(Intonation::Statement), pause: Some(0.3) }]
            }
        } else {
            // lock only here: `parse_lyrics` (French) takes the same, non re-entrant, lock
            let f = front().lock().unwrap_or_else(|e| e.into_inner());
            f.g2p.to_phrases(line).into_iter().map(|p| PhraseInput { segments: p.segments, intonation: Some(p.intonation), pause: Some(p.pause) }).collect()
        };
        if phrases.is_empty() {
            continue;
        }
        let plan = plan_phrases(&phrases, &PlanOptions { body, t0: 0.0, rate: Some(rate.clamp(0.4, 2.5)), f0: Some(default_f0(body)), english_speech: !french, ..Default::default() });
        durations.push(plan.end);
        lines.push(plan.gestures);
        texts.push(line.to_string());
    }
    Speech { lines, texts, durations }
}

#[cfg(test)]
mod tests {
    use super::*;

    /// French speech once re-locked the front end it already held: the plugin froze.
    #[test]
    fn french_speech_does_not_deadlock() {
        let (tx, rx) = std::sync::mpsc::channel();
        std::thread::spawn(move || {
            for lang in [Lang::French, Lang::Auto, Lang::Turkish, Lang::Finnish, Lang::English] {
                let s = make_speech("Il est né le divin enfant
Glory to God", lang, 0.0, 0.0, 1.0);
                assert!(!s.lines.is_empty());
                let l = make_lyrics("Glo - - - ri-a in ex-cel-sis De-o
Çà l'été - - œuvre", lang);
                assert!(!l.syls.is_empty());
            }
            let _ = tx.send(());
        });
        assert!(rx.recv_timeout(std::time::Duration::from_secs(20)).is_ok(), "text front end hung or panicked");
    }

    #[test]
    fn hyphens_overrides_and_melisma() {
        let l = make_lyrics("Glo-ri-a - in ex-cel-sis\nDe-o", Lang::English);
        let t: Vec<_> = l.info.iter().map(|s| s.spec.text.clone()).collect();
        assert_eq!(t[0], "Glo");
        assert_eq!(l.info[0].spec.nucleus, "ɔ");
        assert!(l.syls[3].melisma);
        assert_eq!(l.line_starts.len(), 2);
    }

    #[test]
    fn french_auto() {
        let l = make_lyrics("Il est né le di-vin en-fant", Lang::Auto);
        assert!(l.info.len() >= 6, "{:?}", l.info.len());
        let l = make_lyrics("Les anges dans nos cam-pa-gnes", Lang::French);
        assert!(l.info.iter().any(|s| s.spec.nucleus == "ɑ"));
    }

    #[test]
    fn ipa_word() {
        let l = make_lyrics("/lɑ/ /mu/", Lang::English);
        assert_eq!(l.info[0].spec.onset, vec!["l".to_string()]);
        assert_eq!(l.info[1].spec.nucleus, "u");
    }

    #[test]
    fn speech_plans() {
        let s = make_speech("Hello there.\nPeace on earth.", Lang::English, 0.0, 0.0, 1.0);
        assert_eq!(s.lines.len(), 2);
        assert!(!s.lines[0].is_empty());
    }
}
