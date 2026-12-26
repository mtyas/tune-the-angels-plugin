#include "Params.h"

namespace tta
{
juce::String angelParam (int angel, const char* name) { return "a" + juce::String (angel + 1) + "_" + name; }

const juce::StringArray& modeNames()
{
    static const juce::StringArray s { "Vowel", "Sing lyrics", "Speak" };
    return s;
}

const juce::StringArray& allocNames()
{
    static const juce::StringArray s { "Choir order (lowest = Angel 1)",
                                       "Choir spread",
                                       "Round robin",
                                       "Sequential (first free)",
                                       "Tessitura (best range)",
                                       "Unison (all angels)",
                                       "MIDI channel per angel",
                                       "Keyboard split",
                                       "Random" };
    return s;
}

const juce::StringArray& allocDescriptions()
{
    static const juce::StringArray s {
        "Held notes are sorted: the lowest always sings on Angel 1 (Balthazar), the next on Angel 2 and so on. "
        "When you add a lower note the choir re-voices smoothly, like real singers sharing out a chord.",
        "Like choir order, but outer voices are pinned: two notes go to Bass and Soprano, three to Bass, Alto and Soprano.",
        "Each new note goes to the next angel in turn: 1, 2, 3, 4, 1...",
        "Each new note goes to the first free angel, always starting from Angel 1.",
        "Each note goes to the free angel whose vocal range suits it best.",
        "Every enabled angel sings the same (last) note: a huge monophonic choir lead.",
        "Each angel listens to its own MIDI channel (set per angel). Channel 0 = omni.",
        "Each angel answers only the keys inside its low/high range.",
        "A random free angel takes each note.",
    };
    return s;
}

const juce::StringArray& stealNames()
{
    static const juce::StringArray s { "Oldest", "Newest", "Lowest", "Highest", "Closest pitch", "None (ignore)" };
    return s;
}

const juce::StringArray& advanceNames()
{
    static const juce::StringArray s { "Per chord", "Per note", "Per angel" };
    return s;
}

const juce::StringArray& reverbStageNames()
{
    static const juce::StringArray s { "Snowy Clearing",
                                       "Wooden Nativity Chapel",
                                       "Village Parish Church",
                                       "Ancient Stone Abbey",
                                       "Gothic Cathedral",
                                       "Crystal Ice Basilica",
                                       "Sanctuary of Northern Lights",
                                       "Firmament of Stars",
                                       "Infinite Celestial Choir",
                                       "Infinite Celestial Choir +1",
                                       "Infinite Celestial Choir +2",
                                       "Infinite Celestial Choir +3",
                                       "Infinite Celestial Choir +4" };
    return s;
}

const juce::StringArray& mpeNames()
{
    static const juce::StringArray s { "Off", "Auto (when the controller announces MPE)", "On" };
    return s;
}

const juce::StringArray& slideNames()
{
    static const juce::StringArray s { "Vowel (brightness for lyrics/speech)", "Brightness", "Off" };
    return s;
}

const juce::StringArray& harmonyNames()
{
    static const juce::StringArray s { "Off", "Octave below", "Thirds", "Sixths", "Organum (fourth and octave)", "Close harmony (3 parts)", "Hymn (4 parts)" };
    return s;
}

const juce::StringArray& keyNames()
{
    static const juce::StringArray s { "C", "C# / Db", "D", "D# / Eb", "E", "F", "F# / Gb", "G", "G# / Ab", "A", "A# / Bb", "B" };
    return s;
}

const juce::StringArray& scaleNames()
{
    static const juce::StringArray s { "Major", "Minor", "Harmonic minor", "Dorian", "Mixolydian" };
    return s;
}

bool isControllerSetting (const juce::String& id) { return id == pid::mpe || id == pid::mpeBendRange; }

const std::array<AngelInfo, kAngels>& angelInfos()
{
    static const std::array<AngelInfo, kAngels> a { {
        { "Balthazar", "Bass", 0xff63b3ed, 0.40f, 0.65f, 0.65f, 0.65f, 0.00f, 0.00f, 40, 64, -0.58f },
        { "Gabriel", "Tenor", 0xff68d391, 0.58f, 0.66f, 0.68f, 0.68f, 0.28f, 0.00f, 48, 69, -0.20f },
        { "Cassiel", "Alto", 0xfff687b3, 0.44f, 0.66f, 0.66f, 0.66f, 0.85f, 0.05f, 53, 74, 0.20f },
        { "Seraphina", "Soprano", 0xfffbd38d, 0.60f, 0.68f, 0.70f, 0.70f, 0.72f, 0.38f, 60, 81, 0.58f },
    } };
    return a;
}

namespace
{
    using APF = juce::AudioParameterFloat;
    using APC = juce::AudioParameterChoice;
    using APB = juce::AudioParameterBool;
    using API = juce::AudioParameterInt;
    using Attr = juce::AudioParameterFloatAttributes;

    juce::ParameterID id (const juce::String& s) { return { s, 1 }; }

    juce::String noteName (int n) { return juce::MidiMessage::getMidiNoteName (n, true, true, 4); }

    /** "C4", "f#3", "Bb-1" or a plain MIDI number. */
    int noteFromText (const juce::String& text)
    {
        const auto s = text.trim();
        static const int steps[] = { 9, 11, 0, 2, 4, 5, 7 }; // A to G
        const auto letter = juce::CharacterFunctions::toUpperCase (s[0]);
        if (letter < 'A' || letter > 'G')
            return juce::jlimit (0, 127, s.getIntValue());
        int at = 1, note = steps[letter - 'A'];
        for (; s[at] == '#' || s[at] == 'b'; ++at)
            note += s[at] == '#' ? 1 : -1;
        const auto octave = s.substring (at).trim();
        return juce::jlimit (0, 127, note + 12 * ((octave.isEmpty() ? 4 : octave.getIntValue()) + 1));
    }

    /** A fixed number of decimals, and never "-0". */
    juce::String fixed (float v, int decimals)
    {
        const auto s = decimals == 0 ? juce::String (juce::roundToInt (v)) : juce::String (v, decimals);
        return s.startsWithChar ('-') && ! s.containsAnyOf ("123456789") ? s.substring (1) : s;
    }

    Attr unit (const juce::String& label, int decimals = 2)
    {
        return Attr().withLabel (label).withStringFromValueFunction ([decimals] (float v, int) { return fixed (v, decimals); });
    }

    Attr percent()
    {
        return Attr().withLabel ("%").withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)); })
            .withValueFromStringFunction ([] (const juce::String& s) { return s.getFloatValue() / 100.0f; });
    }

    Attr db()
    {
        return Attr().withLabel ("dB").withStringFromValueFunction ([] (float v, int) { return fixed (v, 1); });
    }

    Attr ms()
    {
        return Attr().withLabel ("ms").withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)); });
    }

    Attr pans()
    {
        return Attr().withStringFromValueFunction ([] (float v, int) {
            const int p = juce::roundToInt (std::abs (v) * 100.0f);
            return p == 0 ? juce::String ("C") : (v < 0 ? "L" : "R") + juce::String (p);
        }).withValueFromStringFunction ([] (const juce::String& text) {
            const auto s = text.trim().toUpperCase();
            const float amount = std::abs (s.retainCharacters ("0123456789.").getFloatValue()) / 100.0f;
            return juce::jlimit (-1.0f, 1.0f, s.containsAnyOf ("L-") ? -amount : amount);
        });
    }

    juce::NormalisableRange<float> skewed (float lo, float hi, float centre)
    {
        juce::NormalisableRange<float> r (lo, hi);
        r.setSkewForCentre (centre);
        return r;
    }
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    auto perf = std::make_unique<juce::AudioProcessorParameterGroup> ("perf", "Performance", "|");
    perf->addChild (std::make_unique<APC> (id (pid::mode), "Voice mode", modeNames(), 0)); // Vowel
    perf->addChild (std::make_unique<APC> (id (pid::alloc), "Voice allocation", allocNames(), 0));
    perf->addChild (std::make_unique<APC> (id (pid::steal), "Voice stealing", stealNames(), 0));
    perf->addChild (std::make_unique<APB> (id (pid::legato), "Legato", true));
    perf->addChild (std::make_unique<APF> (id (pid::glide), "Glide time", skewed (0.0f, 1000.0f, 150.0f), 120.0f, ms()));
    perf->addChild (std::make_unique<APF> (id (pid::chordWindow), "Chord window", juce::NormalisableRange<float> (0.0f, 120.0f), 40.0f, ms()));
    perf->addChild (std::make_unique<APC> (id (pid::lyricAdvance), "Lyric advance", advanceNames(), 0));
    perf->addChild (std::make_unique<API> (id (pid::bendRange), "Pitch bend range", 0, 24, 2));
    perf->addChild (std::make_unique<APC> (id (pid::mpe), "MPE", mpeNames(), (int) MpeMode::Auto));
    perf->addChild (std::make_unique<API> (id (pid::mpeBendRange), "MPE note bend range", 1, 96, 48));
    perf->addChild (std::make_unique<APC> (id (pid::slideTarget), "MPE slide (CC74)", slideNames(), (int) SlideTarget::Vowel));
    perf->addChild (std::make_unique<APF> (id (pid::slideAmt), "MPE slide amount", juce::NormalisableRange<float> (0.0f, 1.0f), 0.6f, percent()));
    perf->addChild (std::make_unique<APF> (id (pid::vibrato), "Sung vibrato", juce::NormalisableRange<float> (0.0f, 100.0f), 35.0f, unit ("c", 0)));
    perf->addChild (std::make_unique<APF> (id (pid::modVibrato), "Mod wheel vibrato", juce::NormalisableRange<float> (0.0f, 100.0f), 40.0f, unit ("c", 0)));
    perf->addChild (std::make_unique<APF> (id (pid::pressureAmt), "Pressure/breath amount", juce::NormalisableRange<float> (0.0f, 1.0f), 0.5f, percent()));
    perf->addChild (std::make_unique<APF> (id (pid::velSens), "Velocity sensitivity", juce::NormalisableRange<float> (0.0f, 1.0f), 0.7f, percent()));
    perf->addChild (std::make_unique<APB> (id (pid::keyswitch), "Lyric keyswitches", true));
    perf->addChild (std::make_unique<API> (id (pid::ksBase), "Keyswitch base note", 0, 116, 24, juce::AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int) { return noteName (v); }).withValueFromStringFunction (noteFromText)));
    perf->addChild (std::make_unique<APB> (id (pid::rangeFold), "Fold notes into range", false));
    perf->addChild (std::make_unique<APF> (id (pid::speechRate), "Speech rate", skewed (0.5f, 2.0f, 1.0f), 1.0f, unit ("x", 2)));
    perf->addChild (std::make_unique<API> (id (pid::transpose), "Transpose", -24, 24, 0));
    perf->addChild (std::make_unique<APF> (id (pid::fineTune), "Fine tune", juce::NormalisableRange<float> (-100.0f, 100.0f), 0.0f, unit ("c", 1)));
    perf->addChild (std::make_unique<APF> (id (pid::a4), "Concert pitch A4", juce::NormalisableRange<float> (415.0f, 466.0f, 0.1f), 440.0f, unit ("Hz", 1)));
    layout.add (std::move (perf));

    auto engine = std::make_unique<juce::AudioProcessorParameterGroup> ("engine", "Engine", "|");
    engine->addChild (std::make_unique<APF> (id (pid::brilliance), "Brilliance", skewed (1500.0f, 9000.0f, 3770.0f), 3770.0f, unit ("Hz", 0)));
    engine->addChild (std::make_unique<APC> (id (pid::quality), "Quality", juce::StringArray { "Classic (30.5 kHz, as the web app)", "High (host rate)", "48 kHz" }, 2));
    engine->addChild (std::make_unique<APB> (id (pid::multicore), "Multicore rendering", true));
    layout.add (std::move (engine));

    auto fx = std::make_unique<juce::AudioProcessorParameterGroup> ("fx", "Mix and effects", "|");
    fx->addChild (std::make_unique<APF> (id (pid::masterVol), "Master volume", juce::NormalisableRange<float> (0.0f, 1.15f), 0.85f, percent()));
    fx->addChild (std::make_unique<APF> (id (pid::width), "Stereo width", juce::NormalisableRange<float> (0.0f, 1.5f), 1.0f, percent()));
    fx->addChild (std::make_unique<API> (id (pid::reverbLevel), "Cathedral", 0, 12, 4, juce::AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int) { return reverbStageNames()[v]; }).withValueFromStringFunction ([] (const juce::String& s) {
        const int named = reverbStageNames().indexOf (s.trim(), true);
        return named >= 0 ? named : juce::jlimit (0, 12, s.getIntValue());
    })));
    fx->addChild (std::make_unique<APF> (id (pid::reverbMix), "Reverb amount", juce::NormalisableRange<float> (0.0f, 2.0f), 1.0f, percent()));
    fx->addChild (std::make_unique<APF> (id (pid::shimmer), "Shimmer", juce::NormalisableRange<float> (0.0f, 2.0f), 1.0f, percent()));
    fx->addChild (std::make_unique<APF> (id (pid::ensemble), "Ensemble", juce::NormalisableRange<float> (0.0f, 0.5f), 0.08f, percent()));
    fx->addChild (std::make_unique<APF> (id (pid::warmth), "Warmth", juce::NormalisableRange<float> (-6.0f, 6.0f), 0.8f, db()));
    fx->addChild (std::make_unique<APF> (id (pid::silk), "Silk", juce::NormalisableRange<float> (-12.0f, 6.0f), -3.2f, db()));
    fx->addChild (std::make_unique<APB> (id (pid::comp), "Glue compressor", true));
    fx->addChild (std::make_unique<APB> (id (pid::limiter), "Safety limiter", true));
    fx->addChild (std::make_unique<APC> (id (pid::experience), "Experience", juce::StringArray { "Fun (harmony game)", "Professional" }, 1));
    fx->addChild (std::make_unique<APB> (id (pid::bloom), "Harmony reverb bloom", true));
    fx->addChild (std::make_unique<APB> (id (pid::growth), "Cathedral grows with discoveries", true));
    fx->addChild (std::make_unique<APB> (id (pid::harmonyFx), "Harmony miracles", true));
    fx->addChild (std::make_unique<APF> (id (pid::festiveVol), "Miracle volume", juce::NormalisableRange<float> (0.0f, 1.5f), 1.0f, percent()));
    fx->addChild (std::make_unique<APB> (id (pid::backing), "Festive backing", false));
    fx->addChild (std::make_unique<APF> (id (pid::backingVol), "Backing volume", juce::NormalisableRange<float> (0.0f, 1.5f), 1.0f, percent()));
    layout.add (std::move (fx));

    for (int i = 0; i < kAngels; ++i)
    {
        const auto& info = angelInfos()[(size_t) i];
        const juce::String pre = juce::String (info.name) + " ";
        auto g = std::make_unique<juce::AudioProcessorParameterGroup> ("angel" + juce::String (i + 1), juce::String (info.name) + " (" + info.role + ")", "|");
        auto P = [i] (const char* n) { return id (angelParam (i, n)); };
        g->addChild (std::make_unique<APB> (P (pid::on), pre + "on", true));
        g->addChild (std::make_unique<APF> (P (pid::vol), pre + "volume", juce::NormalisableRange<float> (0.0f, 1.15f), 0.85f, percent()));
        g->addChild (std::make_unique<APF> (P (pid::pan), pre + "pan", juce::NormalisableRange<float> (-1.0f, 1.0f), info.pan, pans()));
        g->addChild (std::make_unique<APB> (P (pid::mute), pre + "mute", false));
        g->addChild (std::make_unique<APB> (P (pid::solo), pre + "solo", false));
        g->addChild (std::make_unique<APF> (P (pid::vowel), pre + "vowel", juce::NormalisableRange<float> (0.0f, 1.0f), info.vowel, percent()));
        g->addChild (std::make_unique<APF> (P (pid::breath), pre + "breath", juce::NormalisableRange<float> (0.0f, 1.0f), info.breath, percent()));
        g->addChild (std::make_unique<APF> (P (pid::purity), pre + "purity", juce::NormalisableRange<float> (0.0f, 1.0f), info.purity, percent()));
        g->addChild (std::make_unique<APF> (P (pid::grace), pre + "grace", juce::NormalisableRange<float> (0.0f, 1.0f), info.grace, percent()));
        g->addChild (std::make_unique<APF> (P (pid::detune), pre + "detune", juce::NormalisableRange<float> (-100.0f, 100.0f), 0.0f, unit ("c", 1)));
        g->addChild (std::make_unique<API> (P (pid::octave), pre + "octave", -2, 2, 0));
        g->addChild (std::make_unique<APF> (P (pid::female), pre + "femininity", juce::NormalisableRange<float> (0.0f, 1.0f), info.female, percent()));
        g->addChild (std::make_unique<APF> (P (pid::child), pre + "youth", juce::NormalisableRange<float> (0.0f, 1.0f), info.child, percent()));
        auto noteAttr = juce::AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int) { return noteName (v); }).withValueFromStringFunction (noteFromText);
        g->addChild (std::make_unique<API> (P (pid::low), pre + "range low", 0, 127, info.low, noteAttr));
        g->addChild (std::make_unique<API> (P (pid::high), pre + "range high", 0, 127, info.high, noteAttr));
        g->addChild (std::make_unique<API> (P (pid::chan), pre + "MIDI channel", 0, 16, i + 1,
                                            juce::AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int) { return v == 0 ? juce::String ("Omni") : juce::String (v); })));
        layout.add (std::move (g));
    }

    // after everything else, so that the parameters of 1.0 keep their places
    auto harm = std::make_unique<juce::AudioProcessorParameterGroup> ("harmony", "Auto harmony", "|");
    harm->addChild (std::make_unique<APC> (id (pid::harmony), "Auto harmony", harmonyNames(), 0));
    harm->addChild (std::make_unique<APC> (id (pid::harmonyKey), "Harmony key", keyNames(), 0));
    harm->addChild (std::make_unique<APC> (id (pid::harmonyScale), "Harmony scale", scaleNames(), 0));
    layout.add (std::move (harm));
    return layout;
}

ParamRefs::ParamRefs (juce::AudioProcessorValueTreeState& s) : state (s)
{
    auto g = [this] (const juce::String& n) { return get (n); };
    mode = g (pid::mode);
    alloc = g (pid::alloc);
    steal = g (pid::steal);
    legato = g (pid::legato);
    glide = g (pid::glide);
    chordWindow = g (pid::chordWindow);
    lyricAdvance = g (pid::lyricAdvance);
    bendRange = g (pid::bendRange);
    mpe = g (pid::mpe);
    mpeBendRange = g (pid::mpeBendRange);
    slideTarget = g (pid::slideTarget);
    slideAmt = g (pid::slideAmt);
    vibrato = g (pid::vibrato);
    modVibrato = g (pid::modVibrato);
    pressureAmt = g (pid::pressureAmt);
    velSens = g (pid::velSens);
    keyswitch = g (pid::keyswitch);
    ksBase = g (pid::ksBase);
    rangeFold = g (pid::rangeFold);
    speechRate = g (pid::speechRate);
    transpose = g (pid::transpose);
    fineTune = g (pid::fineTune);
    a4 = g (pid::a4);
    brilliance = g (pid::brilliance);
    quality = g (pid::quality);
    multicore = g (pid::multicore);
    masterVol = g (pid::masterVol);
    width = g (pid::width);
    reverbLevel = g (pid::reverbLevel);
    reverbMix = g (pid::reverbMix);
    shimmer = g (pid::shimmer);
    ensemble = g (pid::ensemble);
    warmth = g (pid::warmth);
    silk = g (pid::silk);
    comp = g (pid::comp);
    limiter = g (pid::limiter);
    experience = g (pid::experience);
    bloom = g (pid::bloom);
    growth = g (pid::growth);
    harmonyFx = g (pid::harmonyFx);
    festiveVol = g (pid::festiveVol);
    backing = g (pid::backing);
    backingVol = g (pid::backingVol);
    harmony = g (pid::harmony);
    harmonyKey = g (pid::harmonyKey);
    harmonyScale = g (pid::harmonyScale);
    for (int i = 0; i < kAngels; ++i)
    {
        auto a = [&] (const char* n) { return get (angelParam (i, n)); };
        auto& r = angels[(size_t) i];
        r.on = a (pid::on);
        r.vol = a (pid::vol);
        r.pan = a (pid::pan);
        r.mute = a (pid::mute);
        r.solo = a (pid::solo);
        r.vowel = a (pid::vowel);
        r.breath = a (pid::breath);
        r.purity = a (pid::purity);
        r.grace = a (pid::grace);
        r.detune = a (pid::detune);
        r.octave = a (pid::octave);
        r.female = a (pid::female);
        r.child = a (pid::child);
        r.low = a (pid::low);
        r.high = a (pid::high);
        r.chan = a (pid::chan);
    }
}

std::atomic<float>* ParamRefs::get (const juce::String& id) const
{
    auto* p = state.getRawParameterValue (id);
    jassert (p != nullptr);
    return p;
}
} // namespace tta
