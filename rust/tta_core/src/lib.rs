//! Tune the Angels core: the four singing angels of the Tune the Angels choir, built on the
//! CHIMERA physical-modelling vocal engine (https://github.com/jamesondh/chimera-vocal-synth,
//! MIT, © Jameson Hodge). Exposed to the JUCE plugin through a small C ABI (`ffi`).

pub mod angel;
pub mod ffi;
pub mod french;
pub mod singer;
pub mod text;
pub mod tuning;
