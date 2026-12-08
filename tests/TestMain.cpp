// Unit tests for the real-time logic that has no audio dependency: voice allocation and harmony detection.
#include <cstdio>
#include <set>
#include <string>

#include "engine/HarmonyDetector.h"
#include "engine/MpeZones.h"
#include "engine/VoiceAllocator.h"

using namespace tta;

static int failures = 0, checks = 0;
#define CHECK(cond)                                                                \
    do                                                                             \
    {                                                                              \
        ++checks;                                                                  \
        if (! (cond))                                                              \
        {                                                                          \
            ++failures;                                                            \
            std::printf ("  FAILED %s:%d  %s\n", __FILE__, __LINE__, #cond);       \
        }                                                                          \
    } while (0)

static VoiceAllocator::Config config (AllocMode m, StealMode s = StealMode::Oldest)
{
    VoiceAllocator::Config c;
    c.mode = m;
    c.steal = s;
    c.legato = true;
    for (auto& a : c.angels)
        a = { true, 0, 127, 0 };
    return c;
}

static int angelOf (const VoiceAllocator& va, int key)
{
    for (int a = 0; a < kAngels; ++a)
        if (va.voice (a).key == key)
            return a;
    return -1;
}

static void testChoirOrder()
{
    std::printf ("choir order\n");
    VoiceAllocator va;
    AllocEvents ev;
    va.setConfig (config (AllocMode::ChoirOrder), ev);
    va.setFreshWindow (0);
    ev.clear();
    va.noteOn (1, 60, 0.8f, 0, ev);
    CHECK (angelOf (va, 60) == 0); // a single note: always angel 1
    va.noteOn (1, 67, 0.8f, 1000, ev);
    va.noteOn (1, 64, 0.8f, 2000, ev);
    va.noteOn (1, 72, 0.8f, 3000, ev);
    // sorted: lowest key on angel 1, highest on angel 4
    CHECK (angelOf (va, 60) == 0);
    CHECK (angelOf (va, 64) == 1);
    CHECK (angelOf (va, 67) == 2);
    CHECK (angelOf (va, 72) == 3);
    ev.clear();
    va.noteOff (1, 60, 4000, ev);
    CHECK (angelOf (va, 60) == -1);
    // releasing never moves the others: one Off, no slides while a chord is lifted
    CHECK (ev.n == 1 && ev.e[0].type == AllocEvent::Off);
    CHECK (angelOf (va, 64) == 1 && angelOf (va, 67) == 2 && angelOf (va, 72) == 3);
    // the next note puts the choir back in order
    va.noteOn (1, 76, 0.8f, 5000, ev);
    CHECK (angelOf (va, 64) == 0 && angelOf (va, 76) == 3);
    // five keys on four angels: releasing a sung key brings the waiting one back
    va.noteOn (1, 48, 0.8f, 6000, ev);
    CHECK (angelOf (va, 67) == -1 || angelOf (va, 72) == -1 || angelOf (va, 64) == -1);
    va.noteOff (1, 48, 7000, ev);
    for (int key : { 64, 67, 72, 76 })
        CHECK (angelOf (va, key) >= 0);
    va.allNotesOff (ev);
    for (int a = 0; a < kAngels; ++a)
        CHECK (va.voice (a).key == -1);
}

static void testRoundRobin()
{
    std::printf ("round robin\n");
    VoiceAllocator va;
    AllocEvents ev;
    va.setConfig (config (AllocMode::RoundRobin), ev);
    std::set<int> used;
    for (int i = 0; i < kAngels; ++i)
    {
        ev.clear();
        va.noteOn (1, 60 + i, 0.8f, i * 100000, ev);
        used.insert (angelOf (va, 60 + i));
        va.noteOff (1, 60 + i, i * 100000 + 10, ev);
    }
    CHECK (used.size() == (size_t) kAngels); // every angel took a turn
}

static void testSequentialAndSteal()
{
    std::printf ("sequential + stealing\n");
    VoiceAllocator va;
    AllocEvents ev;
    va.setConfig (config (AllocMode::Sequential, StealMode::Oldest), ev);
    for (int i = 0; i < kAngels; ++i)
        va.noteOn (1, 50 + i, 0.8f, i * 100000, ev);
    for (int i = 0; i < kAngels; ++i)
        CHECK (angelOf (va, 50 + i) == i);
    ev.clear();
    va.noteOn (1, 80, 0.8f, 10'000'000, ev); // fifth note steals the oldest (angel 1)
    CHECK (angelOf (va, 80) == 0);
    CHECK (angelOf (va, 50) == -1);

    VoiceAllocator none;
    none.setConfig (config (AllocMode::Sequential, StealMode::None), ev);
    for (int i = 0; i < kAngels; ++i)
        none.noteOn (1, 50 + i, 0.8f, i * 100000, ev);
    none.noteOn (1, 80, 0.8f, 10'000'000, ev);
    CHECK (angelOf (none, 80) == -1); // no stealing: the extra note is ignored
}

static void testUnison()
{
    std::printf ("unison\n");
    VoiceAllocator va;
    AllocEvents ev;
    va.setConfig (config (AllocMode::Unison), ev);
    va.noteOn (1, 62, 0.8f, 0, ev);
    for (int a = 0; a < kAngels; ++a)
        CHECK (va.voice (a).key == 62);
}

static void testMidiChannel()
{
    std::printf ("midi channel\n");
    VoiceAllocator va;
    AllocEvents ev;
    auto c = config (AllocMode::MidiChannel);
    for (int a = 0; a < kAngels; ++a)
        c.angels[(size_t) a].channel = a + 1;
    va.setConfig (c, ev);
    va.noteOn (3, 70, 0.8f, 0, ev);
    CHECK (angelOf (va, 70) == 2);
    va.noteOn (9, 71, 0.8f, 0, ev);
    CHECK (angelOf (va, 71) == -1); // nobody listens on channel 9
}

static void testRangeFold()
{
    std::printf ("range fold\n");
    VoiceAllocator va;
    AllocEvents ev;
    auto c = config (AllocMode::Unison);
    c.rangeFold = true;
    for (auto& a : c.angels)
        a.low = 48, a.high = 72;
    va.setConfig (c, ev);
    va.noteOn (1, 90, 0.8f, 0, ev);
    for (int a = 0; a < kAngels; ++a)
        CHECK (va.voice (a).pitch >= 48 && va.voice (a).pitch <= 72 && (va.voice (a).pitch % 12) == (90 % 12));
}

static void testSustain()
{
    std::printf ("sustain\n");
    VoiceAllocator va;
    AllocEvents ev;
    va.setConfig (config (AllocMode::ChoirOrder), ev);
    va.setSustain (true, 0, ev);
    va.noteOn (1, 60, 0.8f, 0, ev);
    va.noteOff (1, 60, 100, ev);
    CHECK (angelOf (va, 60) == 0); // held by the pedal
    ev.clear();
    va.setSustain (false, 200, ev);
    CHECK (angelOf (va, 60) == -1);
}

static HarmonyInput chord (std::initializer_list<double> notes)
{
    HarmonyInput in;
    int i = 0;
    for (auto n : notes)
    {
        in.midi[(size_t) i] = n;
        in.health[(size_t) i] = 1.0;
        in.audible[(size_t) i] = true;
        in.low[(size_t) i] = 36;
        in.high[(size_t) i] = 84;
        ++i;
    }
    return in;
}

static void testHarmony()
{
    std::printf ("harmony detection\n");
    const auto& defs = harmonyDefs();
    auto run = [] (const HarmonyInput& in, double seconds) {
        HarmonyDetector d;
        HarmonyResult r;
        for (double t = 0; t < seconds; t += 1.0 / 30.0)
            r = d.evaluate (in, 1.0 / 30.0, t);
        return r;
    };
    auto r = run (chord ({ 60, 64, 67, 72 }), 3.0);
    CHECK (r.detected >= 0 && std::string (defs[(size_t) r.detected].id) == "major");
    CHECK (r.rootPc == 0);

    r = run (chord ({ 57, 60, 64, 69 }), 3.0);
    CHECK (r.detected >= 0 && std::string (defs[(size_t) r.detected].id) == "minor");
    CHECK (r.rootPc == 9);

    r = run (chord ({ 55, 59, 62, 65 }), 3.0);
    CHECK (r.detected >= 0 && std::string (defs[(size_t) r.detected].id) == "dominant7");

    // badly out of tune: not detected as a clean harmony
    r = run (chord ({ 60, 64.45, 67, 72 }), 3.0);
    CHECK (! r.cleanPitch);

    // a sick choir does not trigger a miracle
    auto sick = chord ({ 60, 64, 67, 72 });
    for (auto& h : sick.health)
        h = 0.2;
    r = run (sick, 3.0);
    CHECK (! r.healthy);
    CHECK (std::string (noteName (7)) == "G");
}

static bool sendRpn (MpeZones& z, int ch, int number, int value)
{
    MpeZones::Rpn r;
    z.controller (ch, 101, number >> 7, r);
    z.controller (ch, 100, number & 127, r);
    if (! z.controller (ch, 6, value, r))
        return false;
    z.applyRpn (r);
    return true;
}

static void testMpeZones()
{
    std::printf ("mpe zones\n");
    MpeZones z;
    // default: lower zone, every channel
    CHECK (! z.wasConfigured());
    CHECK (z.isMaster (1));
    CHECK (z.isMember (2) && z.isMember (16));
    CHECK (z.masterOf (9) == 1);
    CHECK (z.memberBendRange (MpeZones::kLower) == -1);

    // RPN 0 on a member channel sets the zone's note range, on the master the master range
    CHECK (sendRpn (z, 3, 0, 24));
    CHECK (z.memberBendRange (MpeZones::kLower) == 24);
    CHECK (sendRpn (z, 1, 0, 12));
    CHECK (z.masterBendRange (MpeZones::kLower) == 12);

    // NRPN data is not an RPN
    MpeZones::Rpn r;
    z.controller (2, 99, 0, r);
    z.controller (2, 98, 0, r);
    CHECK (! z.controller (2, 6, 40, r));

    // MCM: lower zone of 7, then an upper zone of 7; bend ranges reset
    CHECK (sendRpn (z, 1, 6, 7));
    CHECK (z.wasConfigured());
    CHECK (z.memberBendRange (MpeZones::kLower) == -1);
    CHECK (z.isMember (8) && ! z.isMember (9));
    CHECK (z.zoneOf (12) == -1);
    CHECK (sendRpn (z, 16, 6, 7));
    CHECK (z.isMaster (16) && z.isMember (9) && z.isMember (15));
    CHECK (z.masterOf (9) == 16 && z.masterOf (8) == 1);

    // an upper zone that overlaps shrinks the lower one
    CHECK (sendRpn (z, 16, 6, 10));
    CHECK (z.memberCount (MpeZones::kLower) == 4);
    CHECK (z.masterOf (6) == 16 && z.masterOf (5) == 1);

    // zone off
    CHECK (sendRpn (z, 1, 6, 0));
    CHECK (z.zoneOf (2) == -1 && z.memberCount (MpeZones::kUpper) == 10);
    CHECK (sendRpn (z, 16, 6, 0));
    CHECK (! z.anyZone());
}

int main()
{
    testChoirOrder();
    testRoundRobin();
    testSequentialAndSteal();
    testUnison();
    testMidiChannel();
    testRangeFold();
    testSustain();
    testHarmony();
    testMpeZones();
    std::printf ("\n%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
