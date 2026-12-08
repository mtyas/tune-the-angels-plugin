#include "MidiLearn.h"

namespace tta
{
MidiLearn::MidiLearn (juce::AudioProcessor& p) : processor (p)
{
    for (auto* prm : processor.getParameters())
        params.push_back (dynamic_cast<juce::RangedAudioParameter*> (prm));
    scratch.ensureSize (4096);
}

int MidiLearn::indexOf (const juce::String& id) const
{
    for (size_t i = 0; i < params.size(); ++i)
        if (params[i] != nullptr && params[i]->getParameterID() == id)
            return (int) i;
    return -1;
}

void MidiLearn::startLearning (const juce::String& paramId) { learning = indexOf (paramId); }
void MidiLearn::cancelLearning() { learning = -1; }

juce::String MidiLearn::learningParam() const
{
    const int i = learning.load();
    return i >= 0 && params[(size_t) i] != nullptr ? params[(size_t) i]->getParameterID() : juce::String();
}

void MidiLearn::assign (int cc, int channel, int param, float mn, float mx)
{
    // one controller per parameter: drop the previous mapping of this parameter
    for (auto& s : slots)
        if (s.param.load() == param)
            s.param = -1;
    auto& s = slots[(size_t) cc];
    s.min = mn;
    s.max = mx;
    s.channel = channel;
    s.param = param;
}

void MidiLearn::clear (const juce::String& paramId)
{
    const int i = indexOf (paramId);
    for (auto& s : slots)
        if (s.param.load() == i)
            s.param = -1;
}

void MidiLearn::clearAll()
{
    for (auto& s : slots)
        s.param = -1;
}

std::vector<MidiLearn::Mapping> MidiLearn::mappings() const
{
    std::vector<Mapping> out;
    for (int cc = 0; cc < 128; ++cc)
    {
        const auto& s = slots[(size_t) cc];
        const int pi = s.param.load();
        if (pi >= 0 && params[(size_t) pi] != nullptr)
            out.push_back ({ cc, s.channel.load(), params[(size_t) pi]->getParameterID(), s.min.load(), s.max.load() });
    }
    return out;
}

juce::String MidiLearn::describe (const juce::String& paramId) const
{
    for (auto& m : mappings())
        if (m.paramId == paramId)
            return "CC " + juce::String (m.cc) + (m.channel > 0 ? " (ch " + juce::String (m.channel) + ")" : juce::String());
    return {};
}

void MidiLearn::setRange (const juce::String& paramId, float mn, float mx)
{
    const int i = indexOf (paramId);
    for (auto& s : slots)
        if (s.param.load() == i)
        {
            s.min = mn;
            s.max = mx;
        }
}

juce::ValueTree MidiLearn::toValueTree() const
{
    juce::ValueTree t ("MIDILEARN");
    for (auto& m : mappings())
    {
        juce::ValueTree c ("MAP");
        c.setProperty ("cc", m.cc, nullptr);
        c.setProperty ("channel", m.channel, nullptr);
        c.setProperty ("param", m.paramId, nullptr);
        c.setProperty ("min", m.min, nullptr);
        c.setProperty ("max", m.max, nullptr);
        t.appendChild (c, nullptr);
    }
    return t;
}

void MidiLearn::fromValueTree (const juce::ValueTree& t)
{
    clearAll();
    for (const auto& c : t)
    {
        const int cc = c.getProperty ("cc", -1);
        const int pi = indexOf (c.getProperty ("param").toString());
        if (cc >= 0 && cc < 128 && pi >= 0)
            assign (cc, (int) c.getProperty ("channel", 0), pi, (float) c.getProperty ("min", 0.0f), (float) c.getProperty ("max", 1.0f));
    }
}

bool MidiLearn::messageTick()
{
    Caught got {};
    bool changed = false;
    while (caught.pop (got))
    {
        const int pi = learning.exchange (-1);
        if (pi >= 0)
        {
            assign (got.first, 0, pi, 0.0f, 1.0f);
            changed = true;
        }
    }
    return changed;
}

void MidiLearn::process (juce::MidiBuffer& midi) noexcept
{
    bool anyMapped = learning.load() >= 0;
    for (auto& s : slots)
        anyMapped |= s.param.load (std::memory_order_relaxed) >= 0;
    if (! anyMapped)
        return;

    scratch.clear();
    for (const auto md : midi)
    {
        const auto msg = md.getMessage();
        if (! msg.isController())
        {
            scratch.addEvent (msg, md.samplePosition);
            continue;
        }
        const int cc = msg.getControllerNumber();
        // RPN/NRPN plumbing (pitch-bend range, MPE configuration) is never a knob: leave it to the engine
        if (cc == 6 || cc == 38 || (cc >= 96 && cc <= 101))
        {
            scratch.addEvent (msg, md.samplePosition);
            continue;
        }
        if (learning.load() >= 0 && cc != 64 && cc < 120)
        {
            caught.push ({ cc, msg.getChannel() });
            continue;
        }
        auto& s = slots[(size_t) cc];
        const int pi = s.param.load();
        const int ch = s.channel.load();
        if (pi < 0 || (ch > 0 && ch != msg.getChannel()))
        {
            scratch.addEvent (msg, md.samplePosition);
            continue;
        }
        if (auto* prm = params[(size_t) pi])
        {
            const float v = (float) msg.getControllerValue() / 127.0f;
            const float mn = s.min.load(), mx = s.max.load();
            prm->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, mn + (mx - mn) * v));
        }
    }
    midi.swapWith (scratch);
}
} // namespace tta
