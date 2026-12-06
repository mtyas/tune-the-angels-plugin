use chimera::engine::Engine;
use chimera::control::singer::{Singer, syllables_from};
use std::time::Instant;
fn main() {
    for fs in [44100.0, 48000.0, 96000.0] {
        let mut e = Engine::new(fs);
        let mut s = Singer::new();
        let _ = s.set_syllables(syllables_from(&[]));
        s.note_on(&mut e, 60, 100.0);
        let mut buf = vec![0f32; 512];
        let secs = 3.0;
        let n = (fs * secs / 512.0) as usize;
        let t = Instant::now();
        let mut peak = 0f32;
        for _ in 0..n { e.render(&mut buf); for x in &buf { peak = peak.max(x.abs()); } }
        let el = t.elapsed().as_secs_f64();
        println!("fs {fs}: {:.1}% of one core per voice (peak {peak:.3})", 100.0 * el / secs);
    }
}
