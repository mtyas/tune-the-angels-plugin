use tta_core::text::{make_lyrics, Lang};
fn main() {
    let t = std::env::args().nth(1).unwrap();
    let l = make_lyrics(&t, Lang::Auto);
    for (i, s) in l.info.iter().enumerate() { println!("{i}: {:?}", s); }
    println!("lines {:?}", l.line_starts);
}
