#include "ChoirEngine.h"

namespace tta
{
namespace
{
    constexpr float kVoiceBoost[kAngels] = { 0.36f, 0.32f, 0.30f, 0.28f };
    constexpr double kHpHz[kAngels] = { 55, 75, 110, 145 };
    constexpr double kBodyHz[kAngels] = { 210, 245, 290, 340 };
    constexpr double kLpHz[kAngels] = { 4200, 4700, 5200, 5600 };
    constexpr double kClassicRate = 30500.0;
    constexpr double kDefaultDrive = 0.75;
    constexpr int kVibratoStep = 64;

    /** What a key's velocity does to the voice; 96 is neutral, and so is no sensitivity */
    struct Touch
    {
        Touch (float velocity, float sensitivity) noexcept
        {
            const float v = std::max (velocity, 0.02f) * (127.0f / 96.0f);
            level = std::pow (v, 1.5f * sensitivity);
            treble = std::pow (v, 0.7f * sensitivity);
        }
        float level, treble;
    };

    double secondsSince (juce::int64 ticks) noexcept
    {
        return juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - ticks);
    }

    float val (const std::atomic<float>* a) noexcept { return a->load (std::memory_order_relaxed); }
    bool on (const std::atomic<float>* a) noexcept { return a->load (std::memory_order_relaxed) >= 0.5f; }
    int ival (const std::atomic<float>* a) noexcept { return (int) std::lround (a->load (std::memory_order_relaxed)); }

    int helperThreads()
    {
        const auto hw = (int) std::thread::hardware_concurrency();
        return clampv (hw - 1, 0, kAngels - 1);
    }
} // namespace

ChoirEngine::ChoirEngine (juce::AudioProcessorValueTreeState& s) : apvts (s), p (s), pool (helperThreads())
{
    Dictionary::retain();
    chanExpr.fill (1.0f);
    for (int a = 0; a < kAngels; ++a)
    {
        msFemale[(size_t) a] = pendingFemale[(size_t) a] = val (p.angels[(size_t) a].female);
        msChild[(size_t) a] = pendingChild[(size_t) a] = val (p.angels[(size_t) a].child);
    }
}

ChoirEngine::~ChoirEngine()
{
    // audio has stopped: whatever is in flight can be freed here
    Command c;
    while (commands.pop (c))
        pendingCommands.push_back (c);
    for (auto& pc : pendingCommands)
    {
        switch (pc.type)
        {
            case Command::Lyrics: delete static_cast<LyricsPack*> (pc.ptr); break;
            case Command::Speech: delete static_cast<SpeechPack*> (pc.ptr); break;
            case Command::Voice: tta_voice_free (static_cast<TtaVoice*> (pc.ptr)); break;
            case Command::Angels: delete static_cast<AngelSet*> (pc.ptr); break;
            default: break;
        }
    }
    Garbage g;
    while (garbage.pop (g))
        freeGarbage (g);
    delete angels;
    delete lyrics;
    delete speech;
    Dictionary::release();
}

// ====================================================================== message thread

std::unique_ptr<ChoirEngine::AngelSet> ChoirEngine::makeAngelSet (double hostRate, int quality)
{
    auto set = std::make_unique<AngelSet>();
    set->hostRate = hostRate;
    set->internalRate = quality == 0 ? kClassicRate : quality == 1 ? hostRate : 48000.0;
    set->generation = ++msGeneration;
    for (int a = 0; a < kAngels; ++a)
    {
        const float f = val (p.angels[(size_t) a].female), c = val (p.angels[(size_t) a].child);
        msFemale[(size_t) a] = pendingFemale[(size_t) a] = f;
        msChild[(size_t) a] = pendingChild[(size_t) a] = c;
        set->a[(size_t) a] = tta_angel_new (a, hostRate, set->internalRate, f, c);
    }
    msInternalRate = set->internalRate;
    return set;
}

void ChoirEngine::send (const Command& c)
{
    flushPending();
    if (! pendingCommands.empty() || ! commands.push (c))
        pendingCommands.push_back (c);
}

void ChoirEngine::flushPending()
{
    size_t i = 0;
    for (; i < pendingCommands.size(); ++i)
        if (! commands.push (pendingCommands[i]))
            break;
    pendingCommands.erase (pendingCommands.begin(), pendingCommands.begin() + (std::ptrdiff_t) i);
}

void ChoirEngine::freeGarbage (const Garbage& g)
{
    switch (g.type)
    {
        case Garbage::Lyrics: delete static_cast<LyricsPack*> (g.ptr); break;
        case Garbage::Speech: delete static_cast<SpeechPack*> (g.ptr); break;
        case Garbage::Voice: tta_voice_free (static_cast<TtaVoice*> (g.ptr)); break;
        case Garbage::Angels: delete static_cast<AngelSet*> (g.ptr); break;
    }
}

void ChoirEngine::rebuildLyrics()
{
    auto pack = buildLyrics (msLyricsText, msLang, &syllableView);
    lyricsBuiltWithDict = Dictionary::ready();
    lastTextError = pack->lyrics == nullptr ? juce::String ("These lyrics could not be read.") : juce::String();
    Command c;
    c.type = Command::Lyrics;
    c.ptr = pack.release();
    c.generation = ++msLyricsGeneration;
    send (c);
}

void ChoirEngine::rebuildSpeech()
{
    auto pack = buildSpeech (msSpeechText, msLang, msSpeechRate, msFemale, msChild);
    Command c;
    c.type = Command::Speech;
    c.ptr = pack.release();
    send (c);
}

void ChoirEngine::setTexts (const juce::String& lyricsText, const juce::String& speechText, int lang)
{
    const bool langChanged = lang != msLang;
    msLang = lang;
    if (langChanged || lyricsText != msLyricsText || msLyricsGeneration == 0)
    {
        msLyricsText = lyricsText;
        rebuildLyrics();
    }
    if (langChanged || speechText != msSpeechText)
    {
        msSpeechText = speechText;
        rebuildSpeech();
    }
}

void ChoirEngine::cursorCommand (int op, int value)
{
    Command c;
    c.type = Command::Cursor;
    c.op = op;
    c.value = value;
    send (c);
}

void ChoirEngine::panic()
{
    Command c;
    c.type = Command::Panic;
    send (c);
}

void ChoirEngine::messageTick()
{
    Garbage g;
    while (garbage.pop (g))
        freeGarbage (g);
    flushPending();

    if (msHostRate <= 0)
        return;

    // quality switch: a new set of angels at the new internal rate
    const int q = ival (p.quality);
    if (q != msQuality)
    {
        msQuality = q;
        Command c;
        c.type = Command::Angels;
        c.ptr = makeAngelSet (msHostRate, q).release();
        send (c);
        rebuildSpeech();
        return;
    }

    // body (femininity / youth) changes: prepare a new vocal tract and hot-swap it
    const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
    bool speechDirty = false;
    for (int a = 0; a < kAngels; ++a)
    {
        const float f = val (p.angels[(size_t) a].female), c = val (p.angels[(size_t) a].child);
        if (std::abs (f - msFemale[(size_t) a]) < 1e-4f && std::abs (c - msChild[(size_t) a]) < 1e-4f)
            continue;
        if (f != pendingFemale[(size_t) a] || c != pendingChild[(size_t) a])
        {
            pendingFemale[(size_t) a] = f;
            pendingChild[(size_t) a] = c;
            bodyChangedAt[(size_t) a] = now;
            continue;
        }
        if (now - bodyChangedAt[(size_t) a] < 0.12)
            continue;
        if (auto* v = tta_voice_prepare (msInternalRate, f, c))
        {
            Command cmd;
            cmd.type = Command::Voice;
            cmd.ptr = v;
            cmd.angel = a;
            cmd.generation = msGeneration;
            cmd.female = f;
            cmd.child = c;
            send (cmd);
        }
        msFemale[(size_t) a] = f;
        msChild[(size_t) a] = c;
        speechDirty = true;
    }

    const float rate = val (p.speechRate);
    if (std::abs (rate - msSpeechRate) > 1e-3f)
    {
        msSpeechRate = rate;
        speechDirty = true;
    }

    if (! lyricsBuiltWithDict && Dictionary::ready() && msLyricsGeneration > 0)
    {
        rebuildLyrics();
        speechDirty = true;
    }
    if (speechDirty)
        rebuildSpeech();
}

// ====================================================================== audio side

void ChoirEngine::prepare (double sampleRate, int block)
{
    // called with the audio stopped: the consumer side may be driven from here
    sr = sampleRate;
    maxBlock = std::max (32, block);
    songFollower.setSampleRate (sr);

    Command c;
    while (commands.pop (c))
        pendingCommands.push_back (c);

    delete angels;
    angels = nullptr;
    msHostRate = sr;
    msQuality = ival (p.quality);
    auto set = makeAngelSet (sr, msQuality);
    angels = set.release();

    // re-queue texts/cursor (the stale angel sets and voices can go)
    std::vector<Command> keep;
    for (auto& pc : pendingCommands)
    {
        if (pc.type == Command::Angels)
            delete static_cast<AngelSet*> (pc.ptr);
        else if (pc.type == Command::Voice)
            tta_voice_free (static_cast<TtaVoice*> (pc.ptr));
        else
            keep.push_back (pc);
    }
    pendingCommands = std::move (keep);
    flushPending();
    drainCommands();

    for (int a = 0; a < kAngels; ++a)
    {
        auto& r = rt[(size_t) a];
        r.buf.assign ((size_t) maxBlock, 0.0f);
        r.hp.set (Biquad::Type::Highpass, sr, kHpHz[a], 1.0);
        r.body.set (Biquad::Type::Peaking, sr, kBodyHz[a], 0.8, 1.8);
        r.deHarsh.set (Biquad::Type::Peaking, sr, 3400, 1.25, -3.4);
        r.lp.set (Biquad::Type::Lowpass, sr, kLpHz[a], 0.56);
        for (auto* b : { &r.hp, &r.body, &r.deHarsh, &r.lp })
            b->reset();
        r.gain.prepare (sr, 0.03);
        r.gain.reset (0.0f);
        r.touch.prepare (sr, 0.006);
        r.touch.reset (1.0f);
        r.treble.prepare (sr, 0.006);
        r.treble.reset (1.0f);
        r.trebleState = 0;
        r.bendRatio = 1;
        r.waveDepth = r.waveDepthTarget = 0;
        r.wavePhase = 0.21 * a;
        r.sounding = false;
        r.tuneValid = false;
        r.pitchOffset = std::numeric_limits<double>::quiet_NaN();
        r.detached = false;
        r.polyPress = r.slide = r.slideSmoothed = 0;
        r.bendSemis = 0;
    }
    trebleCoef = 1.0f - (float) std::exp (-juce::MathConstants<double>::twoPi * 1100.0 / sr);
    mix.setSize (2, maxBlock);
    festiveBuf.assign ((size_t) maxBlock, 0.0f);
    ensLp.set (Biquad::Type::Lowpass, sr, 3800, 1.0);
    ensLp.reset();
    ensL.prepare (sr, 0.05);
    ensR.prepare (sr, 0.05);

    reverb.setTargets (ival (p.reverbLevel), val (p.reverbMix), val (p.shimmer), 0.0f);
    reverb.prepare (sr, maxBlock);
    festive.prepare (sr);
    master.setTargets (val (p.masterVol), val (p.warmth), val (p.silk), on (p.comp), on (p.limiter));
    master.prepare (sr);
    harmony.reset();

    AllocEvents dummy;
    silenceAll (dummy);
    alloc.setSeed ((uint32_t) juce::Random::getSystemRandom().nextInt());
    lastMode = -1;
    lastBrilliance = -1;
    bendDirty = true;
    applyAngelSet();
    snapshotCountdown = 0;
}

void ChoirEngine::releaseResources()
{
    reverb.reset();
    festive.reset();
}

void ChoirEngine::applyAngelSet() noexcept
{
    if (angels == nullptr)
        return;
    for (int a = 0; a < kAngels; ++a)
    {
        auto* ang = angels->a[(size_t) a];
        if (ang == nullptr)
            continue;
        tta_angel_set_mode (ang, (int32_t) mode);
        tta_angel_set_post (ang, lastBrilliance > 0 ? lastBrilliance : 3770.0, kDefaultDrive);
        if (lyrics != nullptr && lyrics->lyrics != nullptr)
            tta_angel_set_lyrics (ang, lyrics->lyrics);
        if (speech != nullptr)
            tta_angel_set_speech (ang, speech->speech[(size_t) a]);
        rt[(size_t) a].tuneValid = false;
        rt[(size_t) a].sounding = false;
    }
    lastMode = -1;
    lastBrilliance = -1;
}

void ChoirEngine::drainCommands() noexcept
{
    Command c;
    while (commands.pop (c))
    {
        switch (c.type)
        {
            case Command::Lyrics:
            {
                auto* old = lyrics;
                lyrics = static_cast<LyricsPack*> (c.ptr);
                lyricsGen = c.generation;
                if (angels != nullptr && lyrics != nullptr && lyrics->lyrics != nullptr)
                    for (auto* ang : angels->a)
                        tta_angel_set_lyrics (ang, lyrics->lyrics);
                if (lyrics != nullptr && cursor >= (int) lyrics->count)
                    cursor = -1;
                if (old != nullptr && ! garbage.push ({ Garbage::Lyrics, old }))
                    jassertfalse; // leaked rather than freed on the audio thread
                break;
            }
            case Command::Speech:
            {
                auto* old = speech;
                speech = static_cast<SpeechPack*> (c.ptr);
                if (angels != nullptr)
                    for (int a = 0; a < kAngels; ++a)
                        tta_angel_set_speech (angels->a[(size_t) a], speech->speech[(size_t) a]);
                if (old != nullptr)
                    garbage.push ({ Garbage::Speech, old });
                break;
            }
            case Command::Voice:
                if (angels != nullptr && c.generation == angels->generation)
                    tta_angel_install_voice (angels->a[(size_t) c.angel], static_cast<TtaVoice*> (c.ptr), c.female, c.child);
                garbage.push ({ Garbage::Voice, c.ptr }); // the old voice (or the stale new one)
                break;
            case Command::Angels:
            {
                auto* old = angels;
                angels = static_cast<AngelSet*> (c.ptr);
                AllocEvents dummy;
                silenceAll (dummy);
                applyAngelSet();
                if (old != nullptr)
                    garbage.push ({ Garbage::Angels, old });
                break;
            }
            case Command::Cursor:
                applyCursorOp (c.op, c.value);
                break;
            case Command::Panic:
            {
                AllocEvents dummy;
                silenceAll (dummy);
                if (angels != nullptr)
                    for (auto* ang : angels->a)
                        tta_angel_all_off (ang, 1);
                for (auto& r : rt)
                {
                    r.sounding = false;
                    r.detached = false;
                }
                festive.reset();
                break;
            }
        }
    }
}

double ChoirEngine::pitchOf (int a, int pitch) const noexcept { return tuning.getPitch ((float) pitch) + rt[(size_t) a].pitchOffset; }

// ---------------------------------------------------------------------- keys and auto harmony

void ChoirEngine::silenceAll (AllocEvents& out) noexcept
{
    for (auto& h : added)
        h.n = 0;
    addedUses.fill (0);
    alloc.allNotesOff (out);
}

void ChoirEngine::keyOff (int ch, int key, int offset) noexcept
{
    if (mpeOn)
        for (int a = 0; a < kAngels; ++a)
            if (rt[(size_t) a].channel == ch && rt[(size_t) a].key == key)
                detach (a); // even when the pedal sustains it: the channel is about to be reused
    alloc.noteOff (ch, key, clock + offset, allocEvents);
    emitAlloc (offset, -1, -1);
}

void ChoirEngine::dropHarmony (int melodyKey, int offset) noexcept
{
    auto& h = added[(size_t) melodyKey];
    for (int i = 0; i < h.n; ++i)
    {
        const auto k = (size_t) h.keys[(size_t) i];
        if (addedUses[k] > 0 && --addedUses[k] == 0)
            keyOff (addedChannel[k], (int) k, offset);
    }
    h.n = 0;
}

void ChoirEngine::melodyOn (int ch, int key, float velocity, int offset) noexcept
{
    auto play = [&] (int k, float v) {
        alloc.noteOn (ch, k, v, clock + offset, allocEvents);
        emitAlloc (offset, ch, k);
    };
    play (key, velocity);

    const HarmonySettings s { (HarmonyStyle) ival (p.harmony), ival (p.harmonyKey), ival (p.harmonyScale) };
    const auto mode_ = (AllocMode) ival (p.alloc);
    // in unison every angel sings the melody, and a channel or key split decides by itself who sings
    if (s.style == HarmonyStyle::Off || mode_ == AllocMode::Unison || mode_ == AllocMode::MidiChannel)
        return;

    Added now;
    now.n = Harmonizer::parts (key, s, now.keys);
    for (int i = 0; i < now.n; ++i)
    {
        const auto k = (size_t) now.keys[(size_t) i];
        if (addedUses[k]++ == 0)
        {
            addedChannel[k] = (uint8_t) ch;
            play ((int) k, velocity * 0.9f);
        }
    }
    // the parts follow the newest melody note; an older key that is still down keeps only itself
    for (int m = 0; m < 128; ++m)
        if (added[(size_t) m].n > 0)
            dropHarmony (m, offset);
    added[(size_t) key] = now;
}

int ChoirEngine::itemCount() const noexcept
{
    if (mode == Mode::Sing)
        return lyrics != nullptr ? (int) lyrics->count : 0;
    if (mode == Mode::Speak)
        return speech != nullptr ? (int) speech->lines : 0;
    return 0;
}

bool ChoirEngine::melismaAt (int i) const noexcept
{
    return mode == Mode::Sing && lyrics != nullptr && i >= 0 && i < (int) lyrics->count && lyrics->melisma[(size_t) i] != 0;
}

int ChoirEngine::nextSyllable (int a, int offset) noexcept
{
    if (mode == Mode::Vowel)
        return -1;
    const int count = itemCount();
    if (count <= 0)
        return 0;
    auto wrap = [count] (int v) { return ((v % count) + count) % count; };
    const auto adv = (LyricAdvance) ival (p.lyricAdvance);
    if (adv == LyricAdvance::PerAngel)
    {
        auto& r = rt[(size_t) a];
        r.cursor = wrap (r.cursor + 1);
        forcedNext = -1;
        cursor = r.cursor;
        return r.cursor;
    }
    const int64_t now = clock + offset;
    const auto window = (int64_t) (val (p.chordWindow) * 0.001 * sr);
    if (adv == LyricAdvance::PerNote || cursor < 0 || forcedNext >= 0 || now - lastAdvance > window)
    {
        cursor = wrap (forcedNext >= 0 ? forcedNext : cursor + 1);
        forcedNext = -1;
        lastAdvance = now;
    }
    return cursor;
}

int ChoirEngine::peekNextSyllable (int a) const noexcept
{
    const int count = itemCount();
    if (count <= 0 || mode != Mode::Sing)
        return -1;
    const auto adv = (LyricAdvance) ival (p.lyricAdvance);
    const int v = adv == LyricAdvance::PerAngel ? rt[(size_t) a].cursor + 1 : (forcedNext >= 0 ? forcedNext : cursor + 1);
    return ((v % count) + count) % count;
}

void ChoirEngine::applyCursorOp (int op, int value) noexcept
{
    const int count = itemCount();
    if (count <= 0)
        return;
    const bool sing = mode == Mode::Sing && lyrics != nullptr;
    const int nLines = sing ? (int) lyrics->lineStarts.size() : count;
    auto lineStart = [&] (int l) { return sing ? (int) lyrics->lineStarts[(size_t) clampv (l, 0, nLines - 1)] : clampv (l, 0, count - 1); };
    const int cur = std::max (cursor, 0);
    const int line = sing ? lyrics->lineOf (cur) : cur;

    int target = 0;
    switch (op)
    {
        case 0: target = 0; break;
        case 1: target = lineStart (std::max (0, line - 1)); break;
        case 2: target = lineStart ((line + 1) % nLines); break;
        case 3: target = std::max (0, cur - 1); break;
        case 4: target = cur; break;
        case 99: target = clampv (value, 0, count - 1); break; // jump to an item (UI)
        default:
        {
            const int l = op - 5 + value;
            if (l < 0 || l >= nLines)
                return;
            target = lineStart (l);
            break;
        }
    }
    forcedNext = target;
    for (auto& r : rt)
        r.cursor = target - 1;
    lastAdvance = std::numeric_limits<int64_t>::min() / 2;
}

void ChoirEngine::push (int a, const AEv& e) noexcept
{
    auto& n = nEvents[(size_t) a];
    if (n < kMaxEvents)
        events[(size_t) a][(size_t) n++] = e;
}

// ---------------------------------------------------------------------- expression routing
//
// Plain MIDI: an angel follows the channel of the key it sings.
// MPE: the same, and the zone's master channel applies on top to every angel in the zone. Member
// channels bend by the MPE note range (48 semitones unless the controller says otherwise over
// RPN 0), the master by the ordinary bend range. Once its key is released the angel detaches from
// its channel, because the controller hands that channel to the next note.

bool ChoirEngine::follows (int a, int ch) const noexcept
{
    const auto& r = rt[(size_t) a];
    if (r.detached)
        return false;
    if (r.channel == ch)
        return true;
    return mpeOn && zones.isMaster (ch) && zones.masterOf (r.channel) == ch;
}

double ChoirEngine::bendSemitones (int ch) const noexcept
{
    const double range = val (p.bendRange);
    const int z = mpeOn ? zones.zoneOf (ch) : -1;
    if (z < 0)
        return chanBend[(size_t) ch] * range;
    const int m = MpeZones::masterChannel (z);
    const int masterRange = zones.masterBendRange (z);
    const double masterBend = chanBend[(size_t) m] * (masterRange >= 0 ? masterRange : range);
    if (ch == m)
        return masterBend;
    const int memberRange = zones.memberBendRange (z);
    return masterBend + chanBend[(size_t) ch] * (memberRange >= 0 ? memberRange : val (p.mpeBendRange));
}

float ChoirEngine::zoneValue (const std::array<float, 17>& v, int ch) const noexcept
{
    const int m = mpeOn ? zones.masterOf (ch) : 0;
    return m > 0 && m != ch ? std::max (v[(size_t) ch], v[(size_t) m]) : v[(size_t) ch];
}

float ChoirEngine::exprGain (int a) const noexcept
{
    const auto& r = rt[(size_t) a];
    if (r.detached)
        return r.frozenExpr;
    const int m = mpeOn ? zones.masterOf (r.channel) : 0;
    return chanExpr[(size_t) r.channel] * (m > 0 && m != r.channel ? chanExpr[(size_t) m] : 1.0f);
}

void ChoirEngine::detach (int a) noexcept
{
    auto& r = rt[(size_t) a];
    if (r.detached)
        return;
    r.frozenExpr = exprGain (a);
    r.detached = true;
}

void ChoirEngine::resetChannel (int ch) noexcept
{
    const auto c = (size_t) ch;
    chanBend[c] = chanMod[c] = chanPress[c] = chanBreath[c] = chanSlide[c] = 0;
    chanExpr[c] = 1;
}

void ChoirEngine::pushBend (int a, int offset) noexcept
{
    auto& r = rt[(size_t) a];
    r.bendSemis = bendSemitones (r.channel);
    AEv e;
    e.type = AEv::Bend;
    e.offset = offset;
    e.value = std::pow (2.0, r.bendSemis / 12.0);
    push (a, e);
}

void ChoirEngine::pushExpression (int a, int offset) noexcept
{
    auto& r = rt[(size_t) a];
    const int ch = r.channel;
    const float pr = std::max ({ zoneValue (chanPress, ch), zoneValue (chanBreath, ch), r.polyPress });
    const float amt = val (p.pressureAmt);
    r.pressure = pr;
    r.wheel = zoneValue (chanMod, ch);
    AEv e;
    e.type = AEv::Expr;
    e.offset = offset;
    e.press = 1.0f + amt * pr * 0.75f;
    e.bright = amt * pr * 0.3f;
    if (softPedal)
    {
        e.press *= 0.82f;
        e.bright -= 0.15f;
    }
    e.vib = mode == Mode::Vowel ? val (p.modVibrato) * r.wheel : 0.0f; // see readParams for the other modes

    // MPE slide: the vowel in Vowel mode (see readParams), the brightness otherwise
    r.slide = mpeOn ? chanSlide[(size_t) ch] : 0.0f;
    const auto target = (SlideTarget) ival (p.slideTarget);
    if (target == SlideTarget::Brightness || (target == SlideTarget::Vowel && mode != Mode::Vowel))
        e.bright += r.slide * val (p.slideAmt) * 0.5f;
    push (a, e);
}

void ChoirEngine::emitAlloc (int offset, int newChannel, int newKey) noexcept
{
    const float s = val (p.velSens);
    for (int i = 0; i < allocEvents.n; ++i)
    {
        const auto& e = allocEvents.e[(size_t) i];
        const int a = e.angel;
        auto& r = rt[(size_t) a];
        const float v = e.velocity;
        const float vel127 = 96.0f + s * (v * 127.0f - 96.0f);
        const float gate = (1.0f - s) + s * (0.35f + 0.85f * v);
        const Touch touch (v, s);

        switch (e.type)
        {
            case AllocEvent::On:
            {
                r.channel = clampv ((int) e.channel, 1, 16);
                r.key = e.key;
                r.pitch = e.pitch;
                r.detached = false;
                r.polyPress = 0;
                pushBend (a, offset);
                pushExpression (a, offset);
                r.slideSmoothed = r.slide; // a new note starts where the finger lands
                AEv ev;
                ev.type = AEv::On;
                ev.offset = offset;
                ev.midi = pitchOf (a, e.pitch);
                ev.velocity = vel127;
                ev.gate = gate;
                ev.level = touch.level;
                ev.treble = touch.treble;
                ev.syllable = nextSyllable (a, offset);
                push (a, ev);
                r.midi = ev.midi;
                r.syllable = ev.syllable;
                r.sounding = true;
                break;
            }
            case AllocEvent::Off:
            {
                AEv ev;
                ev.type = AEv::Off;
                ev.offset = offset;
                ev.midi = r.midi;
                ev.flag = melismaAt (peekNextSyllable (a));
                push (a, ev);
                if (mpeOn)
                    detach (a);
                r.sounding = false;
                r.key = -1;
                break;
            }
            case AllocEvent::Retarget:
            {
                const double to = pitchOf (a, e.pitch);
                const bool chanChanged = e.channel != r.channel;
                const bool wasDetached = r.detached;
                r.channel = clampv ((int) e.channel, 1, 16);
                r.detached = false;
                if (e.key != r.key || chanChanged)
                    r.polyPress = 0;
                if (chanChanged || wasDetached)
                {
                    pushBend (a, offset);
                    pushExpression (a, offset);
                }
                const bool newlyPressed = e.channel == newChannel && e.key == newKey;
                if (e.fresh)
                {
                    // part of the same chord: re-voice instantly instead of an audible slide
                    AEv off;
                    off.type = AEv::Off;
                    off.offset = offset;
                    off.midi = r.midi;
                    push (a, off);
                    AEv ev;
                    ev.type = AEv::On;
                    ev.offset = offset;
                    ev.midi = to;
                    ev.velocity = vel127;
                    ev.gate = gate;
                ev.level = touch.level;
                ev.treble = touch.treble;
                    ev.syllable = r.syllable;
                    push (a, ev);
                }
                else if (mode != Mode::Vowel && newlyPressed)
                {
                    // legato singing: the next syllable, slurred from the sounding note
                    AEv ev;
                    ev.type = AEv::On;
                    ev.offset = offset;
                    ev.midi = to;
                    ev.velocity = vel127;
                    ev.gate = gate;
                ev.level = touch.level;
                ev.treble = touch.treble;
                    ev.syllable = nextSyllable (a, offset);
                    ev.flag = true;
                    push (a, ev);
                    r.syllable = ev.syllable;
                }
                else
                {
                    AEv ev;
                    ev.type = AEv::Retarget;
                    ev.offset = offset;
                    ev.from = r.midi;
                    ev.midi = to;
                    push (a, ev);
                    AEv t; // the angel now sings that key, as hard as it was struck
                    t.type = AEv::Touch;
                    t.offset = offset;
                    t.level = touch.level;
                    t.treble = touch.treble;
                    push (a, t);
                }
                r.midi = to;
                r.pitch = e.pitch;
                r.key = e.key;
                r.sounding = true;
                break;
            }
        }
    }
    allocEvents.clear();
}

void ChoirEngine::readParams (int chunk) noexcept
{
    const int offset = 0;

    // MPE in effect?
    const auto mpeMode = (MpeMode) ival (p.mpe);
    const bool wantMpe = mpeMode == MpeMode::On || (mpeMode == MpeMode::Auto && zones.wasConfigured() && zones.anyZone());
    if (wantMpe != mpeOn)
    {
        mpeOn = wantMpe;
        for (auto& r : rt)
            r.detached = false;
        bendDirty = true;
    }

    // voice mode
    const int m = ival (p.mode);
    if (m != lastMode)
    {
        mode = (Mode) clampv (m, 0, 2);
        AllocEvents dummy;
        silenceAll (dummy);
        if (angels != nullptr)
            for (auto* ang : angels->a)
            {
                tta_angel_all_off (ang, 0);
                tta_angel_set_mode (ang, (int32_t) mode);
            }
        for (auto& r : rt)
        {
            r.sounding = false;
            r.detached = false;
            r.cursor = -1;
        }
        cursor = -1;
        lastMode = m;
    }

    // allocation
    VoiceAllocator::Config cfg;
    cfg.mode = (AllocMode) ival (p.alloc);
    cfg.steal = (StealMode) ival (p.steal);
    cfg.legato = on (p.legato);
    cfg.rangeFold = on (p.rangeFold);
    for (int a = 0; a < kAngels; ++a)
    {
        const auto& pa = p.angels[(size_t) a];
        cfg.angels[(size_t) a] = { on (pa.on), ival (pa.low), ival (pa.high), ival (pa.chan) };
    }
    alloc.setFreshWindow ((int64_t) (val (p.chordWindow) * 0.001 * sr));
    alloc.setConfig (cfg, allocEvents);
    emitAlloc (offset, -1, -1);

    if (angels == nullptr)
        return;

    const float bril = val (p.brilliance);
    if (bril != lastBrilliance)
    {
        lastBrilliance = bril;
        for (auto* ang : angels->a)
            tta_angel_set_post (ang, bril, kDefaultDrive);
    }

    // a new bend range (setting, RPN 0 or MPE switched) re-bends what is sounding
    const float bendRange = val (p.bendRange), mpeBendRange = val (p.mpeBendRange);
    if (bendDirty || bendRange != lastBendRange || mpeBendRange != lastMpeBendRange)
    {
        bendDirty = false;
        lastBendRange = bendRange;
        lastMpeBendRange = mpeBendRange;
        for (int a = 0; a < kAngels; ++a)
            if (! rt[(size_t) a].detached)
                pushBend (a, offset);
    }

    const bool slideVowel = mpeOn && mode == Mode::Vowel && (SlideTarget) ival (p.slideTarget) == SlideTarget::Vowel;
    const float slideAmt = val (p.slideAmt);
    const float slideCoef = 1.0f - (float) std::exp (-chunk / (sr * 0.025));

    const double tuneOffset = ival (p.transpose) + val (p.fineTune) / 100.0 + 12.0 * std::log2 (val (p.a4) / 440.0);
    const float glide = val (p.glide) / 1000.0f, vib = val (p.vibrato), wheelVib = val (p.modVibrato);
    bool anySolo = false;
    for (auto& pa : p.angels)
        anySolo |= on (pa.solo);
    const float width = val (p.width);

    for (int a = 0; a < kAngels; ++a)
    {
        auto& r = rt[(size_t) a];
        const auto& pa = p.angels[(size_t) a];
        double vowel = val (pa.vowel);
        if (slideVowel)
        {
            // the finger's slide moves the vowel (up: towards Ee, down: towards Oo), staying
            // between Oo and Ee unless the angel's own vowel is already outside them
            const float d = r.slide - r.slideSmoothed;
            r.slideSmoothed = std::abs (d) < 1e-3f ? r.slide : r.slideSmoothed + d * slideCoef;
            const double lo = std::min (vowel, 0.2), hi = std::max (vowel, 0.88);
            vowel = clampv (vowel + r.slideSmoothed * slideAmt * 0.5, lo, hi);
        }
        // the wheel deepens the vibrato the lyrics are sung with; speech has none of its own (see renderAngel)
        const double wheel = wheelVib * r.wheel;
        r.waveDepthTarget = mode == Mode::Speak ? wheel : 0.0;
        TtaTune t { vowel, val (pa.breath), val (pa.purity), val (pa.grace), glide, vib + (mode == Mode::Sing ? wheel : 0.0) };
        if (! r.tuneValid || std::memcmp (&t, &r.tune, sizeof (t)) != 0)
        {
            r.tune = t;
            r.tuneValid = true;
            tta_angel_set_tune (angels->a[(size_t) a], &t);
            tta_compute_tune (val (pa.female), val (pa.child), &t, &r.info);
        }

        const double off = tuneOffset + 12.0 * ival (pa.octave) + val (pa.detune) / 100.0;
        const bool moved = ! (off == r.pitchOffset);
        r.pitchOffset = off;
        if (r.sounding && r.pitch >= 0)
        {
            // a new transposition or tuning takes the sounding notes along
            if (moved || std::abs (pitchOf (a, r.pitch) - r.midi) > 1e-4)
            {
                AEv ev;
                ev.type = AEv::Retarget;
                ev.offset = offset;
                ev.from = r.midi;
                ev.midi = pitchOf (a, r.pitch);
                push (a, ev);
                r.midi = ev.midi;
            }
        }

        const bool audible = on (pa.on) && ! on (pa.mute) && (! anySolo || on (pa.solo));
        r.gain.target = audible ? kVoiceBoost[a] * val (pa.vol) * exprGain (a) : 0.0f;
        const float pan = clampv (val (pa.pan) * width, -1.0f, 1.0f);
        const float x = (pan + 1.0f) * 0.5f * juce::MathConstants<float>::halfPi;
        panL[(size_t) a] = std::cos (x);
        panR[(size_t) a] = std::sin (x);
    }

    master.setTargets (val (p.masterVol), val (p.warmth), val (p.silk), on (p.comp), on (p.limiter));
    festive.setGains (val (p.festiveVol), val (p.backingVol));
}

void ChoirEngine::handleMidi (const juce::MidiMessage& msg, int offset) noexcept
{
    const int ch = clampv (msg.getChannel(), 1, 16);
    const int64_t now = clock + offset;
    const int ksBase = ival (p.ksBase);
    const bool ks = on (p.keyswitch) && mode != Mode::Vowel;

    if (msg.isNoteOn())
    {
        const int key = msg.getNoteNumber();
        if (ks && key >= ksBase && key < ksBase + 12)
        {
            applyCursorOp (key - ksBase, 0);
            return;
        }
        if (! tuning.isNoteUsed (key))
            return;
        melodyOn (ch, key, msg.getFloatVelocity(), offset);
    }
    else if (msg.isNoteOff())
    {
        const int key = msg.getNoteNumber();
        if (ks && key >= ksBase && key < ksBase + 12)
            return;
        if (addedUses[(size_t) key] == 0) // else it goes on as a part of the harmony
            keyOff (ch, key, offset);
        dropHarmony (key, offset);
    }
    else if (msg.isPitchWheel())
    {
        // 8192 steps down, 8191 up: full scale reaches the bend range both ways
        const int raw = msg.getPitchWheelValue() - 8192;
        chanBend[(size_t) ch] = (float) raw / (raw < 0 ? 8192.0f : 8191.0f);
        for (int a = 0; a < kAngels; ++a)
            if (follows (a, ch))
                pushBend (a, offset);
    }
    else if (msg.isChannelPressure())
    {
        chanPress[(size_t) ch] = (float) msg.getChannelPressureValue() / 127.0f;
        for (int a = 0; a < kAngels; ++a)
            if (follows (a, ch))
                pushExpression (a, offset);
    }
    else if (msg.isAftertouch())
    {
        for (int a = 0; a < kAngels; ++a)
            if (rt[(size_t) a].channel == ch && rt[(size_t) a].key == msg.getNoteNumber() && ! rt[(size_t) a].detached)
            {
                rt[(size_t) a].polyPress = (float) msg.getAfterTouchValue() / 127.0f;
                pushExpression (a, offset);
            }
    }
    else if (msg.isController())
    {
        const int cc = msg.getControllerNumber();
        const float v = (float) msg.getControllerValue() / 127.0f;

        // RPNs: pitch-bend range (RPN 0) and the MPE Configuration Message (RPN 6)
        MpeZones::Rpn rpn;
        if (zones.controller (ch, cc, msg.getControllerValue(), rpn))
        {
            zones.applyRpn (rpn);
            bendDirty = true;
            return;
        }

        switch (cc)
        {
            case 1: chanMod[(size_t) ch] = v; break;
            case 74: chanSlide[(size_t) ch] = clampv ((msg.getControllerValue() - 64) / 63.0f, -1.0f, 1.0f); break;
            case 2: chanBreath[(size_t) ch] = v; break;
            case 11: chanExpr[(size_t) ch] = v; return;
            case 64:
                alloc.setSustain (v >= 0.5f, now, allocEvents);
                emitAlloc (offset, -1, -1);
                return;
            case 67: softPedal = v >= 0.5f; break;
            case 120:
            {
                AllocEvents dummy;
                silenceAll (dummy);
                for (int a = 0; a < kAngels; ++a)
                {
                    AEv e;
                    e.type = AEv::AllOff;
                    e.offset = offset;
                    e.flag = true;
                    push (a, e);
                    rt[(size_t) a].sounding = false;
                }
                return;
            }
            case 121:
                // reset all controllers: this channel only (a master channel resets its whole zone)
                if (mpeOn && zones.isMaster (ch))
                {
                    for (int c = 1; c <= 16; ++c)
                        if (zones.masterOf (c) == ch)
                            resetChannel (c);
                }
                else
                    resetChannel (ch);
                softPedal = false;
                for (int a = 0; a < kAngels; ++a)
                {
                    if (follows (a, ch))
                    {
                        rt[(size_t) a].polyPress = 0;
                        pushBend (a, offset);
                    }
                    pushExpression (a, offset); // the soft pedal is everyone's
                }
                return;
            case 123:
                silenceAll (allocEvents);
                emitAlloc (offset, -1, -1);
                return;
            default: return;
        }
        for (int a = 0; a < kAngels; ++a)
            if (follows (a, ch) || cc == 67)
                pushExpression (a, offset);
    }
}

void ChoirEngine::renderJob (void* ctx, int index) { static_cast<ChoirEngine*> (ctx)->renderAngel (index, static_cast<ChoirEngine*> (ctx)->renderN); }

void ChoirEngine::renderAngel (int a, int n) noexcept
{
    auto& r = rt[(size_t) a];
    float* buf = r.buf.data();
    auto* ang = angels != nullptr ? angels->a[(size_t) a] : nullptr;
    if (ang == nullptr)
    {
        std::fill (buf, buf + n, 0.0f);
        return;
    }

    const auto started = juce::Time::getHighResolutionTicks();
    int pos = 0;
    // up to a sample of the chunk, with the vibrato of the wheel on speech and the touch of the key
    auto renderTo = [&] (int at) {
        while (pos < at)
        {
            int m = at - pos;
            if (r.waveDepth > 0.01 || r.waveDepthTarget > 0.01)
            {
                m = std::min (m, kVibratoStep);
                r.waveDepth += (r.waveDepthTarget - r.waveDepth) * std::min (1.0, m / (sr * 0.03));
                r.wavePhase += m * (5.4 + 0.17 * a) / sr;
                r.wavePhase -= std::floor (r.wavePhase);
                if (r.waveDepth <= 0.01)
                    r.waveDepth = 0;
                tta_angel_set_bend (ang, r.bendRatio * std::exp2 (r.waveDepth * std::sin (juce::MathConstants<double>::twoPi * r.wavePhase) / 1200.0));
            }
            tta_angel_render (ang, buf + pos, (size_t) m);
            for (int i = pos; i < pos + m; ++i)
            {
                r.trebleState += trebleCoef * (buf[i] - r.trebleState);
                buf[i] = (r.trebleState + (buf[i] - r.trebleState) * r.treble.next()) * r.touch.next();
            }
            pos += m;
        }
    };
    auto setTouch = [&] (const AEv& e) {
        r.touch.target = e.level;
        r.treble.target = e.treble;
        if (tta_angel_is_active (ang) == 0) // nothing sounds: no need to move there gradually
        {
            r.touch.reset (e.level);
            r.treble.reset (e.treble);
        }
    };
    const int ne = nEvents[(size_t) a];
    for (int i = 0; i < ne; ++i)
    {
        const auto& e = events[(size_t) a][(size_t) i];
        renderTo (clampv (e.offset, pos, n));
        switch (e.type)
        {
            case AEv::On:
                setTouch (e);
                tta_angel_note_on (ang, e.midi, e.velocity, e.gate, e.syllable, e.flag ? 1 : 0);
                break;
            case AEv::Touch: setTouch (e); break;
            case AEv::Off: tta_angel_note_off (ang, e.midi, e.flag ? 1 : 0); break;
            case AEv::Retarget: tta_angel_retarget (ang, e.from, e.midi); break;
            case AEv::Bend:
                r.bendRatio = e.value;
                tta_angel_set_bend (ang, e.value);
                break;
            case AEv::Expr: tta_angel_set_expression (ang, e.press, e.bright, e.vib); break;
            case AEv::AllOff: tta_angel_all_off (ang, e.flag ? 1 : 0); break;
        }
    }
    renderTo (n);

    // the web app's channel strip
    for (int i = 0; i < n; ++i)
    {
        float x = r.hp.process (buf[i]);
        x = r.body.process (x);
        x = r.deHarsh.process (x);
        buf[i] = r.lp.process (x) * r.gain.next();
    }
    for (auto* b : { &r.hp, &r.body, &r.deHarsh, &r.lp })
        b->sanitize();

    if (std::abs (r.trebleState) < 1e-20f)
        r.trebleState = 0;

    if (snapshotDue)
    {
        tta_angel_telemetry (ang, &r.tele);
        r.tele.out_rms *= r.touch.target;
        r.tele.level_rms *= r.touch.target;
    }
    r.busy = secondsSince (started);
}

void ChoirEngine::processChunk (float* L, float* R, int n, const HostInfo& host, std::array<juce::AudioBuffer<float>*, kAngels>& aux,
                                int auxOffset) noexcept
{
    renderN = n;
    const auto started = juce::Time::getHighResolutionTicks();
    for (auto& r : rt)
        r.busy = 0;
    pool.run (&ChoirEngine::renderJob, this, kAngels, on (p.multicore));
    poolSeconds += secondsSince (started);
    for (const auto& r : rt)
        jobSeconds += r.busy;

    std::fill (L, L + n, 0.0f);
    std::fill (R, R + n, 0.0f);
    for (int a = 0; a < kAngels; ++a)
    {
        const float* b = rt[(size_t) a].buf.data();
        const float gl = panL[(size_t) a], gr = panR[(size_t) a];
        if (auto* ab = aux[(size_t) a])
        {
            // direct out: a dry copy of this angel on its own bus. It stays in the main mix too,
            // because many hosts enable every bus even when only the main one is routed.
            auto* al = ab->getWritePointer (0, auxOffset);
            auto* ar = ab->getNumChannels() > 1 ? ab->getWritePointer (1, auxOffset) : nullptr;
            for (int i = 0; i < n; ++i)
            {
                al[i] = b[i] * gl;
                if (ar != nullptr)
                    ar[i] = b[i] * gr;
            }
        }
        for (int i = 0; i < n; ++i)
        {
            L[i] += b[i] * gl;
            R[i] += b[i] * gr;
        }
    }

    // ensemble doubler
    const float send = val (p.ensemble);
    if (send > 0.0001f)
    {
        const double iL = juce::MathConstants<double>::twoPi * 0.43 / sr, iR = juce::MathConstants<double>::twoPi * 0.61 / sr;
        for (int i = 0; i < n; ++i)
        {
            const float m = ensLp.process (0.5f * (L[i] + R[i]) * send);
            const float dl = ensL.process (m, (0.015 + 0.0009 * std::sin (ensPhaseL)) * sr);
            const float dr = ensR.process (m, (0.022 + 0.0009 * std::sin (ensPhaseR)) * sr);
            ensPhaseL += iL;
            ensPhaseR += iR;
            L[i] += dl;
            R[i] += dr;
        }
        ensPhaseL = std::fmod (ensPhaseL, juce::MathConstants<double>::twoPi);
        ensPhaseR = std::fmod (ensPhaseR, juce::MathConstants<double>::twoPi);
    }

    // festive miracles and backing, into the cathedral like the web app
    std::fill (festiveBuf.begin(), festiveBuf.begin() + n, 0.0f);
    festive.process (festiveBuf.data(), n, host.bpm, host.ppq);
    for (int i = 0; i < n; ++i)
    {
        L[i] += festiveBuf[(size_t) i];
        R[i] += festiveBuf[(size_t) i];
    }

    reverb.process (L, R, n);
    master.process (L, R, n);
}

void ChoirEngine::updateHarmony (double dt) noexcept
{
    harmonyClock += dt;
    HarmonyInput in;
    bool anySolo = false;
    for (auto& pa : p.angels)
        anySolo |= on (pa.solo);
    std::array<double, kAngels> midis {};
    int nm = 0;
    for (int a = 0; a < kAngels; ++a)
    {
        const auto& r = rt[(size_t) a];
        const auto& pa = p.angels[(size_t) a];
        const bool audible = r.sounding && on (pa.on) && ! on (pa.mute) && (! anySolo || on (pa.solo));
        in.audible[(size_t) a] = audible;
        in.midi[(size_t) a] = r.midi + r.bendSemis;
        in.health[(size_t) a] = r.info.vocal_health;
        in.low[(size_t) a] = ival (pa.low);
        in.high[(size_t) a] = ival (pa.high);
        if (audible)
            midis[(size_t) nm++] = in.midi[(size_t) a];
    }
    lastHarmony = harmony.evaluate (in, dt, harmonyClock);

    const bool fun = (Experience) ival (p.experience) == Experience::Fun;
    if (fun && on (p.harmonyFx) && lastHarmony.triggered)
    {
        festive.celebrate (lastHarmony.detected, lastHarmony.rootPc, lastHarmony.bassPc, midis.data(), nm);
        ++celebrations;
        celebrationHarmony = lastHarmony.detected;
        celebrationRoot = lastHarmony.rootPc;
    }
    // the web app's backing logic: start on a (nearly) locked chord, hold through small wobbles
    if (fun && on (p.backing) && lastHarmony.detected >= 0 && lastHarmony.lockProgress >= 0.85)
    {
        festive.updateBacking (lastHarmony.detected, lastHarmony.rootPc, lastHarmony.bassPc, midis.data(), nm);
        backingGrace = 2.4;
    }
    else if (backingGrace > 0 && lastHarmony.proximity >= 0.68)
        backingGrace = std::max (0.0, backingGrace - dt);
    else
        backingGrace = 0;
    if (! fun || ! on (p.backing) || backingGrace <= 0)
        festive.stopBacking();
}

void ChoirEngine::publishSnapshot() noexcept
{
    bool anySolo = false;
    for (auto& pa : p.angels)
        anySolo |= on (pa.solo);
    for (int a = 0; a < kAngels; ++a)
    {
        auto& s = snap.angels[(size_t) a];
        const auto& r = rt[(size_t) a];
        const auto& pa = p.angels[(size_t) a];
        s.enabled = on (pa.on);
        s.audible = s.enabled && ! on (pa.mute) && (! anySolo || on (pa.solo));
        s.voiced = r.sounding;
        s.key = r.sounding ? r.key : -1;
        s.channel = r.channel;
        s.syllable = r.syllable;
        s.pitch = (float) (r.midi + r.bendSemis);
        s.tele = r.tele;
        s.sleeping = r.tele.sleeping != 0;
        s.level = (float) r.tele.out_rms;
        s.health = (float) r.info.vocal_health;
        s.hint = r.info.hint;
        s.vowelLabel = r.info.vowel_label;
        s.healths[0] = (float) r.info.vowel_health;
        s.healths[1] = (float) r.info.breath_health;
        s.healths[2] = (float) r.info.purity_health;
        s.healths[3] = (float) r.info.grace_health;
        s.vowel = (float) r.tune.vowel;
        s.bend = chanBend[(size_t) r.channel];
        s.slide = r.slide;
        s.wheel = r.wheel;
        s.pressure = r.pressure;
    }
    snap.harmony = lastHarmony;
    snap.celebrations = celebrations;
    snap.celebrationHarmony = celebrationHarmony;
    snap.celebrationRoot = celebrationRoot;
    snap.cursor = cursor;
    snap.next = forcedNext;
    snap.lyricsCount = lyrics != nullptr ? (int) lyrics->count : 0;
    snap.speechLines = speech != nullptr ? (int) speech->lines : 0;
    snap.lyricsGeneration = lyricsGen;
    snap.mode = (int) mode;
    snap.reverbLevel = ival (p.reverbLevel);
    snap.alloc = ival (p.alloc);
    snap.mpe = mpeOn;
    snap.mpeLower = zones.memberCount (MpeZones::kLower);
    snap.mpeUpper = zones.memberCount (MpeZones::kUpper);
    snap.fun = (Experience) ival (p.experience) == Experience::Fun;
    snap.backingActive = festive.backingActive();
    snap.cpuCore = cpuLoad;
    snap.cpu = cpuLoad / (float) std::max (1u, std::thread::hardware_concurrency());
    snap.compGr = master.compReductionDb();
    snap.internalRate = angels != nullptr ? angels->internalRate : 0;
    snapshot.store (snap);
    snap.peakL = snap.peakR = 0;
}

void ChoirEngine::process (juce::AudioBuffer<float>& out, const juce::MidiBuffer& midi, const HostInfo& host,
                           std::array<juce::AudioBuffer<float>*, kAngels> aux) noexcept
{
    const auto t0 = juce::Time::getHighResolutionTicks();
    const int total = out.getNumSamples();
    poolSeconds = jobSeconds = 0;
    tuning.update();
    drainCommands();

    for (auto* ab : aux)
        if (ab != nullptr)
            ab->clear();

    auto it = midi.cbegin();
    const auto end = midi.cend();
    HostInfo h = host;
    for (int start = 0; start < total; start += maxBlock)
    {
        const int n = std::min (maxBlock, total - start);
        for (auto& c : nEvents)
            c = 0;

        readParams (n);

        // the words go where the song is
        auto goTo = [this] (int item) {
            if (item >= 0)
                applyCursorOp (99, item);
        };
        goTo (songFollower.begin (mode == Mode::Sing && lyrics != nullptr ? &lyrics->cues : mode == Mode::Speak && speech != nullptr ? &speech->cues : nullptr, h.song, n));
        for (; it != end; ++it)
        {
            const auto md = *it;
            if (md.samplePosition >= start + n)
                break;
            const int offset = std::max (0, md.samplePosition - start);
            const auto msg = md.getMessage();
            goTo (songFollower.at (offset, msg.isNoteOn()));
            handleMidi (msg, offset);
        }
        goTo (songFollower.at (n - 1, false));

        // reverb follows its parameters and, in Fun mode, the harmony bloom
        const bool fun = (Experience) ival (p.experience) == Experience::Fun;
        const float bloom = fun && on (p.bloom) ? (float) lastHarmony.proximity : 0.0f;
        reverb.setTargets (ival (p.reverbLevel), val (p.reverbMix), val (p.shimmer), bloom);

        snapshotCountdown -= n;
        snapshotDue = snapshotCountdown <= 0;

        float* L = mix.getWritePointer (0);
        float* R = mix.getWritePointer (1);
        processChunk (L, R, n, h, aux, start);

        out.copyFrom (0, start, L, n);
        if (out.getNumChannels() > 1)
            out.copyFrom (1, start, R, n);
        for (int i = 0; i < n; ++i)
        {
            snap.peakL = std::max (snap.peakL, std::abs (L[i]));
            snap.peakR = std::max (snap.peakR, std::abs (R[i]));
        }

        if (snapshotDue)
        {
            const double interval = sr / 30.0;
            updateHarmony ((interval - snapshotCountdown) / sr);
            snapshotCountdown += (int) interval;
            if (snapshotCountdown <= 0)
                snapshotCountdown = (int) interval;
            publishSnapshot();
            snapshotDue = false;
        }

        clock += n;
        if (h.ppq >= 0 && h.bpm > 0)
            h.ppq += n / sr * h.bpm / 60.0;
        h.song.bars += n * h.song.barsPerSample;
    }

    for (int c = 2; c < out.getNumChannels(); ++c)
        out.clear (c, 0, total);

    // the time spent computing on every core; waiting for another core to finish is not work
    const double busy = std::max (0.0, secondsSince (t0) - poolSeconds) + jobSeconds;
    if (total == 0)
        return;
    const float load = (float) (busy / (total / sr));
    cpuLoad += (load - cpuLoad) * std::min (1.0f, (float) (total / (sr * 0.3)));
}
} // namespace tta
