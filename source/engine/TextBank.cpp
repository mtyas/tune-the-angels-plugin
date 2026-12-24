#include "TextBank.h"
#include "BinaryData.h"
#include "Phonetics.h"
#include <mutex>
#include <optional>

namespace tta
{
juce::String TextDefaults::lyrics()
{
    return "Glo - - - - - - - ri-a in ex-cel-sis De-o\n"
           "Al-le-lu-ia, al-le-lu-ia\n"
           "No-el, no-el, no-el, no-el\n"
           "Peace on earth and mer-cy mild\n"
           "A - - men";
}

juce::String TextDefaults::speech()
{
    return "Hark! The herald angels sing.\n"
           "Glory to the newborn king.\n"
           "Peace on earth, and mercy mild.\n"
           "Joyful, all ye nations, rise!";
}

const juce::StringArray& languageNames()
{
    static const juce::StringArray s { "Auto", "English", "French", "Turkish", "Finnish", "Latin (church)", "Italian", "German", "Spanish" };
    return s;
}

namespace
{
    /** The languages after Finnish are read here; the core gets them as /ipa/. */
    std::optional<phonetics::Tongue> tongueOf (int lang)
    {
        using T = phonetics::Tongue;
        static constexpr T tongues[] = { T::Latin, T::Italian, T::German, T::Spanish };
        const int i = lang - (TTA_LANG_FINNISH + 1);
        return i >= 0 && i < 4 ? std::optional<T> (tongues[i]) : std::nullopt;
    }

    std::atomic<int> dictState { 0 }; // 0 idle, 1 loading, 2 ready

    class DictLoader : public juce::Thread
    {
    public:
        DictLoader() : juce::Thread ("TTA dictionary") {}
        void run() override
        {
            juce::MemoryInputStream raw (TtaData::cmudict_txt_gz, (size_t) TtaData::cmudict_txt_gzSize, false);
            juce::GZIPDecompressorInputStream gz (&raw, false, juce::GZIPDecompressorInputStream::gzipFormat);
            juce::MemoryOutputStream text (1 << 22);
            char buf[1 << 16];
            for (;;)
            {
                if (threadShouldExit())
                    return; // dictState stays "loading"; release() resets it
                const int n = gz.read (buf, (int) sizeof (buf));
                if (n <= 0)
                    break;
                text.write (buf, (size_t) n);
            }
            if (threadShouldExit())
                return;
            tta_load_cmudict (static_cast<const char*> (text.getData()), text.getDataSize());
            dictState = 2;
        }
    };

    std::mutex dictLock;
    int dictUsers = 0;
    std::unique_ptr<DictLoader> dictLoader;
} // namespace

void Dictionary::retain()
{
    const std::lock_guard<std::mutex> lock (dictLock);
    ++dictUsers;
    if (dictState.load() != 0)
        return;
    if (tta_cmudict_loaded() != 0)
    {
        dictState = 2;
        return;
    }
    dictState = 1;
    dictLoader = std::make_unique<DictLoader>();
    dictLoader->startThread (juce::Thread::Priority::low);
}

void Dictionary::release()
{
    std::unique_ptr<DictLoader> old;
    {
        const std::lock_guard<std::mutex> lock (dictLock);
        if (--dictUsers > 0)
            return;
        old = std::move (dictLoader);
    }
    if (old != nullptr)
    {
        old->stopThread (5000);
        old.reset();
        const std::lock_guard<std::mutex> lock (dictLock);
        if (dictState.load() != 2)
            dictState = 0; // interrupted: the next engine starts again
    }
}

bool Dictionary::ready() { return dictState.load() == 2; }

std::unique_ptr<LyricsPack> buildLyrics (const juce::String& text, int lang, std::vector<SyllableView>* view)
{
    auto p = std::make_unique<LyricsPack>();
    auto utf8 = text.toStdString();
    p->cues = extractCues (utf8);

    phonetics::Transcription sung;
    const auto tongue = tongueOf (lang);
    if (tongue)
    {
        sung = phonetics::transcribe (utf8, *tongue);
        p->lyrics = tta_lyrics_new (sung.text.data(), sung.text.size(), TTA_LANG_ENGLISH);
    }
    else
        p->lyrics = tta_lyrics_new (utf8.data(), utf8.size(), lang);
    if (p->lyrics == nullptr)
        return p;
    p->count = tta_lyrics_count (p->lyrics);
    p->melisma.resize (p->count);
    if (view != nullptr)
        view->clear();
    std::vector<uint32_t> starts (p->count); // of each syllable, in the user's text
    size_t piece = 0;
    for (uint32_t i = 0; i < p->count; ++i)
    {
        TtaSyllableInfo info {};
        tta_lyrics_syllable (p->lyrics, i, &info);
        p->melisma[i] = info.melisma != 0 ? 1 : 0;
        starts[i] = info.start;
        if (tongue)
        {
            // back from the transcription to what the user wrote
            while (piece + 1 < sung.pieces.size() && sung.pieces[piece + 1].outStart <= info.start)
                ++piece;
            if (piece < sung.pieces.size())
            {
                const auto& s = sung.pieces[piece];
                starts[i] = s.start;
                if (view != nullptr)
                    view->push_back ({ (int) info.line, (int) s.start, (int) s.end, info.melisma != 0, s.wordEnd, juce::String::fromUTF8 (s.text.c_str()),
                                       juce::String::fromUTF8 (s.ipa.c_str()) });
                continue;
            }
        }
        if (view != nullptr)
            view->push_back ({ (int) info.line, (int) info.start, (int) info.end, info.melisma != 0, info.word_end != 0,
                               juce::String::fromUTF8 (info.text), juce::String::fromUTF8 (info.ipa) });
    }
    const auto lines = tta_lyrics_line_count (p->lyrics);
    for (uint32_t l = 0; l < lines; ++l)
        p->lineStarts.push_back (tta_lyrics_line_start (p->lyrics, l));
    if (p->lineStarts.empty())
        p->lineStarts.push_back (0);
    for (auto& c : p->cues)
        c.item = (int) (std::lower_bound (starts.begin(), starts.end(), c.byte) - starts.begin());
    // a cue with no words after it has nothing to go to
    p->cues.erase (std::remove_if (p->cues.begin(), p->cues.end(), [&p] (const SongCue& c) { return c.item >= (int) p->count; }), p->cues.end());
    sortCues (p->cues);
    return p;
}

std::unique_ptr<SpeechPack> buildSpeech (const juce::String& text, int lang, double rate, const std::array<float, kAngels>& female,
                                         const std::array<float, kAngels>& child)
{
    auto p = std::make_unique<SpeechPack>();
    auto utf8 = text.toStdString();
    p->cues = extractCues (utf8);
    for (auto& c : p->cues)
    {
        // the line it stands in, counting only lines with words
        const auto lineStart = c.byte == 0 ? std::string::npos : utf8.rfind ('\n', c.byte - 1);
        bool words = false;
        for (size_t i = 0; lineStart != std::string::npos && i <= lineStart; ++i)
        {
            if (utf8[i] == '\n')
                c.item += words ? 1 : 0;
            words = utf8[i] != '\n' && (words || std::strchr (" \t\r", utf8[i]) == nullptr);
        }
    }
    sortCues (p->cues);

    if (const auto tongue = tongueOf (lang))
    {
        // the core speaks /ipa/ syllables through its French path, as one level phrase
        utf8 = phonetics::transcribe (utf8, *tongue).text;
        lang = TTA_LANG_FRENCH;
    }
    for (int a = 0; a < kAngels; ++a)
    {
        p->speech[(size_t) a] = tta_speech_new (utf8.data(), utf8.size(), lang, female[(size_t) a], child[(size_t) a], rate);
        if (p->speech[(size_t) a] != nullptr)
            p->lines = std::max (p->lines, tta_speech_count (p->speech[(size_t) a]));
    }
    return p;
}
} // namespace tta
