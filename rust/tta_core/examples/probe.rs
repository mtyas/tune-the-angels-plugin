//! Prints, every 5 ms around a note's start and end, the output level, lung pressure, gate and
//! lip aperture/jaw: shows whether the mouth moves while air still flows.
use tta_core::angel::{Angel, Mode};
use tta_core::text::{make_lyrics, Lang};
use tta_core::tuning::TuneIn;

fn main() {
    let args: Vec<String> = std::env::args().collect();
    let mode = args.get(1).map(|s| s.as_str()).unwrap_or("sing");
    let text = args.get(2).cloned().unwrap_or_else(|| "Glo-ri-a".into());
    let host = 48000.0;
    let mut a = Angel::new(0, host, 30517.578125, 0.0, 0.0);
    a.set_mode(if mode == "vowel" { Mode::Vowel } else { Mode::Sing });
    a.set_lyrics(&make_lyrics(&text, Lang::English));
    a.set_tune(TuneIn { vowel: 0.40, breath: 0.65, purity: 0.65, grace: 0.65 }, 0.12, 35.0);
    let blk = 240; // 5 ms
    let mut buf = vec![0f32; blk];
    let mut tele = tta_core::angel::Telemetry::default();
    let mut t = 0.0;
    let mut step = |a: &mut Angel, t: &mut f64, label: &str| {
        a.render(&mut buf);
        let rms = (buf.iter().map(|x| (*x as f64).powi(2)).sum::<f64>() / blk as f64).sqrt();
        a.telemetry(&mut tele);
        println!("{:6.3} {:5} rms {:.4} plung {:7.1} gate {:.2} voic {:.2} noise {:.3} jaw {:.2} lipAp {:.2} or_len {:.1}",
                 *t, label, rms, tele.p_lung, tele.gate, tele.voicing, tele.noise, tele.artic[0], tele.artic[7], tele.or_len);
        *t += blk as f64 / host;
    };
    for _ in 0..4 { step(&mut a, &mut t, "pre"); }
    for n in 0..2 {
        let midi = 48.0 + n as f64 * 3.0;
        a.note_on(midi, 100.0, 1.0, n, false);
        for _ in 0..40 { step(&mut a, &mut t, "on"); }
        a.note_off(midi, false);
        for _ in 0..60 { step(&mut a, &mut t, "off"); }
    }
}
