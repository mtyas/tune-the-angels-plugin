// Parameter IDs, the automatable parameter layout and the angels' factory voicing.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Common.h"

namespace tta
{
namespace pid
{
    // performance
    inline constexpr const char* mode = "mode";
    inline constexpr const char* alloc = "alloc";
    inline constexpr const char* steal = "steal";
    inline constexpr const char* legato = "legato";
    inline constexpr const char* glide = "glide";
    inline constexpr const char* chordWindow = "chordWindow";
    inline constexpr const char* lyricAdvance = "lyricAdvance";
    inline constexpr const char* bendRange = "bendRange";
    inline constexpr const char* mpe = "mpe";
    inline constexpr const char* mpeBendRange = "mpeBendRange";
    inline constexpr const char* slideTarget = "slideTarget";
    inline constexpr const char* slideAmt = "slideAmt";
    inline constexpr const char* vibrato = "vibrato";
    inline constexpr const char* modVibrato = "modVibrato";
    inline constexpr const char* pressureAmt = "pressureAmt";
    inline constexpr const char* velSens = "velSens";
    inline constexpr const char* keyswitch = "keyswitch";
    inline constexpr const char* ksBase = "ksBase";
    inline constexpr const char* rangeFold = "rangeFold";
    inline constexpr const char* speechRate = "speechRate";
    // tuning
    inline constexpr const char* transpose = "transpose";
    inline constexpr const char* fineTune = "fineTune";
    inline constexpr const char* a4 = "a4";
    // engine
    inline constexpr const char* brilliance = "brilliance";
    inline constexpr const char* quality = "quality";
    inline constexpr const char* multicore = "multicore";
    // mix and effects
    inline constexpr const char* masterVol = "masterVol";
    inline constexpr const char* width = "width";
    inline constexpr const char* reverbLevel = "reverbLevel";
    inline constexpr const char* reverbMix = "reverbMix";
    inline constexpr const char* shimmer = "shimmer";
    inline constexpr const char* ensemble = "ensemble";
    inline constexpr const char* warmth = "warmth";
    inline constexpr const char* silk = "silk";
    inline constexpr const char* comp = "comp";
    inline constexpr const char* limiter = "limiter";
    inline constexpr const char* experience = "experience";
    inline constexpr const char* bloom = "bloom";
    inline constexpr const char* growth = "growth";
    inline constexpr const char* harmonyFx = "harmonyFx";
    inline constexpr const char* festiveVol = "festiveVol";
    inline constexpr const char* backing = "backing";
    inline constexpr const char* backingVol = "backingVol";
    // auto harmony
    inline constexpr const char* harmony = "harmony";
    inline constexpr const char* harmonyKey = "harmonyKey";
    inline constexpr const char* harmonyScale = "harmonyScale";

    // per angel, prefixed a1_ .. a4_
    inline constexpr const char* on = "on";
    inline constexpr const char* vol = "vol";
    inline constexpr const char* pan = "pan";
    inline constexpr const char* mute = "mute";
    inline constexpr const char* solo = "solo";
    inline constexpr const char* vowel = "vowel";
    inline constexpr const char* breath = "breath";
    inline constexpr const char* purity = "purity";
    inline constexpr const char* grace = "grace";
    inline constexpr const char* detune = "detune";
    inline constexpr const char* octave = "octave";
    inline constexpr const char* female = "female";
    inline constexpr const char* child = "child";
    inline constexpr const char* low = "low";
    inline constexpr const char* high = "high";
    inline constexpr const char* chan = "chan";
} // namespace pid

juce::String angelParam (int angel, const char* name);



const juce::StringArray& modeNames();
const juce::StringArray& allocNames();
const juce::StringArray& allocDescriptions();
const juce::StringArray& stealNames();
const juce::StringArray& advanceNames();
const juce::StringArray& reverbStageNames();
const juce::StringArray& mpeNames();
const juce::StringArray& slideNames();
const juce::StringArray& harmonyNames();
const juce::StringArray& keyNames();
const juce::StringArray& scaleNames();

/** Settings that describe the player's controller rather than the sound (MPE): presets leave them alone. */
bool isControllerSetting (const juce::String& paramId);

struct AngelInfo
{
    const char* name;
    const char* role;
    juce::uint32 colour;
    float vowel, breath, purity, grace;
    float female, child;
    int low, high;
    float pan;
};

const std::array<AngelInfo, kAngels>& angelInfos();

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

/** Cached raw parameter pointers for the audio thread. */
struct ParamRefs
{
    explicit ParamRefs (juce::AudioProcessorValueTreeState&);

    std::atomic<float>* get (const juce::String& id) const;

    std::atomic<float>*mode, *alloc, *steal, *legato, *glide, *chordWindow, *lyricAdvance, *bendRange, *mpe, *mpeBendRange, *slideTarget, *slideAmt, *vibrato, *modVibrato,
        *pressureAmt, *velSens, *keyswitch, *ksBase, *rangeFold, *speechRate, *transpose, *fineTune, *a4, *brilliance, *quality,
        *multicore, *masterVol, *width, *reverbLevel, *reverbMix, *shimmer, *ensemble, *warmth, *silk, *comp, *limiter, *experience, *bloom, *growth, *harmonyFx,
        *festiveVol, *backing, *backingVol, *harmony, *harmonyKey, *harmonyScale;

    struct Angel
    {
        std::atomic<float>*on, *vol, *pan, *mute, *solo, *vowel, *breath, *purity, *grace, *detune, *octave, *female, *child, *low,
            *high, *chan;
    };
    std::array<Angel, kAngels> angels {};

private:
    juce::AudioProcessorValueTreeState& state;
};
} // namespace tta
