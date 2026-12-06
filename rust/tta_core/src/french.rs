//! French (and French-Latin carol) syllables: a port of `frenchWordToSyllable` from the Tune the
//! Angels web app (src/audio/chimeraWasm.ts). Each whitespace-separated word or syllable becomes
//! one sung syllable (onset, nucleus, coda) in CHIMERA's IPA.

use crate::text::{SylSpec, syl};

struct Exact {
    onset: &'static [&'static str],
    nucleus: &'static str,
    coda: &'static [&'static str],
    stress: u8,
    word_end: bool,
}

const fn e(onset: &'static [&'static str], nucleus: &'static str, coda: &'static [&'static str], word_end: bool) -> Exact {
    Exact { onset, nucleus, coda, stress: 1, word_end }
}

const fn u(onset: &'static [&'static str], nucleus: &'static str, coda: &'static [&'static str], word_end: bool) -> Exact {
    Exact { onset, nucleus, coda, stress: 0, word_end }
}

fn exact(w: &str) -> Option<Exact> {
    Some(match w {
        "é" => e(&[], "e", &[], false),
        "cou" => e(&["k"], "u", &[], false),
        "tez" => e(&["t"], "e", &[], true),
        "le" => u(&["l"], "ə", &[], true),
        "chant" => e(&["ʃ"], "ɑ", &[], true),
        "des" => e(&["d"], "e", &[], true),
        "anges" => e(&[], "ɑ", &["ʒ"], true),
        "gloi" => e(&["g", "l", "w"], "a", &[], false),
        "re" => u(&["ʁ"], "ə", &[], true),
        "au" => e(&[], "o", &[], true),
        "nou" => e(&["n"], "u", &[], false),
        "veau" => e(&["v"], "o", &[], true),
        "né" => e(&["n"], "e", &[], true),
        "roi" => e(&["ʁ", "w"], "a", &[], true),
        "paix" => e(&["p"], "ɛ", &[], true),
        "sur" => e(&["s"], "y", &["ʁ"], true),
        "ter" => e(&["t"], "ɛ", &["ʁ"], false),
        "doux" => e(&["d"], "u", &[], true),
        "es" => e(&[], "ɛ", &["s"], false),
        "poir" => e(&["p", "w"], "a", &["ʁ"], true),
        "dieu" => e(&["d", "j"], "ø", &[], true),
        "vient" => e(&["v", "j"], "ɛ", &[], true),
        "vers" => e(&["v"], "ɛ", &["ʁ"], true),
        "nous" => e(&["n"], "u", &[], true),
        "ce" => u(&["s"], "ə", &[], true),
        "beau" => e(&["b"], "o", &[], true),
        "soir" => e(&["s", "w"], "a", &["ʁ"], true),
        "dou" => e(&["d"], "u", &[], false),
        "nuit" => e(&["n", "ɥ"], "i", &[], true),
        "sain" => e(&["s"], "ɛ", &[], false),
        "te" => u(&["t"], "ə", &[], true),
        "tout" => e(&["t"], "u", &[], true),
        "s'en" => e(&["s"], "ɑ", &[], false),
        "dort" => e(&["d"], "ɔ", &["ʁ"], true),
        "en" => e(&[], "ɑ", &[], true),
        "cé" => e(&["s"], "e", &[], false),
        "les" => e(&["l"], "e", &[], true),
        "dors" => e(&["d"], "ɔ", &["ʁ"], true),
        "mon" => e(&["m"], "o", &[], true),
        "bel" => e(&["b"], "ɛ", &["l"], true),
        "an" => e(&[], "ɑ", &[], false),
        "ge" => u(&["ʒ"], "ə", &[], true),
        "pur" => e(&["p"], "y", &["ʁ"], true),
        "no" => e(&["n"], "o", &[], false),
        "ël" => e(&[], "ɛ", &["l"], true),
        "noël" => e(&["n"], "ɔ", &["l"], true),
        "son" => e(&["s"], "o", &[], true),
        "nez" => e(&["n"], "e", &[], true),
        "clo" => e(&["k", "l"], "o", &[], false),
        "ches" => u(&["ʃ"], "ə", &[], true),
        "d'ar" => e(&["d"], "a", &["ʁ"], false),
        "gent" => e(&["ʒ"], "ɑ", &[], true),
        "chan" => e(&["ʃ"], "ɑ", &[], false),
        "fir" => e(&["f"], "i", &["ʁ"], false),
        "ma" => e(&["m"], "a", &[], false),
        "ment" => e(&["m"], "ɑ", &[], true),
        "joy" => e(&["ʒ", "w"], "a", &["j"], false),
        "eux" => e(&[], "ø", &[], true),
        "din" => e(&["d"], "ɛ", &["n"], true),
        "don" => e(&["d"], "o", &["n"], true),
        "ô" => e(&[], "o", &[], true),
        "peu" => e(&["p"], "ø", &[], false),
        "ple" => u(&["p", "l"], "ə", &[], true),
        "fi" => e(&["f"], "i", &[], false),
        "dè" => e(&["d"], "ɛ", &[], false),
        "tri" => e(&["t", "ʁ"], "i", &[], false),
        "om" => e(&[], "ɔ", &["m"], false),
        "phant" => e(&["f"], "ɑ", &[], true),
        "viens" => e(&["v", "j"], "ɛ", &[], true),
        "ve" => u(&["v"], "ə", &[], false),
        "a" => e(&[], "a", &[], false),
        "do" => e(&["d"], "o", &[], false),
        "rons" => e(&["ʁ"], "o", &[], true),
        "sei" => e(&["s"], "e", &[], false),
        "gneur" => e(&["ɲ"], "œ", &["ʁ"], true),
        "cam" => e(&["k"], "ɑ", &[], false),
        "pa" => e(&["p"], "a", &[], false),
        "gnes" => u(&["ɲ"], "ə", &[], true),
        "glo" => e(&["g", "l"], "o", &[], false),
        "o" => e(&[], "o", &[], false),
        "ri" => e(&["ʁ"], "i", &[], false),
        "in" => e(&[], "i", &["n"], true),
        "ex" => e(&[], "ɛ", &["k", "s"], false),
        "cel" => e(&["s"], "ɛ", &["l"], false),
        "sis" => e(&["s"], "i", &["s"], true),
        "joie" => e(&["ʒ", "w"], "a", &[], true),
        "monde" => e(&["m"], "o", &["d"], true),
        "est" => e(&[], "ɛ", &[], true),
        "que" => u(&["k"], "ə", &[], true),
        "cieux" => e(&["s", "j"], "ø", &[], true),
        "et" => e(&[], "e", &[], true),
        "tous" => e(&["t"], "u", &["s"], true),
        "mi" => e(&["m"], "i", &[], false),
        "chré" => e(&["k", "ʁ"], "e", &[], false),
        "tiens" => e(&["t", "j"], "ɛ", &[], true),
        "c'est" => e(&["s"], "ɛ", &[], true),
        "l'heure" => e(&["l"], "œ", &["ʁ"], true),
        "à" => e(&[], "a", &[], true),
        "noux" => e(&["n"], "u", &[], true),
        "quel" => e(&["k"], "ɛ", &["l"], true),
        "cet" => e(&["s"], "ɛ", &["t"], true),
        "fant" => e(&["f"], "ɑ", &[], true),
        "qui" => e(&["k"], "i", &[], true),
        "voici" => e(&["v", "w"], "a", &["s", "i"], true),
        "christ" => e(&["k", "ʁ"], "i", &["s", "t"], true),
        "pe" => u(&["p"], "ə", &[], false),
        "tit" => e(&["t"], "i", &[], true),
        "tons" => e(&["t"], "o", &[], true),
        "al" => e(&[], "a", &["l"], false),
        "pha" => e(&["f"], "a", &[], true),
        "mé" => e(&["m"], "e", &[], false),
        "ga" => e(&["g"], "a", &[], true),
        _ => return None,
    })
}

const KEEP_CODA: [&str; 7] = ["sis", "jus", "lus", "tus", "ex", "christ", "et"];

fn is_vowel_char(c: char) -> bool {
    "aàâäeéèêëiîïoôöuùûüyœ".contains(c)
}

fn is_front(c: char) -> bool {
    "eéèêëiîïy".contains(c)
}

/// Convert one French word or syllable into a sung syllable.
pub fn word_to_syllable(raw: &str) -> SylSpec {
    let display = if raw.trim().is_empty() { "ah".to_string() } else { raw.trim().to_string() };
    let normalized: String = display
        .to_lowercase()
        .replace(['’', '\''], "'")
        .chars()
        .filter(|c| "abcdefghijklmnopqrstuvwxyzàâäéèêëîïôöùûüÿçœ'".contains(*c))
        .collect();
    if normalized.is_empty() {
        return syl(&display, &[], "ɑ", 1, &[]);
    }
    if let Some(x) = exact(&normalized) {
        let mut s = syl(&display, x.onset, x.nucleus, x.stress, x.coda);
        s.word_end = x.word_end;
        return s;
    }

    let mut s: Vec<char> = normalized.chars().collect();
    let mut prefix: Vec<char> = Vec::new();
    if let Some(ap) = s.iter().position(|c| *c == '\'') {
        if ap < s.len() - 1 {
            prefix = s[..ap].to_vec();
            s = s[ap + 1..].to_vec();
        }
    }
    let word: String = s.iter().collect();

    let mut onset: Vec<&'static str> = Vec::new();
    let push_onset = |src: &[char], idx: usize, onset: &mut Vec<&'static str>| -> usize {
        let ch = src[idx];
        let next = src.get(idx + 1).copied().unwrap_or(' ');
        let next2 = src.get(idx + 2).copied().unwrap_or(' ');
        match (ch, next) {
            ('c', 'h') => {
                onset.push(if next2 == 'r' { "k" } else { "ʃ" });
                return 2;
            }
            ('p', 'h') => {
                onset.push("f");
                return 2;
            }
            ('t', 'h') => {
                onset.push("t");
                return 2;
            }
            ('g', 'n') => {
                onset.push("ɲ");
                return 2;
            }
            ('q', 'u') => {
                onset.push("k");
                return 2;
            }
            ('g', 'u') if is_front(next2) => {
                onset.push("g");
                return 2;
            }
            ('c', n) if is_front(n) || n == 'ï' => {
                onset.push("s");
                return 1;
            }
            ('g', n) if is_front(n) || n == 'ï' => {
                onset.push("ʒ");
                return 1;
            }
            _ => {}
        }
        let m = match ch {
            'b' => "b",
            'c' => "k",
            'ç' => "s",
            'd' => "d",
            'f' => "f",
            'g' => "g",
            'j' => "ʒ",
            'k' => "k",
            'l' => "l",
            'm' => "m",
            'n' => "n",
            'p' => "p",
            'q' => "k",
            'r' => "ʁ",
            's' => "s",
            't' => "t",
            'v' => "v",
            'w' => "w",
            'x' => "k",
            'z' => "z",
            _ => "",
        };
        if !m.is_empty() {
            onset.push(m);
        }
        1
    };

    if !prefix.is_empty() {
        let p: String = prefix.iter().collect();
        match p.as_str() {
            "qu" => onset.push("k"),
            "c" | "s" => onset.push("s"),
            "j" => onset.push("ʒ"),
            _ => {
                push_onset(&prefix, 0, &mut onset);
            }
        }
    }

    let mut i = 0;
    while i < s.len() && !is_vowel_char(s[i]) {
        if s[i] == 'h' {
            i += 1;
            continue;
        }
        i += push_onset(&s, i, &mut onset);
    }

    let rest: String = s[i.min(s.len())..].iter().collect();
    if rest.is_empty() {
        onset.truncate(2);
        return syl(&display, &onset, "ɑ", 1, &[]);
    }

    let starts = |p: &str| rest.starts_with(p);
    let not_vowel_after = |n: usize| rest.chars().nth(n).is_none_or(|c| !is_vowel_char(c));
    let mut nucleus = "ɑ";
    let mut stress = 1u8;
    let mut vlen = 1usize;
    let mut nasal = false;

    if starts("eau") || starts("au") {
        nucleus = "o";
        vlen = if starts("eau") { 3 } else { 2 };
    } else if starts("oû") || starts("où") || starts("ou") {
        nucleus = "u";
        vlen = 2;
    } else if starts("oi") || starts("oî") || starts("oy") {
        if onset.last() != Some(&"w") {
            onset.push("w");
        }
        nucleus = "a";
        vlen = 2;
    } else if starts("ui") {
        if onset.last() != Some(&"ɥ") {
            onset.push("ɥ");
        }
        nucleus = "i";
        vlen = 2;
    } else if starts("œu") || starts("eu") || starts("ieux") {
        if starts("ieux") {
            onset.push("j");
            nucleus = "ø";
            vlen = 4;
        } else if starts("eur") {
            nucleus = "œ";
            vlen = 2;
        } else {
            nucleus = "ø";
            vlen = if starts("œu") { 3 } else { 2 };
        }
    } else if (starts("ain") || starts("aim") || starts("ein") || starts("eim") || starts("ien")) && not_vowel_after(3) {
        if starts("ien") {
            onset.push("j");
        }
        nucleus = "ɛ";
        vlen = 3;
        nasal = true;
    } else if starts("ai") || starts("ei") || starts("è") || starts("ê") {
        nucleus = "ɛ";
        vlen = if starts("ai") || starts("ei") { 2 } else { 1 };
    } else if starts("é") {
        nucleus = "e";
    } else if (starts("an") || starts("am") || starts("en") || starts("em")) && not_vowel_after(2) {
        nucleus = "ɑ";
        vlen = 2;
        nasal = true;
    } else if (starts("on") || starts("om")) && not_vowel_after(2) {
        nucleus = "o";
        vlen = 2;
        nasal = true;
    } else if ["in", "im", "un", "um", "yn", "ym"].iter().any(|p| starts(p)) && not_vowel_after(2) {
        nucleus = "ɛ";
        vlen = 2;
        nasal = true;
    } else if rest.starts_with('e') && rest.chars().skip(1).all(|c| !is_vowel_char(c)) {
        let tail: String = rest.chars().skip(1).collect();
        if tail == "r" || tail == "z" {
            nucleus = "e";
        } else if tail.starts_with(['c', 'f', 'l', 'r', 's', 't', 'x']) {
            nucleus = "ɛ";
        } else {
            nucleus = "ə";
            stress = 0;
        }
    } else if rest.starts_with(['i', 'î', 'ï', 'y']) {
        nucleus = "i";
    } else if rest.starts_with(['u', 'ù', 'û', 'ü']) {
        nucleus = "y";
    } else if rest.starts_with(['o', 'ô', 'ö']) {
        if starts("oë") {
            nucleus = "ɛ";
            vlen = 2;
        } else if rest.chars().nth(1).is_some_and(|c| "rlnm".contains(c)) {
            nucleus = "ɔ";
        } else {
            nucleus = "o";
        }
    } else if rest.starts_with(['a', 'à', 'â', 'ä']) {
        nucleus = "a";
    }

    let mut coda_raw: String = rest.chars().skip(vlen).collect();
    for suffix in ["es", "ent", "e"] {
        if let Some(stripped) = coda_raw.strip_suffix(suffix) {
            coda_raw = stripped.to_string();
            break;
        }
    }
    let keep = KEEP_CODA.contains(&word.as_str());
    let mut coda: Vec<&'static str> = Vec::new();
    if !nasal && !coda_raw.is_empty() {
        let mut spoken = coda_raw.clone();
        if !keep {
            spoken = spoken.trim_end_matches(['s', 'd', 't', 'x', 'z']).to_string();
            let tail: String = rest.chars().skip(1).collect();
            if rest.starts_with('e') && (tail == "r" || tail == "z") && word.chars().count() > 2 {
                spoken.clear();
            }
        }
        if spoken.contains("ch") {
            coda.push("ʃ");
        } else if spoken.contains('g') || spoken == "j" {
            coda.push("ʒ");
        } else {
            for ch in spoken.chars() {
                match ch {
                    'r' => coda.push("ʁ"),
                    'l' => coda.push("l"),
                    'm' => coda.push("m"),
                    'n' => coda.push("n"),
                    'f' => coda.push("f"),
                    'k' | 'c' | 'q' => coda.push("k"),
                    'p' => coda.push("p"),
                    't' if keep => coda.push("t"),
                    's' if keep => coda.push("s"),
                    'x' => {
                        coda.push("k");
                        coda.push("s");
                    }
                    _ => {}
                }
            }
        }
    }
    onset.truncate(3);
    coda.truncate(2);
    syl(&display, &onset, nucleus, stress, &coda)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn exact_and_rules() {
        assert_eq!(word_to_syllable("noël").nucleus, "ɔ");
        let s = word_to_syllable("chantons");
        assert_eq!(s.onset, vec!["ʃ".to_string()]);
        assert_eq!(s.nucleus, "ɑ");
        let s = word_to_syllable("bergers");
        assert_eq!(s.onset[0], "b");
    }
}
