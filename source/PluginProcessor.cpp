#include "PluginProcessor.h"
#include "PluginEditor.h"

juce::AudioProcessor::BusesProperties TuneTheAngelsProcessor::makeBuses()
{
    auto b = BusesProperties().withOutput ("Main", juce::AudioChannelSet::stereo(), true);
    for (const auto& a : tta::angelInfos())
        b = b.withOutput (juce::String (a.name) + " direct", juce::AudioChannelSet::stereo(), false);
    return b;
}

TuneTheAngelsProcessor::TuneTheAngelsProcessor()
    : AudioProcessor (makeBuses()),
      apvts (*this, &undo, "TuneTheAngels", tta::createParameterLayout()),
      engine (apvts),
      midiLearn (*this),
      presets (apvts, undo),
      uiState ("UI")
{
    auto text = textState();
    if (! text.hasProperty ("lyrics"))
        text.setProperty ("lyrics", tta::TextDefaults::lyrics(), nullptr);
    if (! text.hasProperty ("speech"))
        text.setProperty ("speech", tta::TextDefaults::speech(), nullptr);
    if (! text.hasProperty ("lang"))
        text.setProperty ("lang", 0, nullptr);
    pushTexts();

    apvts.state.addListener (this);
    addListener (this);
    startTimerHz (30);
}

TuneTheAngelsProcessor::~TuneTheAngelsProcessor()
{
    stopTimer();
    removeListener (this);
    apvts.state.removeListener (this);
}

juce::ValueTree TuneTheAngelsProcessor::textState() { return apvts.state.getOrCreateChildWithName ("TEXT", nullptr); }

void TuneTheAngelsProcessor::setText (const juce::String& property, const juce::var& value)
{
    auto t = textState();
    if (t.getProperty (property) != value)
    {
        undo.beginNewTransaction ("Edit " + property);
        t.setProperty (property, value, &undo);
    }
}

void TuneTheAngelsProcessor::pushTexts() { engine.setTexts (getLyrics(), getSpeech(), getLanguage()); }

void TuneTheAngelsProcessor::valueTreePropertyChanged (juce::ValueTree& tree, const juce::Identifier&)
{
    if (tree.hasType ("TEXT"))
        pushTexts();
    presets.markDirty();
}

void TuneTheAngelsProcessor::audioProcessorParameterChangeGestureBegin (juce::AudioProcessor*, int)
{
    // every knob turn, slider drag or click becomes one undo step
    if (juce::MessageManager::existsAndIsCurrentThread())
        undo.beginNewTransaction();
}

void TuneTheAngelsProcessor::timerCallback()
{
    engine.messageTick();
    midiLearn.messageTick();
    if (engine.readSnapshot (growthSnap))
        updateGrowth (growthSnap);
}

void TuneTheAngelsProcessor::updateGrowth (const tta::StageSnapshot& s)
{
    // Fun mode: every harmony discovered for the first time enlarges the cathedral (like the web app's grimoire).
    if (lastCelebrations == ~0u)
    {
        lastCelebrations = s.celebrations;
        return;
    }
    if (s.celebrations == lastCelebrations)
        return;
    lastCelebrations = s.celebrations;
    const int h = s.celebrationHarmony;
    if (h < 0 || h >= tta::kHarmonies)
        return;
    const int found = (int) uiState.getProperty ("grimoire", 0);
    if ((found >> h) & 1)
        return;
    const int now = found | (1 << h);
    uiState.setProperty ("grimoire", now, nullptr);

    const bool fun = apvts.getRawParameterValue (tta::pid::experience)->load() < 0.5f;
    const bool grow = apvts.getRawParameterValue (tta::pid::growth)->load() > 0.5f;
    if (! (fun && grow))
        return;
    if (auto* p = apvts.getParameter (tta::pid::reverbLevel))
    {
        const int level = (int) std::lround (p->convertFrom0to1 (p->getValue()));
        const int target = juce::jmin (12, juce::jmax (level + 1, juce::countNumberOfBits ((juce::uint32) now)));
        if (target != level)
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 ((float) target));
            p->endChangeGesture();
        }
    }
}

void TuneTheAngelsProcessor::handleAsyncUpdate()
{
    const int prog = pendingProgram.exchange (-1);
    if (prog >= 0)
        setCurrentProgram (prog);
}

// ------------------------------------------------------------------ audio

void TuneTheAngelsProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, samplesPerBlock);
    monoScratch.setSize (2, samplesPerBlock);
    keyboardState.reset();
}

void TuneTheAngelsProcessor::releaseResources() { engine.releaseResources(); }

bool TuneTheAngelsProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto main = layouts.getMainOutputChannelSet();
    if (main != juce::AudioChannelSet::stereo() && main != juce::AudioChannelSet::mono())
        return false;
    for (int i = 1; i < layouts.outputBuses.size(); ++i)
    {
        const auto& s = layouts.outputBuses.getReference (i);
        if (! s.isDisabled() && s != juce::AudioChannelSet::stereo())
            return false;
    }
    return layouts.inputBuses.isEmpty();
}

void TuneTheAngelsProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();

    keyboardState.processNextMidiBuffer (midi, 0, n, true);

    // program changes load factory presets (on the message thread)
    for (const auto md : midi)
        if (md.getMessage().isProgramChange())
        {
            pendingProgram = md.getMessage().getProgramChangeNumber();
            triggerAsyncUpdate();
        }

    midiLearn.process (midi);

    tta::ChoirEngine::HostInfo host;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto bpm = pos->getBpm())
                host.bpm = *bpm;
            if (pos->getIsPlaying())
                if (auto ppq = pos->getPpqPosition())
                {
                    host.ppq = *ppq;
                    const auto sig = pos->getTimeSignature().orFallback (juce::AudioPlayHead::TimeSignature { 4, 4 });
                    if (sig.numerator > 0 && sig.denominator > 0 && host.bpm > 0)
                    {
                        auto& song = host.song;
                        const double quarters = 4.0 * sig.numerator / sig.denominator;
                        const double barStart = pos->getPpqPositionOfLastBarStart().orFallback (std::floor (*ppq / quarters) * quarters);
                        // hosts that count the bars know about time signature changes before this one
                        const double bar = pos->getBarCount().hasValue() ? (double) *pos->getBarCount() : std::round (barStart / quarters);
                        song.playing = true;
                        song.bars = bar + (*ppq - barStart) / quarters;
                        song.barsPerSample = host.bpm / 60.0 / getSampleRate() / quarters;
                        song.beatsPerBar = sig.numerator;
                        song.sixteenthsPerBar = 4.0 * quarters;
                    }
                }
        }

    auto mainBus = getBusBuffer (buffer, false, 0);
    std::array<juce::AudioBuffer<float>, tta::kAngels> auxBuffers;
    std::array<juce::AudioBuffer<float>*, tta::kAngels> aux {};
    for (int a = 0; a < tta::kAngels; ++a)
        if (auto* bus = getBus (false, a + 1); bus != nullptr && bus->isEnabled() && bus->getNumberOfChannels() > 0)
        {
            auxBuffers[(size_t) a] = getBusBuffer (buffer, false, a + 1);
            aux[(size_t) a] = &auxBuffers[(size_t) a];
        }

    if (mainBus.getNumChannels() == 1)
    {
        // mono instrument track: render stereo into scratch and fold down
        if (monoScratch.getNumSamples() < n)
            monoScratch.setSize (2, n, false, false, true);
        juce::AudioBuffer<float> stereo (monoScratch.getArrayOfWritePointers(), 2, n);
        engine.process (stereo, midi, host, aux);
        mainBus.copyFrom (0, 0, stereo, 0, 0, n);
        mainBus.addFrom (0, 0, stereo, 1, 0, n);
        mainBus.applyGain (0.5f);
        return;
    }
    engine.process (mainBus, midi, host, aux);
}

// ------------------------------------------------------------------ programs = factory presets

int TuneTheAngelsProcessor::getNumPrograms()
{
    int n = 0;
    for (auto& p : presets.presets())
        n += p.factory ? 1 : 0;
    return std::max (1, n);
}

int TuneTheAngelsProcessor::getCurrentProgram() { return currentProgram; }

void TuneTheAngelsProcessor::setCurrentProgram (int index)
{
    if (presets.loadProgram (index))
        currentProgram = index;
}

const juce::String TuneTheAngelsProcessor::getProgramName (int index)
{
    int k = 0;
    for (auto& p : presets.presets())
        if (p.factory && k++ == index)
            return p.name;
    return "Init";
}

// ------------------------------------------------------------------ state

void TuneTheAngelsProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("version", TTA_VERSION_STRING, nullptr);
    state.setProperty ("tuning", engine.tuning.toText(), nullptr);
    state.removeChild (state.getChildWithName ("MIDILEARN"), nullptr);
    state.removeChild (state.getChildWithName ("PRESETS"), nullptr);
    state.removeChild (state.getChildWithName ("UI"), nullptr);
    state.appendChild (midiLearn.toValueTree(), nullptr);
    state.appendChild (presets.toValueTree(), nullptr);
    state.appendChild (uiState.createCopy(), nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, dest);
}

void TuneTheAngelsProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return;
    auto tree = juce::ValueTree::fromXml (*xml);
    const auto learn = tree.getChildWithName ("MIDILEARN");
    const auto pre = tree.getChildWithName ("PRESETS");
    const auto ui = tree.getChildWithName ("UI");
    tree.removeChild (learn, nullptr);
    tree.removeChild (pre, nullptr);
    tree.removeChild (ui, nullptr);
    // a parameter this project was saved without didn't exist yet: it gets its default
    for (auto* q : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (q))
            if (! tree.getChildWithProperty ("id", rp->paramID).isValid())
                rp->setValueNotifyingHost (rp->getDefaultValue());
    apvts.replaceState (tree);
    engine.tuning.fromText (tree.getProperty ("tuning").toString());
    midiLearn.fromValueTree (learn);
    presets.fromValueTree (pre);
    if (ui.isValid())
        uiState.copyPropertiesAndChildrenFrom (ui, nullptr);
    pushTexts();
    undo.clearUndoHistory();
}

juce::AudioProcessorEditor* TuneTheAngelsProcessor::createEditor() { return new TuneTheAngelsEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TuneTheAngelsProcessor(); }
