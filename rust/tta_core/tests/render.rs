//! End-to-end: every mode makes sound at host rates through the resampler, then sleeps.

use tta_core::angel::{Angel, Mode, Telemetry};
use tta_core::text::{Lang, make_lyrics, make_speech};

fn rms(x: &[f32]) -> f64 {
    (x.iter().map(|s| (*s as f64) * (*s as f64)).sum::<f64>() / x.len().max(1) as f64).sqrt()
}

fn run(mode: Mode, host: f64, internal: f64) -> (f64, f64) {
    let mut a = Angel::new(0, host, internal, 0.0, 0.0);
    a.set_mode(mode);
    let l = make_lyrics("Glo-ri-a in ex-cel-sis", Lang::English);
    a.set_lyrics(&l);
    let sp = Box::new(make_speech("Peace on earth.", Lang::English, 0.0, 0.0, 1.0));
    unsafe { a.set_speech(core::ptr::NonNull::new(&*sp as *const _ as *mut _)) };
    let mut buf = vec![0f32; 512];
    a.note_on(55.0, 100.0, 1.0, 0, false);
    let mut on = Vec::new();
    for _ in 0..(host * 0.8 / 512.0) as usize {
        a.render(&mut buf);
        on.extend_from_slice(&buf);
    }
    a.note_off(55.0, false);
    for _ in 0..(host * 3.0 / 512.0) as usize {
        a.render(&mut buf);
    }
    let mut t = Telemetry::default();
    a.telemetry(&mut t);
    assert!(!a.is_active() || mode == Mode::Speak, "{mode:?} should sleep after release");
    (rms(&on[on.len() / 4..]), rms(&buf))
}

#[test]
fn modes_make_sound_and_sleep() {
    for (host, internal) in [(48000.0, 30500.0), (44100.0, 44100.0), (96000.0, 30500.0)] {
        for mode in [Mode::Vowel, Mode::Sing, Mode::Speak] {
            let (on, tail) = run(mode, host, internal);
            println!("{mode:?} host {host} internal {internal}: on {on:.4} tail {tail:.6}");
            assert!(on > 0.005, "{mode:?} {host}/{internal}: too quiet {on}");
            assert!(on < 0.9, "{mode:?}: too loud {on}");
            assert!(tail < 1e-3, "{mode:?}: tail {tail}");
        }
    }
}

/// Moving the mod wheel or a knob on a softly held vowel used to click at every step.
#[test]
fn controls_on_a_soft_vowel_do_not_click() {
    use tta_core::angel::{Angel, Mode};
    use tta_core::tuning::TuneIn;

    let mut a = Angel::new(0, 48000.0, 30517.578125, 0.0, 0.0);
    a.set_mode(Mode::Vowel);
    let tune = TuneIn { vowel: 0.40, breath: 0.65, purity: 0.65, grace: 0.65 };
    a.set_tune(tune, 0.12, 35.0);
    let mut buf = [0f32; 256];
    for _ in 0..40 {
        a.render(&mut buf);
    }
    a.note_on(55.0, 0.5, 0.55, -1, false);

    // the largest fourth difference (a steep high-pass: clicks stand far above the voice)
    let mut hist = [0f32; 4];
    let mut peak = |a: &mut Angel, blocks: usize, wiggle: bool| {
        let mut worst = 0f32;
        for b in 0..blocks {
            if wiggle {
                let x = (b as f64 * 0.07).sin() * 0.5 + 0.5;
                a.set_expression(1.0, 0.0, 60.0 * x);
                a.set_tune(TuneIn { breath: 0.55 + 0.2 * x, ..tune }, 0.12, 35.0);
            }
            a.render(&mut buf);
            for &s in &buf {
                let d = s - 4.0 * hist[3] + 6.0 * hist[2] - 4.0 * hist[1] + hist[0];
                hist = [hist[1], hist[2], hist[3], s];
                worst = worst.max(d.abs());
            }
        }
        worst
    };
    peak(&mut a, 150, false);
    let still = peak(&mut a, 150, false);
    let moving = peak(&mut a, 200, true);
    println!("still {still:.6} moving {moving:.6}");
    assert!(moving < still * 3.0, "controls click: {moving} while moving, {still} when still");
}
