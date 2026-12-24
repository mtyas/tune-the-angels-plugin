#include "Phonetics.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <string_view>

namespace tta::phonetics
{
namespace
{
    struct Letter
    {
        char32_t c = 0;   // a-z, or ß ñ æ œ
        char mark = 0;    // ' acute/grave/circumflex, " diaeresis
        uint32_t start = 0, end = 0;
        bool split = false; // the user put a hyphen before it
    };

    struct Phone
    {
        std::string ipa;
        bool vowel = false;
        int letter = 0;
    };

    using Word = std::vector<Letter>;
    using Phones = std::vector<Phone>;

    bool decode (const std::string& s, size_t& i, char32_t& c)
    {
        const auto b = (unsigned char) s[i];
        const int n = b < 0x80 ? 1 : (b >> 5) == 6 ? 2 : (b >> 4) == 14 ? 3 : (b >> 3) == 30 ? 4 : 0;
        if (n == 0 || i + (size_t) n > s.size())
        {
            ++i;
            return false;
        }
        c = n == 1 ? b : b & (0x7f >> n);
        for (int k = 1; k < n; ++k)
            c = (c << 6) | ((unsigned char) s[i + (size_t) k] & 0x3f);
        i += (size_t) n;
        return true;
    }

    /** Lower case, with the accent apart. Returns false for anything that isn't a letter. */
    bool toLetter (char32_t c, Letter& l)
    {
        if (c >= U'A' && c <= U'Z')
            c += 32;
        if ((c >= 0xC0 && c <= 0xDE && c != 0xD7) || c == 0x152)
            c += c == 0x152 ? 1 : 32;
        if (c == 0x1E9E)
            c = 0xDF;
        if (c >= 0x100 && c <= 0x17E && c != 0x152 && c != 0x153 && c % 2 == 0)
            c += 1; // the long vowels of Latin prayer books
        l.mark = 0;
        struct Accent { char32_t from; char32_t to; char mark; };
        static constexpr Accent accents[] = {
            { 0xE0, 'a', '\'' }, { 0xE1, 'a', '\'' }, { 0xE2, 'a', '\'' }, { 0xE4, 'a', '"' }, { 0xE8, 'e', '`' }, { 0xE9, 'e', '\'' },
            { 0xEA, 'e', '\'' }, { 0xEB, 'e', '"' }, { 0xEC, 'i', '\'' }, { 0xED, 'i', '\'' }, { 0xEE, 'i', '\'' }, { 0xEF, 'i', '"' },
            { 0xF2, 'o', '`' }, { 0xF3, 'o', '\'' }, { 0xF4, 'o', '\'' }, { 0xF6, 'o', '"' }, { 0xF9, 'u', '\'' }, { 0xFA, 'u', '\'' },
            { 0xFB, 'u', '\'' }, { 0xFC, 'u', '"' }, { 0xFD, 'y', '\'' }, { 0x101, 'a', '-' }, { 0x113, 'e', '-' }, { 0x12B, 'i', '-' },
            { 0x14D, 'o', '-' }, { 0x16B, 'u', '-' }, { 0x1FD, 0xE6, '\'' }
        };
        for (const auto& a : accents)
            if (a.from == c)
            {
                l.c = a.to;
                l.mark = a.mark;
                return true;
            }
        l.c = c;
        return (c >= U'a' && c <= U'z') || c == 0xDF || c == 0xF1 || c == 0xE6 || c == 0x153;
    }

    constexpr char32_t kAe = 0xE6, kOe = 0x153, kSharpS = 0xDF, kEnye = 0xF1;

    /** Reads a word letter by letter. What the four languages share. */
    struct Reader
    {
        const Word& w;
        Phones& out;
        const int n;

        Reader (const Word& word, Phones& phones) : w (word), out (phones), n ((int) word.size()) {}

        char32_t at (int i) const { return i >= 0 && i < n ? w[(size_t) i].c : 0; }
        char mark (int i) const { return i >= 0 && i < n ? w[(size_t) i].mark : (char) 0; }
        bool split (int i) const { return i >= 0 && i < n && w[(size_t) i].split; }
        bool vowel (int i) const
        {
            const auto c = at (i);
            return c == 'a' || c == 'e' || c == 'i' || c == 'o' || c == 'u' || c == 'y' || c == kAe || c == kOe;
        }
        bool among (int i, const char* set) const { const auto c = at (i); return c != 0 && c < 128 && std::strchr (set, (int) c) != nullptr; }
        bool spells (int i, const char* s) const
        {
            for (; *s != 0; ++s, ++i)
                if (at (i) != (char32_t) (unsigned char) *s)
                    return false;
            return true;
        }
        bool is (const char* s) const { return (int) std::strlen (s) == n && spells (0, s); }
        bool isAny (std::initializer_list<const char*> words) const
        {
            return std::any_of (words.begin(), words.end(), [this] (const char* s) { return is (s); });
        }
        bool vowelBefore (int i) const
        {
            for (int k = 0; k < i; ++k)
                if (vowel (k))
                    return true;
            return false;
        }
        /** The letter a sound spelled with several belongs to: the part after a hyphen, if there is one inside */
        int home (int i, int length) const
        {
            for (int k = i + 1; k < i + length; ++k)
                if (split (k))
                    return k;
            return i;
        }
        void add (const char* ipa, int letter) { out.push_back ({ ipa, false, letter }); }
        void sing (const char* ipa, int letter) { out.push_back ({ ipa, true, letter }); }
        void rolled (int i) { add (i > 0 && vowel (i - 1) && vowel (i + 1) ? "ɾ" : "r", i); }

        /** a, e or o with an unstressed i or u after it, sung on one note. Returns the letters used, or 0 */
        int falling (int i, bool yCounts)
        {
            const auto c = at (i), d = at (i + 1);
            const bool high = d == 'i' || d == 'u' || (yCounts && d == 'y');
            if (! high || mark (i + 1) != 0 || split (i + 1) || (vowel (i + 2) && ! split (i + 2)))
                return 0;
            const bool back = d == 'u';
            if (c == 'a') sing (back ? "aʊ" : "aɪ", i);
            else if (c == 'o') sing (back ? "oʊ" : "ɔɪ", i);
            else if (c == 'e' && ! back) sing ("eɪ", i);
            else if (c == 'e') { sing ("e", i); add ("w", i + 1); }
            else return 0;
            return 2;
        }
    };

    // ------------------------------------------------------------------ Latin, as sung in church
    void latin (const Word& w, Phones& out)
    {
        Reader r (w, out);
        const int n = r.n;
        const bool apart = r.spells (n - 3, "ael") || r.spells (0, "aer") || r.spells (0, "poet"); // Isra-el, a-er, po-eta
        auto isE = [&] (int i) { // "ae" and "oe" sound as e
            return (r.at (i) == 'a' || r.at (i) == 'o') && r.at (i + 1) == 'e' && r.mark (i + 1) != '"' && ! r.split (i + 1) && ! apart;
        };
        auto front = [&] (int i) { return r.among (i, "eiy") || r.at (i) == kAe || r.at (i) == kOe || isE (i); };

        for (int i = 0; i < n;)
        {
            const auto c = r.at (i), d = r.at (i + 1);
            int used = 1;
            switch (c)
            {
                case kAe: case kOe: r.sing ("ɛ", i); break;
                case 'a':
                    if (isE (i)) { r.sing ("ɛ", i); used = 2; }
                    else if (d == 'u' && r.mark (i + 1) != '"' && ! r.split (i + 1)) { r.sing ("aʊ", i); used = 2; }
                    else r.sing ("a", i);
                    break;
                case 'o':
                    if (isE (i)) { r.sing ("ɛ", i); used = 2; }
                    else r.sing ("ɔ", i);
                    break;
                case 'e': r.sing ("ɛ", i); break;
                case 'i':
                    if (r.vowel (i + 1) && ! r.split (i + 1) && (i == 0 || r.vowel (i - 1)) && d != 'i') r.add ("j", i);
                    else r.sing ("i", i);
                    break;
                case 'y': r.sing ("i", i); break;
                case 'j': r.add ("j", i); break;
                case 'u':
                    if (r.vowel (i + 1) && ! r.split (i + 1) && (r.at (i - 1) == 'q' || (r.at (i - 1) == 'g' && r.at (i - 2) == 'n') || (i == 1 && r.spells (0, "suav"))))
                        r.add ("w", i);
                    else
                        r.sing ("u", i);
                    break;
                case 'c':
                    if (d == 'h') { r.add ("k", r.home (i, 2)); used = 2; }
                    else if (d == 'c' && front (i + 2)) r.add ("t", i);
                    else r.add (front (i + 1) ? "tʃ" : "k", i);
                    break;
                case 'g':
                    if (d == 'n') { r.add ("ɲ", r.home (i, 2)); used = 2; }
                    else if (d == 'g' && front (i + 2)) r.add ("d", i);
                    else r.add (front (i + 1) ? "dʒ" : "g", i);
                    break;
                case 'h':
                    if (r.isAny ({ "mihi", "nihil" })) r.add ("k", i);
                    break;
                case 'n': r.add (r.among (i + 1, "ckq") && ! (d == 'c' && front (i + 2)) ? "ŋ" : (d == 'g' && ! front (i + 2) ? "ŋ" : "n"), i); break;
                case 'p':
                    if (d == 'h') { r.add ("f", r.home (i, 2)); used = 2; }
                    else r.add ("p", i);
                    break;
                case 'q': case 'k': r.add ("k", i); break;
                case 'r':
                    r.rolled (i);
                    used = d == 'h' ? 2 : 1;
                    break;
                case 's':
                    if (d == 'c' && front (i + 2)) { r.add ("ʃ", r.home (i, 2)); used = 2; }
                    else r.add (r.vowel (i - 1) && r.vowel (i + 1) ? "z" : "s", i);
                    break;
                case 't':
                    if (d == 'h') { r.add ("t", r.home (i, 2)); used = 2; }
                    else r.add (d == 'i' && r.vowel (i + 2) && i > 0 && ! r.among (i - 1, "stx") ? "ts" : "t", i);
                    break;
                case 'x':
                    if (d == 'c' && front (i + 2)) { r.add ("k", i); r.add ("ʃ", i + 1); used = 2; }
                    else if (i == 1 && r.at (0) == 'e' && (r.vowel (i + 1) || (d == 'h' && r.vowel (i + 2)))) { r.add ("g", i); r.add ("z", i); }
                    else { r.add ("k", i); r.add ("s", i); }
                    break;
                case 'z': r.add ("dz", i); break;
                case 'v': case 'w': r.add ("v", i); break;
                case 'b': r.add ("b", i); break;
                case 'd': r.add ("d", i); break;
                case 'f': r.add ("f", i); break;
                case 'l': r.add ("l", i); break;
                case 'm': r.add ("m", i); break;
                default: break;
            }
            i += used;
        }
    }

    // ------------------------------------------------------------------ Italian
    void italian (const Word& w, Phones& out)
    {
        Reader r (w, out);
        const int n = r.n;
        // -ia with the stress on the i, which the spelling doesn't show
        const bool stressedIa = r.isAny ({ "maria", "poesia", "armonia", "melodia", "sinfonia", "bugia", "magia", "follia", "allegria", "agonia",
                                           "farmacia", "energia", "nostalgia", "compagnia", "fantasia", "gelosia", "lucia", "messia", "osteria" });
        auto front = [&] (int i) { return r.among (i, "ei"); };
        // the i of "gi-ro" is sung, that of "gio-ia" only softens the g
        auto silentI = [&] (int i) { return r.at (i) == 'i' && r.mark (i) == 0 && r.vowel (i + 1) && ! r.split (i + 1) && ! (stressedIa && i == n - 2); };

        for (int i = 0; i < n;)
        {
            const auto c = r.at (i), d = r.at (i + 1);
            int used = 1;
            switch (c)
            {
                case 'a': case 'e': case 'o':
                    used = r.falling (i, false);
                    if (used == 0)
                    {
                        used = 1;
                        const bool open = r.mark (i) == '`';
                        r.sing (c == 'a' ? "a" : c == 'e' ? (open ? "ɛ" : "e") : (open ? "ɔ" : "o"), i);
                    }
                    break;
                case 'i': case 'u': case 'y': case 'j':
                {
                    // mio, tua, Dio: the i or u carries the word
                    const bool alone = ! r.vowelBefore (i) && i + 2 == n && r.mark (i + 1) == 0;
                    const bool glide = c == 'j' || (r.vowel (i + 1) && ! r.split (i + 1) && r.mark (i) == 0 && ! alone && ! (stressedIa && i == n - 2));
                    if (glide) r.add (c == 'u' ? "w" : "j", i);
                    else r.sing (c == 'u' ? "u" : "i", i);
                    break;
                }
                case 'c':
                    if (d == 'h') { r.add ("k", r.home (i, 2)); used = 2; }
                    else if (d == 'c' && front (i + 2)) r.add ("t", i);
                    else if (front (i + 1)) { r.add ("tʃ", i); used = silentI (i + 1) ? 2 : 1; }
                    else r.add ("k", i);
                    break;
                case 'g':
                    if (d == 'h') { r.add ("g", r.home (i, 2)); used = 2; }
                    else if (d == 'n') { r.add ("ɲ", r.home (i, 2)); used = 2; }
                    else if (d == 'l' && r.at (i + 2) == 'i') { r.add ("ʎ", r.home (i, 2)); used = silentI (i + 2) ? 3 : 2; }
                    else if (d == 'g' && front (i + 2)) r.add ("d", i);
                    else if (front (i + 1)) { r.add ("dʒ", i); used = silentI (i + 1) ? 2 : 1; }
                    else r.add ("g", i);
                    break;
                case 'q': case 'k': r.add ("k", i); break;
                case 'h': break;
                case 'n': r.add ((r.among (i + 1, "cg") && ! front (i + 2)) || d == 'q' ? "ŋ" : "n", i); break;
                case 'r': r.rolled (i); break;
                case 's':
                    if (d == 'c' && front (i + 2)) { r.add ("ʃ", r.home (i, 2)); used = silentI (i + 2) ? 3 : 2; }
                    else r.add ((r.vowel (i - 1) && r.vowel (i + 1)) || r.among (i + 1, "bdglmnrv") ? "z" : "s", i);
                    break;
                case 'z':
                    if (d == 'z') r.add ("t", i);
                    else r.add (i == 0 ? "dz" : "ts", i);
                    break;
                case 'x': r.add ("k", i); r.add ("s", i); break;
                case 'v': case 'w': r.add ("v", i); break;
                case 'b': r.add ("b", i); break;
                case 'd': r.add ("d", i); break;
                case 'f': r.add ("f", i); break;
                case 'l': r.add ("l", i); break;
                case 'm': r.add ("m", i); break;
                case 'p': r.add ("p", i); break;
                case 't': r.add ("t", i); break;
                default: break;
            }
            i += used;
        }
    }

    // ------------------------------------------------------------------ Spanish, with the s of Latin America
    void spanish (const Word& w, Phones& out)
    {
        Reader r (w, out);
        const int n = r.n;
        auto front = [&] (int i) { return r.among (i, "ei"); };

        for (int i = 0; i < n;)
        {
            const auto c = r.at (i), d = r.at (i + 1);
            int used = 1;
            switch (c)
            {
                case 'a': case 'e': case 'o':
                    used = r.falling (i, true);
                    if (used == 0)
                    {
                        used = 1;
                        r.sing (c == 'a' ? "a" : c == 'e' ? "e" : "o", i);
                    }
                    break;
                case 'i': case 'u':
                    if (r.vowel (i + 1) && ! r.split (i + 1) && r.mark (i) != '\'' && ! (d == 'y' && i + 2 == n)) r.add (c == 'u' ? "w" : "j", i);
                    else r.sing (c == 'u' ? "u" : "i", i);
                    break;
                case 'y':
                    if (r.vowel (i + 1)) r.add ("ʝ", i);
                    else if (r.at (i - 1) == 'u') r.add ("j", i);
                    else r.sing ("i", i);
                    break;
                case 'b': case 'v': r.add (i == 0 || r.among (i - 1, "mn") ? "b" : "β", i); break;
                case 'd': r.add (i == 0 || r.among (i - 1, "nl") ? "d" : "ð", i); break;
                case 'c':
                    if (d == 'h') { r.add ("tʃ", r.home (i, 2)); used = 2; }
                    else r.add (front (i + 1) ? "s" : "k", i);
                    break;
                case 'g':
                    if (front (i + 1)) r.add ("x", i);
                    else
                    {
                        r.add (i == 0 || r.at (i - 1) == 'n' ? "g" : "ɣ", i);
                        if (d == 'u' && r.mark (i + 1) != '"' && front (i + 2)) used = 2; // gui-ta-rra
                    }
                    break;
                case 'q': r.add ("k", i); used = d == 'u' ? 2 : 1; break;
                case 'k': r.add ("k", i); break;
                case 'h': break;
                case 'j': r.add ("x", i); break;
                case 'l':
                    if (d == 'l') { r.add ("ʝ", r.home (i, 2)); used = 2; }
                    else r.add ("l", i);
                    break;
                case 'n': r.add (r.among (i + 1, "gjqk") || (d == 'c' && ! front (i + 2)) ? "ŋ" : "n", i); break;
                case kEnye: r.add ("ɲ", i); break;
                case 'r':
                    if (d == 'r') { r.add ("r", r.home (i, 2)); used = 2; }
                    else r.add (i == 0 || r.among (i - 1, "nls") ? "r" : "ɾ", i);
                    break;
                case 'x':
                    if (r.spells (0, "mexic") || r.spells (0, "oaxac")) r.add ("x", i);
                    else { r.add ("k", i); r.add ("s", i); }
                    break;
                case 's': case 'z': r.add ("s", i); break;
                case 'w': r.add ("w", i); break;
                case 'f': r.add ("f", i); break;
                case 'm': r.add ("m", i); break;
                case 'p': r.add ("p", i); break;
                case 't': r.add ("t", i); break;
                default: break;
            }
            i += used;
        }
    }

    // ------------------------------------------------------------------ German
    void german (const Word& w, Phones& out)
    {
        Reader r (w, out);
        const int n = r.n;
        static constexpr std::initializer_list<const char*> shortWords { "in", "an", "am", "im", "um", "ab", "ob", "bis", "mit", "das", "was", "des", "es",
                                                                         "man", "hat", "von", "vom", "zum", "bin", "hin", "weg", "wes" };
        const bool shortWord = r.isAny (shortWords);
        const bool softV = r.isAny ({ "advent", "ave", "november", "violine", "violinen", "klavier", "vase", "universum", "ewiva", "viva" });

        // the weak e of the endings: Rose, singen, Engel, Himmel, unser
        int weakEnd = n;
        for (const char* e : { "e", "en", "er", "el", "em", "es", "ern", "eln", "end" })
        {
            const int at = n - (int) std::strlen (e);
            if (at > 0 && r.spells (at, e) && r.vowelBefore (at) && ! (r.among (at - 1, "aeiou") && ! r.split (at) && ! r.spells (at - 2, "au") && ! r.spells (at - 2, "eu")))
                weakEnd = std::min (weakEnd, at);
        }
        // Mari-en, Famili-e: a sung i and a weak e, not the "ie" of Liebe
        for (const char* e : { "ien", "ilie", "inie" })
            if (const int at = n - (int) std::strlen (e); at > 0 && r.spells (at, e) && (r.vowelBefore (at) || e[1] != 'e'))
                weakEnd = std::min (weakEnd, r.at (n - 1) == 'n' ? n - 2 : n - 1);
        auto weak = [&] (int i)
        {
            if (r.at (i) != 'e')
                return false;
            if (i >= weakEnd)
                return true;
            if (i != 1 || ! r.among (0, "gb") || n < 5)
                return false;
            for (int k = 2; k < weakEnd; ++k) // ge-boren, be-fohlen; but Ge-ben, Be-ten
                if (r.vowel (k))
                    return ! r.vowel (2) || r.split (2);
            return false;
        };
        auto isLong = [&] (int i)
        {
            if (r.at (i + 1) == 'h' || (r.at (i + 1) == r.at (i) && r.vowel (i)))
                return true;
            int k = i + 1, count = 0;
            for (; k < n && ! r.vowel (k); ++k)
                ++count;
            return count == 0 || (count == 1 && r.at (i + 1) != 'x' && (k < n || ! shortWord));
        };
        auto prefix = [&] (int i) // a stem starts here, so its st and sp are "scht" and "schp"
        {
            for (const char* p : { "ge", "be", "ver", "er", "ent", "zer", "auf", "ab", "an", "un", "vor" })
                if ((int) std::strlen (p) == i && r.spells (0, p))
                    return true;
            return i == 0;
        };

        for (int i = 0; i < n;)
        {
            const auto c = r.at (i), d = r.at (i + 1);
            int used = 1;
            const bool joined = ! r.split (i + 1);

            if (r.vowel (i))
            {
                const bool umlaut = r.mark (i) == '"';
                if (joined && ((c == 'e' && (d == 'i' || d == 'y')) || (c == 'a' && ! umlaut && (d == 'i' || d == 'y')))) { r.sing ("aɪ", i); used = 2; }
                else if (joined && c == 'a' && d == 'u') { r.sing (umlaut ? "ɔɪ" : "aʊ", i); used = 2; }
                else if (joined && c == 'e' && d == 'u') { r.sing ("ɔɪ", i); used = 2; }
                else if (joined && c == 'i' && d == 'e' && ! weak (i + 1)) { r.sing ("i", i); used = 2; }
                else if (weak (i))
                {
                    const bool er = i >= weakEnd && d == 'r';
                    r.sing (er ? "ɐ" : "ə", i);
                    used = er ? 2 : 1;
                }
                else
                {
                    const bool isLongVowel = isLong (i);
                    const bool doubled = joined && d == c && c != 'i' && c != 'u' && r.mark (i + 1) == 0;
                    if (c == 'a') r.sing (umlaut ? "ɛ" : "a", i);
                    else if (c == 'e') r.sing (isLongVowel ? "e" : "ɛ", i);
                    else if (c == 'i')
                    {
                        const bool ion = r.spells (i, "ion") && r.at (i - 1) == 't';
                        if (ion) r.add ("j", i);
                        else r.sing (isLongVowel && ! (d == 'g' && r.vowelBefore (i)) ? "i" : "ɪ", i);
                    }
                    else if (c == 'o') r.sing (umlaut ? (isLongVowel ? "ø" : "œ") : (isLongVowel ? "o" : "ɔ"), i);
                    else if (c == 'u') r.sing (umlaut ? "y" : (isLongVowel ? "u" : "ʊ"), i);
                    else r.sing (c == 'y' ? "y" : "ɛ", i);
                    used = doubled ? 2 : 1;
                }
                i += used;
                continue;
            }

            // a doubled consonant is one sound, unless the user sings it over two notes (Stil-le)
            if (c == d && joined && c != 's')
            {
                ++i;
                continue;
            }
            const bool hard = i + 1 == n || r.split (i + 1) || r.among (i + 1, "stfkpcgbdmhz"); // Tag, lobt, Land
            switch (c)
            {
                case 'b': r.add (hard ? "p" : "b", i); break;
                case 'd':
                    if (d == 't') { r.add ("t", r.home (i, 2)); used = 2; }
                    else r.add (hard ? "t" : "d", i);
                    break;
                case 'g':
                    if (i + 1 == n && r.at (i - 1) == 'i') r.add ("ç", i);
                    else r.add (hard ? "k" : "g", i);
                    break;
                case 'c':
                    if (d == 'h')
                    {
                        const auto before = r.at (i - 1);
                        const bool dark = (before == 'a' || before == 'o' || before == 'u') && r.mark (i - 1) == 0 && ! (before == 'u' && r.at (i - 2) == 'e')
                                          && ! (before == 'u' && r.at (i - 2) == 'a' && r.mark (i - 2) == '"');
                        if (i == 0) r.add (r.among (2, "ei") ? "ç" : "k", i);
                        else if (r.at (i + 2) == 's') r.add ("k", r.home (i, 2)); // sechs, wach-sen
                        else r.add (dark ? "x" : "ç", r.home (i, 2));
                        used = 2;
                    }
                    else if (d == 'k') { r.add ("k", r.home (i, 2)); used = 2; }
                    else r.add (r.among (i + 1, "ei") ? "ts" : "k", i);
                    break;
                case 'h':
                    if (! r.vowel (i - 1) || i == 0 || r.split (i) || (r.vowel (i + 1) && ! weak (i + 1))) r.add ("h", i);
                    break;
                case 'k': case 'q':
                    r.add ("k", i);
                    if (c == 'q' && d == 'u') { r.add ("v", i + 1); used = 2; }
                    break;
                case 'n':
                    if (d == 'g') { r.add ("ŋ", i); used = 2; }
                    else r.add (d == 'k' ? "ŋ" : "n", i);
                    break;
                case 'p':
                    if (d == 'f') { r.add ("pf", r.home (i, 2)); used = 2; }
                    else if (d == 'h') { r.add ("f", r.home (i, 2)); used = 2; }
                    else r.add ("p", i);
                    break;
                case 's':
                    if (r.spells (i, "sch")) { r.add ("ʃ", r.home (i, 3)); used = 3; }
                    else if (d == 's') { r.add ("s", r.split (i + 1) ? i : i + 1); if (r.split (i + 1)) r.add ("s", i + 1); used = 2; }
                    else if ((d == 't' || d == 'p') && prefix (i)) r.add ("ʃ", i);
                    else r.add (r.vowel (i + 1) && (i == 0 || r.vowel (i - 1) || r.split (i) || r.among (i - 1, "lmnr")) ? "z" : "s", i);
                    break;
                case kSharpS: r.add ("s", i); break;
                case 't':
                    if (r.spells (i, "tsch")) { r.add ("tʃ", r.home (i, 4)); used = 4; }
                    else if (d == 'z') { r.add ("ts", r.home (i, 2)); used = 2; }
                    else if (d == 'h') { r.add ("t", r.home (i, 2)); used = 2; }
                    else r.add (r.spells (i, "tion") ? "ts" : "t", i);
                    break;
                case 'v': r.add (softV ? "v" : "f", i); break;
                case 'w': r.add ("v", i); break;
                case 'x': r.add ("k", i); r.add ("s", i); break;
                case 'z': r.add ("ts", i); break;
                case 'r': r.add ("ʁ", i); break;
                case 'j': r.add ("j", i); break;
                case 'f': r.add ("f", i); break;
                case 'l': r.add ("l", i); break;
                case 'm': r.add ("m", i); break;
                default: break;
            }
            i += used;
        }
    }

    // ------------------------------------------------------------------ syllables
    bool oneOf (const std::string& s, std::initializer_list<const char*> set)
    {
        return std::any_of (set.begin(), set.end(), [&s] (const char* x) { return s == x; });
    }

    /** Can these consonants start a syllable? */
    bool startsSyllable (const Phones& p, size_t from, size_t to, Tongue tongue)
    {
        const size_t count = to - from;
        if (count == 0)
            return true;
        const auto& a = p[from].ipa;
        if (count == 1)
            return a != "ŋ";
        const auto& b = p[from + 1].ipa;
        const bool sibilant = (tongue == Tongue::Latin || tongue == Tongue::Italian) ? oneOf (a, { "s", "z" }) : tongue == Tongue::German && a == "ʃ";
        if (sibilant && a != b && ! oneOf (b, { "s", "z", "ʃ", "j", "w" }))
            return startsSyllable (p, from + 1, to, tongue);
        const bool glide = oneOf (p[to - 1].ipa, { "j", "w" });
        if (glide)
            return ! oneOf (p[to - 2].ipa, { "j", "w", "ŋ" }) && startsSyllable (p, from, to - 1, tongue);
        if (count > 2)
            return false;
        const bool liquid = oneOf (b, { "l", "r", "ɾ", "ʁ" });
        if (liquid && oneOf (a, { "p", "b", "β", "k", "g", "ɣ", "f", "pf" }))
            return true;
        if (liquid && b != "l" && oneOf (a, { "t", "d", "ð", "v" }))
            return true;
        return tongue == Tongue::German && a == "k" && oneOf (b, { "n", "v" });
    }

    struct Syllable
    {
        size_t from, to;
    };

    std::vector<Syllable> divide (const Phones& p, Tongue tongue)
    {
        std::vector<Syllable> out;
        std::vector<size_t> vowels;
        for (size_t i = 0; i < p.size(); ++i)
            if (p[i].vowel)
                vowels.push_back (i);
        size_t from = 0;
        for (size_t v = 0; v + 1 < vowels.size(); ++v)
        {
            size_t cut = vowels[v] + 1;
            while (! startsSyllable (p, cut, vowels[v + 1], tongue))
                ++cut;
            out.push_back ({ from, cut });
            from = cut;
        }
        if (! vowels.empty())
            out.push_back ({ from, p.size() });
        return out;
    }

    /** What the user keeps on one note is one syllable: weak i and u become glides, one vowel stays */
    Phones oneSyllable (const Phones& all, size_t from, size_t to)
    {
        Phones out;
        bool sung = false;
        for (size_t i = from; i < to; ++i)
        {
            auto p = all[i];
            const bool high = p.ipa == "i" || p.ipa == "u" || p.ipa == "ɪ" || p.ipa == "ʊ";
            const char* glide = p.ipa == "i" || p.ipa == "ɪ" ? "j" : "w";
            if (p.vowel && (sung || (high && i + 1 < to && all[i + 1].vowel)))
            {
                if (! high)
                    continue;
                p.ipa = glide;
                p.vowel = false;
            }
            sung = sung || p.vowel;
            out.push_back (std::move (p));
        }
        return out;
    }
} // namespace

Transcription transcribe (const std::string& in, Tongue tongue)
{
    Transcription t;
    auto emit = [&] (uint32_t start, uint32_t end, const std::string& token, const std::string& ipa, bool wordEnd)
    {
        t.pieces.push_back ({ start, end, (uint32_t) t.text.size(), in.substr (start, end - start), ipa, wordEnd });
        t.text += token;
        t.text += ' ';
    };

    for (size_t i = 0; i < in.size();)
    {
        if (std::strchr (" \t\r\n\f\v", in[i]) != nullptr)
        {
            if (in[i] == '\n')
                t.text += '\n';
            ++i;
            continue;
        }
        const size_t start = i;
        while (i < in.size() && std::strchr (" \t\r\n\f\v", in[i]) == nullptr)
            ++i;
        const auto token = in.substr (start, i - start);
        const bool melisma = token.find_first_not_of ("-_~") == std::string::npos;
        if (melisma || (token.size() > 2 && token.front() == '/' && token.back() == '/'))
        {
            emit ((uint32_t) start, (uint32_t) i, token, melisma ? "" : token.substr (1, token.size() - 2), true);
            continue;
        }

        Word word;
        bool split = false, anySplit = false;
        for (size_t k = 0; k < token.size();)
        {
            const size_t at = k;
            char32_t c = 0;
            if (! decode (token, k, c))
                continue;
            Letter l;
            if (toLetter (c, l))
            {
                l.start = (uint32_t) (start + at);
                l.end = (uint32_t) (start + k);
                l.split = split && ! word.empty();
                anySplit = anySplit || l.split;
                split = false;
                word.push_back (l);
            }
            else if (c == '-')
                split = true;
        }
        if (word.empty())
            continue;

        Phones phones;
        switch (tongue)
        {
            case Tongue::Latin: latin (word, phones); break;
            case Tongue::Italian: italian (word, phones); break;
            case Tongue::German: german (word, phones); break;
            case Tongue::Spanish: spanish (word, phones); break;
        }

        std::vector<std::pair<int, Phones>> syllables; // first letter, sounds
        if (anySplit)
        {
            size_t from = 0;
            int letter = 0;
            Phones carried; // consonants the user left without a vowel
            for (int k = 1; k <= (int) word.size(); ++k)
                if (k == (int) word.size() || word[(size_t) k].split)
                {
                    size_t to = from;
                    while (to < phones.size() && phones[to].letter < k)
                        ++to;
                    auto one = oneSyllable (phones, from, to);
                    one.insert (one.begin(), carried.begin(), carried.end());
                    carried.clear();
                    if (std::any_of (one.begin(), one.end(), [] (const Phone& p) { return p.vowel; }))
                    {
                        syllables.push_back ({ letter, std::move (one) });
                        letter = k;
                    }
                    else
                        carried = std::move (one);
                    from = to;
                }
            if (! carried.empty() && ! syllables.empty())
                syllables.back().second.insert (syllables.back().second.end(), carried.begin(), carried.end());
        }
        else
            for (const auto& s : divide (phones, tongue))
                syllables.push_back ({ syllables.empty() ? 0 : phones[s.from].letter, Phones (phones.begin() + (std::ptrdiff_t) s.from, phones.begin() + (std::ptrdiff_t) s.to) });

        if (syllables.empty())
        {
            emit ((uint32_t) start, (uint32_t) i, token, "", true); // "mm", "sh": the core has its own way with these
            continue;
        }
        for (size_t s = 0; s < syllables.size(); ++s)
        {
            const auto first = word[(size_t) syllables[s].first].start;
            const auto next = s + 1 < syllables.size() ? word[(size_t) std::max (syllables[s + 1].first, 1) - 1].end : word.back().end;
            std::string ipa;
            for (const auto& p : syllables[s].second)
                ipa += p.ipa;
            emit (first, std::max (next, first + 1), "/" + ipa + "/", ipa, s + 1 == syllables.size());
        }
    }
    return t;
}
} // namespace tta::phonetics
