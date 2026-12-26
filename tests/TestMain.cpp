// Unit tests for the real-time logic that has no audio dependency: voice allocation and harmony detection.
#include <array>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>

#include "engine/HarmonyDetector.h"
#include "engine/Harmonizer.h"
#include "engine/MpeZones.h"
#include "engine/Phonetics.h"
#include "engine/SongFollower.h"
#include "engine/VoiceAllocator.h"
#include "engine/WorkerPool.h"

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

static std::string sounds (const char* text, phonetics::Tongue tongue)
{
    std::string all;
    for (const auto& p : phonetics::transcribe (text, tongue).pieces)
        all += (all.empty() ? "" : " ") + p.ipa;
    return all;
}

static void testLanguages()
{
    std::printf ("languages\n");
    using T = phonetics::Tongue;
    struct Word { T tongue; const char* text; const char* ipa; };
    static const Word words[] = {
        { T::Latin, "Gloria in excelsis Deo", "glɔ ɾi a in ɛk ʃɛl sis dɛ ɔ" },
        { T::Latin, "Glo-ri-a in ex-cel-sis De-o", "glɔ ɾi a in ɛk ʃɛl sis dɛ ɔ" },
        { T::Latin, "Agnus Dei qui tollis peccata", "a ɲus dɛ i kwi tɔl lis pɛk ka ta" },
        { T::Latin, "A-gnus Ag-nus", "a ɲus a ɲus" },
        { T::Latin, "caelum cæli coeli", "tʃɛ lum tʃɛ li tʃɛ li" },
        { T::Latin, "gratia sanctus hosanna", "gra tsi a saŋk tus ɔ zan na" },
        { T::Latin, "alleluia Iesu cuius", "al lɛ lu ja jɛ zu ku jus" },
        { T::Latin, "al-le-lu-i-a", "al lɛ lu i a" },
        { T::Latin, "Kyrie eleison", "ki ɾi ɛ ɛ lɛ i zɔn" },
        { T::Latin, "laudamus sanguis mihi ecce", "laʊ da mus saŋ gwis mi ki ɛt tʃɛ" },
        { T::Latin, "Israël poeta", "i sra ɛl pɔ ɛ ta" },
        { T::Italian, "che bella gioia", "ke bel la dʒo ja" },
        { T::Italian, "gli figlio cielo acqua", "ʎi fi ʎo tʃe lo ak kwa" },
        { T::Italian, "mio Maria gloria guerra", "mi o ma ɾi a glo ɾja gwer ra" },
        { T::Italian, "pizza casa sbaglio voi", "pit tsa ka za zba ʎo vɔɪ" },
        { T::Italian, "più ogni lascia questo", "pju o ɲi la ʃa kwe sto" },
        { T::Italian, "l'amore glo-ri-a", "la mo ɾe glo ɾi a" },
        { T::Spanish, "noche de paz", "no tʃe de pas" },
        { T::Spanish, "niño guitarra llora cielo", "ni ɲo gi ta ra ʝo ɾa sje lo" },
        { T::Spanish, "María rey y Dios agua", "ma ɾi a reɪ i djos a ɣwa" },
        { T::Spanish, "corazón gente hijo ángel", "ko ɾa son xen te i xo aŋ xel" },
        { T::Spanish, "bueno abuela todos muy", "bwe no a βwe la to ðos muj" },
        { T::German, "Stille Nacht heilige Nacht", "ʃtɪ lə naxt haɪ lɪ gə naxt" },
        { T::German, "Stil-le Kin-der En-gel", "ʃtɪl lə kɪn dɐ ɛŋ əl" },
        { T::German, "heilig Rose Liebe schön", "haɪ lɪç ʁo zə li bə ʃøn" },
        { T::German, "Engel und ich euch auch", "ɛŋ əl ʊnt ɪç ɔɪç aʊx" },
        { T::German, "Christ singen Welt Vater über", "kʁɪst zɪŋ ən vɛlt fa tɐ y bɐ" },
        { T::German, "groß Tag süßer Weihnacht", "gʁos tak zy sɐ vaɪ naxt" },
        { T::German, "Freude Frieden Bäume Marien", "fʁɔɪ də fʁi dən bɔɪ mə ma ʁi ən" },
        { T::German, "gehen geboren der Herz Kind", "ge ən gə bo ʁən deʁ hɛʁts kɪnt" },
        { T::German, "Himmel Quelle zwölf jung", "hɪ məl kvɛ lə tsvœlf jʊŋ" },
    };
    for (const auto& w : words)
    {
        const auto got = sounds (w.text, w.tongue);
        CHECK (got == w.ipa);
        if (got != w.ipa)
            std::printf ("     \"%s\": %s, expected %s\n", w.text, got.c_str(), w.ipa);
    }

    // where each syllable is, what passes through untouched, and lines
    const std::string text = "Sanctus - ~ /lu/\nDe-o, mm!";
    const auto t = phonetics::transcribe (text, T::Latin);
    CHECK (t.pieces.size() == 8);
    CHECK (t.text == "/saŋk/ /tus/ - ~ /lu/ \n/dɛ/ /ɔ/ mm! ");
    if (t.pieces.size() == 8)
    {
        CHECK (t.pieces[0].text == "Sanc" && t.pieces[1].text == "tus" && t.pieces[5].text == "De" && t.pieces[6].text == "o");
        CHECK (! t.pieces[0].wordEnd && t.pieces[1].wordEnd);
        for (const auto& p : t.pieces)
            CHECK (text.substr (p.start, p.end - p.start) == p.text && t.text.compare (p.outStart, 1, p.ipa.empty() ? p.text.substr (0, 1) : "/") == 0);
    }

    // whatever the text, every syllable has one vowel, in letters the core knows, and nothing crashes
    uint32_t seed = 7;
    auto next = [&seed] (uint32_t n) { return (seed = seed * 1664525u + 1013904223u) / 65536u % n; };
    static const char* letters[] = { "a", "e", "i", "o", "u", "y", "b", "c", "d", "f", "g", "h", "j", "k", "l", "m", "n", "p", "q", "r", "s", "t", "u", "v", "w", "x",
                                     "z", "ß", "ñ", "ä", "ö", "ü", "é", "í", "ù", "œ", "Æ", "-", "'", " ", "\n", "i", "e", "a", "\xff", "ē", "漢" };
    static const char* known[] = { "aɪ", "aʊ", "ɔɪ", "eɪ", "oʊ", "ts", "dz", "tʃ", "dʒ", "pf", "a", "e", "i", "o", "u", "y", "ø", "œ", "ɛ", "ɔ", "ə", "ɐ", "ɪ", "ʊ",
                                   "p", "b", "t", "d", "k", "g", "m", "n", "ɲ", "ŋ", "f", "v", "ð", "s", "z", "ʃ", "ç", "ʝ", "x", "ɣ", "ʁ", "h", "w", "j", "l", "ʎ", "ɾ", "r", "β" };
    bool good = true;
    for (int round = 0; round < 40000; ++round)
    {
        std::string s;
        for (uint32_t i = 0, n = 1 + next (14); i < n; ++i)
            s += letters[next (std::size (letters))];
        const auto r = phonetics::transcribe (s, (T) next (4));
        uint32_t last = 0;
        for (const auto& p : r.pieces)
        {
            good &= p.start >= last && p.end > p.start && p.end <= s.size();
            last = p.start;
            if (p.ipa.empty())
                continue;
            size_t at = 0;
            int vowels = 0;
            while (at < p.ipa.size())
            {
                size_t k = 0;
                while (k < std::size (known) && p.ipa.compare (at, std::strlen (known[k]), known[k]) != 0)
                    ++k;
                if (k == std::size (known))
                    break;
                vowels += k < 5 || (k >= 10 && k < 24) ? 1 : 0;
                at += std::strlen (known[k]);
            }
            if (at < p.ipa.size() || vowels != 1)
            {
                if (good)
                    std::printf ("     %s -> /%s/ has %d vowels\n", s.c_str(), p.ipa.c_str(), vowels);
                good = false;
            }
        }
    }
    CHECK (good);
}

static void testCues()
{
    std::printf ("words in time with the song\n");
    std::string text = "[1] Glo-ri-a\n[3.2]De-o [x] [0] [4.1.3] A-men [12";
    const auto before = text.size();
    auto cues = extractCues (text);
    CHECK (text.size() == before && text.find ("[1]") == std::string::npos && text.find ("[x] [0]") != std::string::npos && text.find ("[12") != std::string::npos);
    CHECK (cues.size() == 3);
    CHECK (cues[1].bar == 3 && cues[1].beat == 2 && cues[1].sixteenth == 1 && cues[2].sixteenth == 3);

    cues = { { 9, 1, 1, 30 }, { 1, 1, 1, 0 }, { 5, 3, 1, 10 } };
    sortCues (cues);
    SongFollower f;
    f.setSampleRate (48000);
    SongPosition p;
    p.barsPerSample = 1.0 / 96000.0; // 120 bpm, 4/4
    const std::vector<SongCue> none;
    CHECK (f.begin (&cues, p, 480) == -1); // stopped
    p.playing = true;
    CHECK (f.begin (&none, p, 480) == -1);
    CHECK (f.begin (&cues, p, 480) == 0); // the song starts
    CHECK (f.at (479, false) == -1);

    // played through in blocks: each cue once, at its sample
    int fired = 0;
    bool exact = true;
    for (int block = 1; block < 1000; ++block)
    {
        p.bars = block * 480 / 96000.0;
        exact &= f.begin (&cues, p, 480) == -1;
        for (int s = 0; s < 480; ++s)
            if (const int item = f.at (s, false); item >= 0)
            {
                ++fired;
                const int sample = block * 480 + s;
                exact &= (item == 10 && std::abs (sample - (4 * 96000 + 48000)) <= 1) || (item == 30 && std::abs (sample - 8 * 96000) <= 1);
            }
    }
    CHECK (exact && fired == 1); // bar 9 is still ahead

    // starting in the middle, jumping back, and a note a hair before its bar
    p.bars = 6.25;
    CHECK (f.begin (&cues, p, 480) == 10);
    p.bars = 0.5;
    CHECK (f.begin (&cues, p, 480) == 0);
    p.bars = 8 - 0.05;
    CHECK (f.begin (&cues, p, 4800) == 10);
    CHECK (f.at (0, true) == -1);    // 100 ms early: still the old line
    CHECK (f.at (2400, true) == 30); // 50 ms early: the new one
    CHECK (f.at (4799, false) == -1); // and not a second time

    // 6/8: beat 4 is the middle of the bar
    std::vector<SongCue> six { { 2, 4, 1, 5 } };
    p.beatsPerBar = 6;
    p.sixteenthsPerBar = 12;
    p.bars = 1.4;
    CHECK (f.begin (&six, p, 4800) == 0);
    CHECK (f.at (9599, false) == -1 && f.at (9601, false) == 5);
}

static void testHarmonizer()
{
    std::printf ("auto harmony\n");
    using H = HarmonyStyle;
    auto parts = [] (int melody, H style, int key = 0, int scale = 0) {
        std::array<int, Harmonizer::kParts> out {};
        const int n = Harmonizer::parts (melody, { style, key, scale }, out);
        return std::vector<int> (out.begin(), out.begin() + n);
    };
    using V = std::vector<int>;
    CHECK (parts (72, H::Off).empty());
    CHECK (parts (72, H::Octave) == V { 60 });
    CHECK (parts (72, H::Thirds) == V { 69 } && parts (71, H::Thirds) == V { 67 } && parts (72, H::Thirds, 0, 1) == V { 68 });
    CHECK (parts (72, H::Sixths) == V { 64 });
    CHECK (parts (67, H::Organum, 0) == (V { 62, 55 }));
    CHECK (parts (79, H::Close) == (V { 76, 72 }));
    CHECK (parts (74, H::Thirds, 2) == V { 71 }); // D major: B
    CHECK (parts (72, H::Hymn) == (V { 67, 64, 48 }));  // C E G C
    CHECK (parts (71, H::Hymn) == (V { 67, 62, 55 }));  // B over G major
    CHECK (parts (77, H::Hymn) == (V { 72, 69, 53 }));  // F major
    CHECK (parts (71, H::Hymn, 9, 2) == (V { 68, 64, 52 })); // A minor: E major with its G sharp

    bool good = true;
    for (int style = 1; style <= 6; ++style)
        for (int key = 0; key < 12; ++key)
            for (int scale = 0; scale < 5; ++scale)
                for (int m = 0; m < 128; ++m)
                {
                    const auto n = parts (m, (H) style, key, scale);
                    for (size_t i = 0; i < n.size(); ++i)
                        good &= n[i] >= 0 && n[i] < m && (i == 0 || n[i] < n[i - 1]);
                    good &= m < 48 || n.size() == (size_t) (style == 6 ? 3 : style >= 4 ? 2 : 1);
                }
    CHECK (good); // in range, below the melody, in order, no part missing
}

// Blocks that follow each other faster than the helpers wake: every job runs once, and the wake-ups don't pile up
static void testWorkerPool()
{
    std::printf ("worker pool\n");
    constexpr int kRuns = 100000, kJobs = 4;
    std::array<std::atomic<int>, kJobs> ran {};
    int most = 0;
    {
        WorkerPool pool (3);
        for (int i = 0; i < kRuns; ++i)
        {
            pool.run ([] (void* c, int job) { (*static_cast<decltype (ran)*> (c))[(size_t) job].fetch_add (1); }, &ran, kJobs, true);
            most = std::max (most, pool.pendingWakes());
        }
        CHECK (most <= pool.helperCount());
    }
    for (auto& r : ran)
        CHECK (r.load() == kRuns);
}

int main()
{
    std::setvbuf (stdout, nullptr, _IONBF, 0); // if it crashes, what it said is not lost
    testWorkerPool();
    testChoirOrder();
    testRoundRobin();
    testSequentialAndSteal();
    testUnison();
    testMidiChannel();
    testRangeFold();
    testSustain();
    testHarmony();
    testMpeZones();
    testLanguages();
    testCues();
    testHarmonizer();
    std::printf ("\n%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
