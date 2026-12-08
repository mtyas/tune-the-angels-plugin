#include "PresetManager.h"
#include "BinaryData.h"
#include "../engine/TextBank.h"
#include "../Params.h"

namespace tta
{
namespace
{
    const juce::Identifier kPresetTag ("TuneTheAngelsPreset");
    const juce::Identifier kParam ("PARAM");
    const juce::Identifier kText ("TEXT");
} // namespace

PresetManager::PresetManager (juce::AudioProcessorValueTreeState& s, juce::UndoManager& u) : apvts (s), undo (u)
{
    loadFavourites();
    rescan();
    slotA = captureSound();
}

juce::File PresetManager::userFolder()
{
    auto f = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Tune the Angels").getChildFile ("Presets");
    f.createDirectory();
    return f;
}

const juce::StringArray& PresetManager::categories()
{
    static const juce::StringArray c { "Choir", "Solo", "Pad", "Lead", "Speech", "Fun", "Experimental", "User" };
    return c;
}

void PresetManager::rescan()
{
    list.clear();
    for (int i = 0; i < TtaData::namedResourceListSize; ++i)
    {
        const juce::String file = TtaData::originalFilenames[i];
        if (! file.endsWithIgnoreCase (".ttapreset"))
            continue;
        int size = 0;
        const char* data = TtaData::getNamedResource (TtaData::namedResourceList[i], size);
        if (auto xml = juce::parseXML (juce::String::fromUTF8 (data, size)))
        {
            PresetInfo p;
            p.factory = true;
            p.resourceName = TtaData::namedResourceList[i];
            p.name = xml->getStringAttribute ("name", file.upToLastOccurrenceOf (".", false, false));
            p.category = xml->getStringAttribute ("category", "Choir");
            p.author = xml->getStringAttribute ("author", "Matthew Tyas");
            p.comment = xml->getStringAttribute ("comment");
            list.push_back (p);
        }
    }
    std::sort (list.begin(), list.end(), [] (const PresetInfo& a, const PresetInfo& b) {
        const int ca = categories().indexOf (a.category), cb = categories().indexOf (b.category);
        return ca != cb ? ca < cb : a.name.compareNatural (b.name) < 0;
    });

    std::vector<PresetInfo> users;
    for (const auto& f : userFolder().findChildFiles (juce::File::findFiles, true, "*.ttapreset"))
        if (auto xml = juce::parseXML (f))
        {
            PresetInfo p;
            p.factory = false;
            p.file = f;
            p.name = xml->getStringAttribute ("name", f.getFileNameWithoutExtension());
            p.category = xml->getStringAttribute ("category", "User");
            p.author = xml->getStringAttribute ("author");
            p.comment = xml->getStringAttribute ("comment");
            users.push_back (p);
        }
    std::sort (users.begin(), users.end(), [] (const PresetInfo& a, const PresetInfo& b) { return a.name.compareNatural (b.name) < 0; });
    list.insert (list.end(), users.begin(), users.end());

    current = -1;
    for (size_t i = 0; i < list.size(); ++i)
        if (list[i].key() == currentKey)
            current = (int) i;
    sendChangeMessage();
}

juce::String PresetManager::currentName() const
{
    if (current >= 0 && current < (int) list.size())
        return list[(size_t) current].name;
    return currentKey.isEmpty() ? juce::String ("Init") : currentKey.fromFirstOccurrenceOf (":", false, false);
}

void PresetManager::markDirty()
{
    if (! applying && ! dirty)
    {
        dirty = true;
        sendChangeMessage();
    }
}

juce::ValueTree PresetManager::readPreset (const PresetInfo& p) const
{
    std::unique_ptr<juce::XmlElement> xml;
    if (p.factory)
    {
        int size = 0;
        if (const char* data = TtaData::getNamedResource (p.resourceName.toRawUTF8(), size))
            xml = juce::parseXML (juce::String::fromUTF8 (data, size));
    }
    else
        xml = juce::parseXML (p.file);
    return xml != nullptr ? juce::ValueTree::fromXml (*xml) : juce::ValueTree();
}

juce::ValueTree PresetManager::captureSound() const
{
    juce::ValueTree t (kPresetTag);
    const auto state = apvts.copyState();
    for (const auto& c : state)
        if ((c.hasType (kParam) && ! isControllerSetting (c.getProperty ("id").toString())) || c.hasType (kText))
            t.appendChild (c.createCopy(), nullptr);
    return t;
}

void PresetManager::applySound (const juce::ValueTree& sound, const juce::String& undoName)
{
    const juce::ScopedValueSetter<bool> guard (applying, true);
    undo.beginNewTransaction (undoName);
    auto state = apvts.state;
    for (auto* prm : apvts.processor.getParameters())
    {
        auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm);
        if (rp == nullptr)
            continue;
        const auto id = rp->getParameterID();
        if (isControllerSetting (id))
            continue; // the player's controller setup survives preset changes
        const auto src = sound.getChildWithProperty ("id", id);
        // missing in the preset: back to the default (older presets stay valid)
        const float v = src.isValid() ? (float) src.getProperty ("value") : rp->convertFrom0to1 (rp->getDefaultValue());
        auto dst = state.getChildWithProperty ("id", id);
        if (! dst.isValid())
        {
            dst = juce::ValueTree (kParam);
            dst.setProperty ("id", id, nullptr);
            state.appendChild (dst, nullptr);
        }
        if ((float) dst.getProperty ("value", -1e9f) != v)
            dst.setProperty ("value", v, &undo);
    }
    // texts missing from the preset fall back to the defaults, like parameters do
    const auto text = sound.getChildWithName (kText);
    auto dst = state.getOrCreateChildWithName (kText, nullptr);
    const std::pair<const char*, juce::var> texts[] = { { "lyrics", TextDefaults::lyrics() }, { "speech", TextDefaults::speech() }, { "lang", 0 } };
    for (const auto& [name, fallback] : texts)
    {
        const juce::Identifier id (name);
        const auto v = text.isValid() && text.hasProperty (id) ? text.getProperty (id) : fallback;
        if (dst.getProperty (id) != v)
            dst.setProperty (id, v, &undo);
    }
    undo.beginNewTransaction();
    dirty = false;
    sendChangeMessage();
}

bool PresetManager::load (int index)
{
    if (index < 0 || index >= (int) list.size())
        return false;
    const auto tree = readPreset (list[(size_t) index]);
    if (! tree.isValid())
        return false;
    current = index;
    currentKey = list[(size_t) index].key();
    applySound (tree, "Load preset " + list[(size_t) index].name);
    return true;
}

void PresetManager::step (int delta)
{
    if (list.empty())
        return;
    const int n = (int) list.size();
    load (((current < 0 ? (delta > 0 ? -1 : 0) : current) + delta + n) % n);
}

bool PresetManager::loadProgram (int program)
{
    int k = 0;
    for (size_t i = 0; i < list.size(); ++i)
        if (list[i].factory && k++ == program)
            return load ((int) i);
    return false;
}

void PresetManager::initialise()
{
    juce::ValueTree sound (kPresetTag);
    juce::ValueTree text (kText);
    text.setProperty ("lyrics", TextDefaults::lyrics(), nullptr);
    text.setProperty ("speech", TextDefaults::speech(), nullptr);
    text.setProperty ("lang", 0, nullptr);
    sound.appendChild (text, nullptr);
    current = -1;
    currentKey = {};
    applySound (sound, "Initialise");
}

bool PresetManager::save (const juce::String& name, const juce::String& category, const juce::String& author, const juce::String& comment)
{
    const auto safe = juce::File::createLegalFileName (name.trim());
    if (safe.isEmpty())
        return false;
    auto tree = captureSound();
    tree.setProperty ("name", name.trim(), nullptr);
    tree.setProperty ("category", category, nullptr);
    tree.setProperty ("author", author, nullptr);
    tree.setProperty ("comment", comment, nullptr);
    tree.setProperty ("version", TTA_VERSION_STRING, nullptr);
    const auto file = userFolder().getChildFile (safe + ".ttapreset");
    std::unique_ptr<juce::XmlElement> xml (tree.createXml());
    if (xml == nullptr || ! xml->writeTo (file))
        return false;
    currentKey = "user:" + name.trim();
    dirty = false;
    rescan();
    return true;
}

bool PresetManager::remove (int index)
{
    if (index < 0 || index >= (int) list.size() || list[(size_t) index].factory)
        return false;
    const bool ok = list[(size_t) index].file.moveToTrash();
    rescan();
    return ok;
}

bool PresetManager::importFile (const juce::File& f)
{
    auto xml = juce::parseXML (f);
    if (xml == nullptr || ! xml->hasTagName (kPresetTag.toString()))
        return false;
    const bool ok = f.copyFileTo (userFolder().getNonexistentChildFile (f.getFileNameWithoutExtension(), ".ttapreset", false));
    rescan();
    return ok;
}

bool PresetManager::exportCurrent (const juce::File& f) const
{
    auto tree = captureSound();
    tree.setProperty ("name", currentName(), nullptr);
    tree.setProperty ("category", "User", nullptr);
    std::unique_ptr<juce::XmlElement> xml (tree.createXml());
    return xml != nullptr && xml->writeTo (f);
}

// ------------------------------------------------------------------ favourites

static juce::File favouritesFile() { return PresetManager::userFolder().getSiblingFile ("favourites.txt"); }

void PresetManager::loadFavourites() { favourites.addLines (favouritesFile().loadFileAsString()); favourites.removeEmptyStrings(); }
void PresetManager::saveFavourites() const { favouritesFile().replaceWithText (favourites.joinIntoString ("\n")); }
bool PresetManager::isFavourite (const PresetInfo& p) const { return favourites.contains (p.key()); }

void PresetManager::toggleFavourite (const PresetInfo& p)
{
    if (favourites.contains (p.key()))
        favourites.removeString (p.key());
    else
        favourites.add (p.key());
    saveFavourites();
    sendChangeMessage();
}

// ------------------------------------------------------------------ A/B

void PresetManager::storeAB (bool b) { (b ? slotB : slotA) = captureSound(); }

void PresetManager::recallAB (bool b)
{
    const auto& t = b ? slotB : slotA;
    if (t.isValid())
        applySound (t, b ? "Recall B" : "Recall A");
    slotIsB = b;
    sendChangeMessage();
}

void PresetManager::swapAB()
{
    // keep what is playing in the active slot, then switch to the other one
    storeAB (slotIsB);
    if (! (slotIsB ? slotA : slotB).isValid())
        storeAB (! slotIsB);
    recallAB (! slotIsB);
}

juce::ValueTree PresetManager::toValueTree() const
{
    juce::ValueTree t ("PRESETS");
    t.setProperty ("current", currentKey, nullptr);
    t.setProperty ("dirty", dirty, nullptr);
    return t;
}

void PresetManager::fromValueTree (const juce::ValueTree& t)
{
    currentKey = t.getProperty ("current").toString();
    dirty = (bool) t.getProperty ("dirty", false);
    current = -1;
    for (size_t i = 0; i < list.size(); ++i)
        if (list[i].key() == currentKey)
            current = (int) i;
    sendChangeMessage();
}
} // namespace tta
