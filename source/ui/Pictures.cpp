#include "Pictures.h"
#include "../dsp/Biquad.h"
#include "../dsp/CathedralReverb.h"

namespace tta
{
namespace
{
    juce::String noteText (int n) { return juce::MidiMessage::getMidiNoteName (juce::jlimit (0, 127, n), true, true, 4); }

    void drawGround (juce::Graphics& g, juce::Rectangle<int> r)
    {
        g.setColour (Colours::well);
        g.fillRoundedRectangle (r.toFloat(), 6.0f);
    }

    void drawHandle (juce::Graphics& g, juce::Point<float> p, juce::Colour c, bool hot, float r = 6.0f)
    {
        if (hot)
        {
            g.setColour (c.withAlpha (0.22f));
            g.fillEllipse (juce::Rectangle<float> (r * 3.6f, r * 3.6f).withCentre (p));
        }
        g.setColour (c);
        g.fillEllipse (juce::Rectangle<float> (r * 2, r * 2).withCentre (p));
        g.setColour (Colours::well);
        g.drawEllipse (juce::Rectangle<float> (r * 2, r * 2).withCentre (p), 1.5f);
    }

    void small (juce::Graphics& g, const juce::String& s, juce::Rectangle<float> r, juce::Justification j, juce::Colour c = Colours::textDim, float size = 12.0f)
    {
        g.setColour (c);
        g.setFont (juce::FontOptions (size));
        g.drawText (s, r, j, false);
    }
} // namespace

// ====================================================================== the shared behaviour

void Picture::refresh()
{
    now.clear();
    collect (now);
    bool same = now.size() == shown.size();
    for (size_t i = 0; same && i < now.size(); ++i)
        same = std::abs (now[i] - shown[i]) < 0.002f;
    if (! same)
    {
        shown = now;
        repaint();
    }
}

float Picture::plain (const juce::String& id) const { return ui.apvts().getRawParameterValue (id)->load(); }

float Picture::norm (const juce::String& id) const
{
    auto* p = ui.param (id);
    return p != nullptr ? p->getValue() : 0.0f;
}

void Picture::setNorm (const juce::String& id, float v)
{
    if (auto* p = ui.param (id))
        p->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, v));
}

void Picture::setPlain (const juce::String& id, float v)
{
    if (auto* p = ui.param (id))
        p->setValueNotifyingHost (p->convertTo0to1 (juce::jlimit (p->getNormalisableRange().start, p->getNormalisableRange().end, v)));
}

void Picture::mouseDown (const juce::MouseEvent& e)
{
    const auto ids = grab (e.position, ! e.mods.isPopupMenu());
    if (ids.isEmpty())
        return;
    if (e.mods.isPopupMenu())
    {
        ParamMenu::show (*this, ui, ids);
        return;
    }
    last = e.position;
    total = {};
    held = ids;
    for (auto& id : held)
        if (auto* p = ui.param (id))
            p->beginChangeGesture();
    pressed();
    repaint();
}

void Picture::mouseDrag (const juce::MouseEvent& e)
{
    if (held.isEmpty())
        return;
    total += (e.position - last) * (e.mods.isShiftDown() ? 0.15f : 1.0f);
    last = e.position;
    if (e.getDistanceFromDragStart() > 1)
        dragged (total);
    repaint();
}

void Picture::mouseUp (const juce::MouseEvent&)
{
    for (auto& id : held)
        if (auto* p = ui.param (id))
            p->endChangeGesture();
    held.clear();
    repaint();
}

void Picture::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
        return;
    const auto ids = grab (e.position, true);
    for (auto& id : ids)
        if (auto* p = ui.param (id))
            p->beginChangeGesture();
    for (auto& id : ids)
        if (auto* p = ui.param (id))
        {
            p->setValueNotifyingHost (p->getDefaultValue());
            p->endChangeGesture();
        }
}

// ====================================================================== the voice maps

VoicePad::VoicePad (Ui& u, Axis x, Axis y) : Picture (u), across (x), up (y), isVowel (juce::String (x.id) == pid::vowel)
{
    setTooltip (juce::String (across.name) + " (left and right) and " + juce::String (up.name).toLowerCase()
                + " (up and down). Drag anywhere; the lit area is where the voice is healthy. Shift: fine, double-click: default.");
    setMouseCursor (juce::MouseCursor::CrosshairCursor);
}

void VoicePad::setAngel (int a)
{
    if (a == angel)
        return;
    angel = a;
    map = {};
    repaint();
}

juce::Rectangle<float> VoicePad::area() const { return getLocalBounds().toFloat().withTrimmedTop (20.0f).withTrimmedBottom (18.0f).reduced (2.0f, 0.0f); }

juce::Point<float> VoicePad::toPoint (float x, float y) const
{
    const auto r = area().reduced (9.0f);
    return { r.getX() + x * r.getWidth(), r.getBottom() - y * r.getHeight() };
}

void VoicePad::collect (std::vector<float>& v)
{
    const auto& an = ui.snap.angels[(size_t) angel];
    for (int a = 0; a < kAngels; ++a)
        for (auto* x : { &across, &up })
            v.push_back (norm (angelParam (a, x->id)));
    v.push_back (an.voiced ? 1.0f : 0.0f);
    v.push_back (std::floor (juce::jmin (1.0f, an.level * 10.0f) * 20.0f));
    v.push_back (an.voiced && an.slide != 0.0f ? an.vowel : 0.0f);
}

juce::StringArray VoicePad::grab (juce::Point<float> p, bool pressed)
{
    if (! area().contains (p))
        return {};
    if (pressed)
    {
        const auto r = area().reduced (9.0f);
        const auto dot = toPoint (norm (id (across)), norm (id (up)));
        start = p.getDistanceFrom (dot) < 16.0f ? juce::Point<float> (norm (id (across)), norm (id (up)))
                                                : juce::Point<float> ((p.x - r.getX()) / r.getWidth(), (r.getBottom() - p.y) / r.getHeight());
    }
    return { id (across), id (up) };
}

void VoicePad::dragged (juce::Point<float> d)
{
    const auto r = area().reduced (9.0f);
    setNorm (id (across), start.x + d.x / r.getWidth());
    setNorm (id (up), start.y - d.y / r.getHeight());
}

void VoicePad::paint (juce::Graphics& g)
{
    const auto r = area();
    const auto c = Colours::angel (angel);
    const auto health = [] (const Axis& a, float v) {
        const float d = v < a.low ? a.low - v : (v > a.high ? v - a.high : 0.0f);
        return juce::jlimit (0.0f, 1.0f, 1.0f - d / a.falloff);
    };
    if (! map.isValid())
    {
        map = juce::Image (juce::Image::ARGB, 64, 48, true);
        juce::Image::BitmapData px (map, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < 48; ++y)
            for (int x = 0; x < 64; ++x)
                px.setPixelColour (x, y, Colours::well.interpolatedWith (c, 0.03f + 0.20f * health (across, x / 63.0f) * health (up, 1.0f - y / 47.0f)));
    }
    {
        juce::Graphics::ScopedSaveState save (g);
        juce::Path clip;
        clip.addRoundedRectangle (r, 6.0f);
        g.reduceClipRegion (clip);
        g.drawImage (map, r);
    }
    // the name and value of each axis
    const float vx = norm (id (across)), vy = norm (id (up));
    const auto caption = [&] (const Axis& a, float v, juce::Rectangle<float> box, juce::Justification j) {
        const float h = health (a, v);
        small (g, juce::String (a.name) + "  " + juce::String (juce::roundToInt (v * 100.0f)) + "%", box, j,
               h > 0.65f ? Colours::text : Colours::warn, 13.0f);
    };
    const auto top = getLocalBounds().toFloat().removeFromTop (18.0f).reduced (4.0f, 0.0f);
    caption (across, vx, top, juce::Justification::centredLeft);
    caption (up, vy, top, juce::Justification::centredRight);

    // words along the edges
    const auto foot = getLocalBounds().toFloat().removeFromBottom (16.0f);
    if (isVowel)
    {
        static const std::pair<float, const char*> stops[] = { { 0.20f, "Oo" }, { 0.39f, "Oh" }, { 0.58f, "Ah" }, { 0.74f, "Eh" }, { 0.88f, "Ee" } };
        for (auto& [at, word] : stops)
        {
            const float x = toPoint (at, 0).x;
            g.setColour (Colours::line.withAlpha (0.6f));
            g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
            small (g, word, foot.withX (x - 20.0f).withWidth (40.0f), juce::Justification::centred, std::abs (vx - at) < 0.09f ? c : Colours::textDim);
        }
    }
    else
    {
        small (g, across.lowWord, foot.reduced (4.0f, 0.0f), juce::Justification::centredLeft);
        small (g, across.highWord, foot.reduced (4.0f, 0.0f), juce::Justification::centredRight);
    }
    small (g, up.highWord, r.reduced (7.0f, 4.0f).removeFromTop (14.0f), juce::Justification::centredLeft, Colours::textDim.withAlpha (0.75f), 11.0f);
    small (g, up.lowWord, r.reduced (7.0f, 4.0f).removeFromBottom (14.0f), juce::Justification::centredLeft, Colours::textDim.withAlpha (0.75f), 11.0f);

    // the other angels, for comparison
    for (int a = 0; a < kAngels; ++a)
        if (a != angel)
        {
            const auto p = toPoint (norm (angelParam (a, across.id)), norm (angelParam (a, up.id)));
            g.setColour (Colours::angel (a).withAlpha (0.45f));
            g.drawEllipse (juce::Rectangle<float> (7, 7).withCentre (p), 1.2f);
        }

    const auto p = toPoint (vx, vy);
    g.setColour (c.withAlpha (0.25f));
    g.drawVerticalLine ((int) p.x, r.getY(), r.getBottom());
    g.drawHorizontalLine ((int) p.y, r.getX(), r.getRight());

    // singing: a halo that follows the loudness, and where the finger's slide has taken the vowel
    const auto& an = ui.snap.angels[(size_t) angel];
    if (an.voiced)
    {
        const float s = 18.0f + 22.0f * juce::jmin (1.0f, an.level * 10.0f);
        auto at = p;
        if (isVowel && std::abs (an.vowel - vx) > 0.005f)
        {
            at = toPoint (an.vowel, vy);
            g.setColour (c.withAlpha (0.7f));
            g.drawLine ({ p, at }, 1.5f);
            g.drawEllipse (juce::Rectangle<float> (12, 12).withCentre (at), 2.0f);
        }
        g.setColour (c.withAlpha (0.22f));
        g.fillEllipse (juce::Rectangle<float> (s, s).withCentre (at));
    }
    drawHandle (g, p, c.brighter (0.15f), isHeld() || isMouseOver(), 7.0f);
}

// ====================================================================== the ranges

namespace
{
    constexpr float kFirstKey = 21.0f, kKeyCount = 88.0f;
}

RangeStrip::RangeStrip (Ui& u, int angel) : Picture (u), only (angel)
{
    setTooltip ("The keys each angel takes. Drag an end, or the middle to move the whole range. "
                "Ranges count in the Tessitura and Key split allocations, and when notes are folded into range.");
}

void RangeStrip::setAngel (int a)
{
    if (only < 0 || a == only)
        return;
    only = a;
    repaint();
}

juce::Rectangle<float> RangeStrip::keys() const
{
    auto r = getLocalBounds().toFloat();
    if (only < 0)
        r.removeFromLeft (78.0f);
    return r.removeFromBottom (24.0f).reduced (4.0f, 0.0f);
}

float RangeStrip::xOf (float note) const
{
    const auto k = keys();
    return k.getX() + (note - kFirstKey) / kKeyCount * k.getWidth();
}

juce::Rectangle<float> RangeStrip::bar (int r) const
{
    const int a = angelOf (r);
    const float lo = plain (angelParam (a, pid::low)), hi = plain (angelParam (a, pid::high));
    const float h = ((float) getHeight() - 28.0f) / (float) rows();
    const float x0 = xOf (juce::jlimit (kFirstKey, 107.0f, juce::jmin (lo, hi))), x1 = xOf (juce::jlimit (22.0f, 109.0f, juce::jmax (lo, hi) + 1.0f));
    return { x0, h * (float) r + 2.0f, juce::jmax (6.0f, x1 - x0), h - 4.0f };
}

RangeStrip::Part RangeStrip::partAt (juce::Point<float> p, int& r) const
{
    const float h = ((float) getHeight() - 28.0f) / (float) rows();
    r = juce::jlimit (0, rows() - 1, (int) (p.y / juce::jmax (1.0f, h)));
    const auto b = bar (r);
    const float reach = juce::jmin (9.0f, b.getWidth() * 0.3f);
    if (std::abs (p.x - b.getX()) <= reach || (p.x < b.getX() && p.x > b.getX() - 14.0f))
        return Low;
    if (std::abs (p.x - b.getRight()) <= reach || (p.x > b.getRight() && p.x < b.getRight() + 14.0f))
        return High;
    return b.expanded (0, 4).contains (p) ? Both : None;
}

void RangeStrip::mouseMove (const juce::MouseEvent& e)
{
    int r = 0;
    const auto over = partAt (e.position, r);
    setMouseCursor (over == None ? juce::MouseCursor::NormalCursor : (over == Both ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::LeftRightResizeCursor));
}

void RangeStrip::collect (std::vector<float>& v)
{
    for (int r = 0; r < rows(); ++r)
    {
        const int a = angelOf (r);
        const auto& an = ui.snap.angels[(size_t) a];
        v.push_back (plain (angelParam (a, pid::low)));
        v.push_back (plain (angelParam (a, pid::high)));
        v.push_back (an.voiced ? std::round (an.pitch * 4.0f) : -1.0f);
        v.push_back (an.enabled ? 1.0f : 0.0f);
    }
    v.push_back ((float) ui.selected);
    v.push_back (plain (pid::alloc));
    v.push_back (plain (pid::rangeFold));
}

juce::StringArray RangeStrip::grab (juce::Point<float> p, bool pressed)
{
    int r = 0;
    const auto over = partAt (p, r);
    const int a = angelOf (r);
    if (pressed)
    {
        part = over;
        row = r;
        startLow = (int) plain (angelParam (a, pid::low));
        startHigh = (int) plain (angelParam (a, pid::high));
        if (startLow > startHigh)
            std::swap (startLow, startHigh);
        if (only < 0 && ui.selectAngel)
            ui.selectAngel (a);
    }
    if (over == None && pressed)
        return {};
    if (over == Low)
        return { angelParam (a, pid::low) };
    if (over == High)
        return { angelParam (a, pid::high) };
    return { angelParam (a, pid::low), angelParam (a, pid::high) };
}

void RangeStrip::dragged (juce::Point<float> d)
{
    const int by = juce::roundToInt (d.x / keys().getWidth() * kKeyCount);
    const int a = angelOf (row);
    int lo = startLow, hi = startHigh;
    if (part == Low)
        lo = juce::jlimit (21, hi, lo + by);
    else if (part == High)
        hi = juce::jlimit (lo, 108, hi + by);
    else
    {
        const int move = juce::jlimit (juce::jmin (0, 21 - lo), juce::jmax (0, 108 - hi), by);
        lo += move;
        hi += move;
    }
    if (part != High)
        setPlain (angelParam (a, pid::low), (float) lo);
    if (part != Low)
        setPlain (angelParam (a, pid::high), (float) hi);
}

void RangeStrip::paint (juce::Graphics& g)
{
    const auto k = keys();
    const auto mode = (AllocMode) (int) plain (pid::alloc);
    const bool used = mode == AllocMode::Tessitura || mode == AllocMode::KeySplit || plain (pid::rangeFold) > 0.5f;
    g.setColour (Colours::well);
    g.fillRoundedRectangle (k.withTop (0.0f).withBottom (k.getBottom()), 5.0f);

    // a small piano with every C named
    const float w = k.getWidth() / kKeyCount;
    const auto white = k.withHeight (12.0f);
    g.setColour (Colours::textDim.withAlpha (0.55f));
    g.fillRect (white);
    g.setColour (Colours::well);
    for (int n = 21; n <= 108; ++n)
        if (juce::MidiMessage::isMidiNoteBlack (n))
            g.fillRect (xOf ((float) n), white.getY(), w, 8.0f);
    for (int n = 24; n <= 108; n += 12)
    {
        const float x = xOf ((float) n);
        g.setColour (Colours::line.withAlpha (0.7f));
        g.drawVerticalLine ((int) x, 0.0f, white.getY());
        small (g, noteText (n), { x - 4.0f, white.getBottom(), 30.0f, 12.0f }, juce::Justification::centredLeft, Colours::textDim, 10.0f);
    }

    for (int r = 0; r < rows(); ++r)
    {
        const int a = angelOf (r);
        const auto& an = ui.snap.angels[(size_t) a];
        const auto c = Colours::angel (a);
        const bool sel = only >= 0 || ui.selected == a;
        const auto b = bar (r);
        const float dim = used && an.enabled ? 1.0f : 0.5f;
        if (only < 0)
            small (g, angelInfos()[(size_t) a].name, { 0.0f, b.getY(), 76.0f, b.getHeight() }, juce::Justification::centredLeft, sel ? c : Colours::textDim, 13.0f);
        g.setColour (c.withAlpha ((sel ? 0.42f : 0.26f) * dim));
        g.fillRoundedRectangle (b, 4.0f);
        g.setColour (c.withAlpha (dim));
        g.fillRoundedRectangle (b.withWidth (3.0f), 1.5f);
        g.fillRoundedRectangle (b.withLeft (b.getRight() - 3.0f), 1.5f);
        const int lo = (int) plain (angelParam (a, pid::low)), hi = (int) plain (angelParam (a, pid::high));
        if (b.getHeight() >= 12.0f && b.getWidth() > 64.0f)
        {
            small (g, noteText (juce::jmin (lo, hi)), b.reduced (8.0f, 0.0f), juce::Justification::centredLeft, Colours::text.withAlpha (dim));
            small (g, noteText (juce::jmax (lo, hi)), b.reduced (8.0f, 0.0f), juce::Justification::centredRight, Colours::text.withAlpha (dim));
        }
        if (an.voiced)
        {
            const float x = xOf (juce::jlimit (kFirstKey, 108.0f, an.pitch) + 0.5f);
            g.setColour (Colours::text);
            g.fillRoundedRectangle (x - 2.0f, b.getY() - 1.0f, 4.0f, b.getHeight() + 2.0f, 2.0f);
        }
    }
}

// ====================================================================== the stage plan

StagePlan::StagePlan (Ui& u) : Picture (u)
{
    setTooltip ("The choir from above. Drag an angel: left and right is the pan, nearer the front is louder. Shift: fine, double-click: default.");
}

juce::Rectangle<float> StagePlan::area() const { return getLocalBounds().toFloat().reduced (30.0f, 0.0f).withTrimmedTop (20.0f).withTrimmedBottom (34.0f); }

juce::Point<float> StagePlan::place (int a) const
{
    const auto r = area();
    const float pan = plain (angelParam (a, pid::pan)), v = norm (angelParam (a, pid::vol));
    const float reach = (0.55f + 0.45f * v) * 0.5f * r.getWidth(); // the stage opens towards the audience
    return { r.getCentreX() + pan * reach, r.getY() + v * r.getHeight() };
}

void StagePlan::collect (std::vector<float>& v)
{
    for (int a = 0; a < kAngels; ++a)
    {
        const auto& an = ui.snap.angels[(size_t) a];
        v.push_back (norm (angelParam (a, pid::pan)));
        v.push_back (norm (angelParam (a, pid::vol)));
        v.push_back (an.audible ? 1.0f : 0.0f);
        v.push_back (std::floor (juce::jmin (1.0f, an.level * 10.0f) * 20.0f));
    }
    v.push_back ((float) ui.selected);
}

juce::StringArray StagePlan::grab (juce::Point<float> p, bool pressed)
{
    int best = 0;
    float distance = 1e9f;
    for (int a = 0; a < kAngels; ++a)
        if (const float d = p.getDistanceFrom (place (a)); d < distance)
        {
            distance = d;
            best = a;
        }
    if (distance > 44.0f)
        return {};
    if (pressed)
    {
        angel = best;
        start = { plain (angelParam (best, pid::pan)), norm (angelParam (best, pid::vol)) };
        if (ui.selectAngel)
            ui.selectAngel (best);
    }
    return { angelParam (best, pid::pan), angelParam (best, pid::vol) };
}

void StagePlan::dragged (juce::Point<float> d)
{
    const auto r = area();
    const float v = juce::jlimit (0.0f, 1.0f, start.y + d.y / r.getHeight());
    const float reach = (0.55f + 0.45f * v) * 0.5f * r.getWidth();
    float pan = start.x + d.x / reach;
    if (std::abs (pan) < 0.02f)
        pan = 0.0f; // the middle is easy to find
    setPlain (angelParam (angel, pid::pan), pan);
    setNorm (angelParam (angel, pid::vol), v);
}

void StagePlan::paint (juce::Graphics& g)
{
    drawGround (g, getLocalBounds());
    const auto r = area();
    const auto edge = [&] (float v, float pan) { return juce::Point<float> (r.getCentreX() + pan * (0.55f + 0.45f * v) * 0.5f * r.getWidth(), r.getY() + v * r.getHeight()); };
    juce::Path floor;
    floor.startNewSubPath (edge (0, -1.0f));
    floor.lineTo (edge (0, 1.0f));
    floor.lineTo (edge (1, 1.0f));
    floor.quadraticTo (r.getCentreX(), r.getBottom() + 24.0f, edge (1, -1.0f).x, edge (1, -1.0f).y);
    floor.closeSubPath();
    g.setColour (Colours::panelHi.withAlpha (0.55f));
    g.fillPath (floor);
    g.setColour (Colours::line);
    g.strokePath (floor, juce::PathStrokeType (1.0f));
    for (const float pan : { -0.5f, 0.0f, 0.5f })
        g.drawLine ({ edge (0, pan), edge (1, pan) }, 0.7f);
    const float unity = 1.0f / 1.15f; // 100 % volume
    g.drawLine ({ edge (unity, -1.0f), edge (unity, 1.0f) }, 0.7f);

    small (g, "back: quieter", getLocalBounds().toFloat().removeFromTop (18.0f), juce::Justification::centred, Colours::textDim, 11.0f);
    const auto foot = getLocalBounds().toFloat().removeFromBottom (16.0f).reduced (8.0f, 0.0f);
    small (g, "L", foot, juce::Justification::centredLeft);
    small (g, "R", foot, juce::Justification::centredRight);
    small (g, "front: louder", foot, juce::Justification::centred, Colours::textDim, 11.0f);

    for (int i = 0; i < kAngels; ++i)
    {
        const int a = i == kAngels - 1 ? ui.selected : (i >= ui.selected ? i + 1 : i); // the chosen one on top
        const auto& an = ui.snap.angels[(size_t) a];
        const auto c = Colours::angel (a).withMultipliedAlpha (an.audible ? 1.0f : 0.35f);
        const auto p = place (a);
        if (an.voiced)
        {
            const float s = 26.0f + 34.0f * juce::jmin (1.0f, an.level * 10.0f);
            g.setColour (c.withMultipliedAlpha (0.2f));
            g.fillEllipse (juce::Rectangle<float> (s, s).withCentre (p));
        }
        drawHandle (g, p, c, ui.selected == a, 9.0f);
        const bool moving = isHeld() && angel == a;
        auto label = juce::String (angelInfos()[(size_t) a].name);
        if (moving)
            label = ui.param (angelParam (a, pid::pan))->getCurrentValueAsText() + "   " + ui.param (angelParam (a, pid::vol))->getCurrentValueAsText() + "%";
        small (g, label, { p.x - 50.0f, p.y + 10.0f, 100.0f, 15.0f }, juce::Justification::centred, moving || ui.selected == a ? Colours::text : Colours::textDim);
    }
}

// ====================================================================== the cathedral

ReverbPicture::ReverbPicture (Ui& u) : Picture (u)
{
    setTooltip ("How long the building rings. Drag left or right for a smaller or larger one, up or down for how much of it you hear. "
                "Shift: fine, double-click: default.");
    setMouseCursor (juce::MouseCursor::UpDownLeftRightResizeCursor);
}

juce::Rectangle<float> ReverbPicture::area() const { return getLocalBounds().toFloat().reduced (12.0f, 0.0f).withTrimmedTop (32.0f).withTrimmedBottom (20.0f); }
float ReverbPicture::xOf (double t) const { return area().getX() + area().getWidth() * (float) std::pow (juce::jlimit (0.0, 1.0, t / 20.0), 0.55); }
double ReverbPicture::secondsAt (float x) const { return 20.0 * std::pow (juce::jlimit (0.0, 1.0, (double) ((x - area().getX()) / area().getWidth())), 1.0 / 0.55); }
float ReverbPicture::yOf (double wet) const { return area().getBottom() - area().getHeight() * (float) std::sqrt (juce::jlimit (0.0, 1.0, wet / 1.2)); }

void ReverbPicture::collect (std::vector<float>& v)
{
    v.push_back (plain (pid::reverbLevel) * 0.1f);
    v.push_back (plain (pid::reverbMix));
    v.push_back (plain (pid::shimmer));
    const float target = juce::jmin (1.0f, juce::jmax (ui.snap.peakL, ui.snap.peakR) * 2.0f);
    glow += (target - glow) * (target > glow ? 0.5f : 0.06f);
    v.push_back (std::round (glow * 30.0f));
    v.push_back (ui.snap.fun && plain (pid::bloom) > 0.5f ? std::round ((float) ui.snap.harmony.proximity * 40.0f) : 0.0f);
}

juce::StringArray ReverbPicture::grab (juce::Point<float>, bool pressed)
{
    if (pressed)
    {
        startX = xOf (reverbStage ((int) plain (pid::reverbLevel)).rt60);
        startMix = plain (pid::reverbMix);
    }
    return { pid::reverbLevel, pid::reverbMix };
}

void ReverbPicture::dragged (juce::Point<float> d)
{
    const double wanted = secondsAt (startX + d.x);
    int best = 0;
    for (int i = 1; i <= 12; ++i)
        if (std::abs (std::log (reverbStage (i).rt60 / wanted)) < std::abs (std::log (reverbStage (best).rt60 / wanted)))
            best = i;
    setPlain (pid::reverbLevel, (float) best);
    setPlain (pid::reverbMix, startMix - d.y / area().getHeight() * 2.0f);
}

void ReverbPicture::paint (juce::Graphics& g)
{
    drawGround (g, getLocalBounds());
    const auto r = area();
    const auto st = reverbStage ((int) plain (pid::reverbLevel));
    const double wet = st.wetMix * plain (pid::reverbMix), pre = st.preDelayMs / 1000.0;
    for (const double t : { 0.1, 0.5, 1.0, 2.0, 5.0, 10.0, 20.0 })
    {
        const float x = xOf (t);
        g.setColour (Colours::line.withAlpha (0.5f));
        g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
        small (g, t < 1.0 ? juce::String (t, 1) + " s" : juce::String ((int) t) + " s", { x - 32.0f, r.getBottom() + 3.0f, 30.0f, 14.0f }, juce::Justification::centredRight, Colours::textDim, 11.0f);
    }
    const auto tail = [&] (double level) {
        juce::Path p;
        p.startNewSubPath (xOf (pre), r.getBottom());
        p.lineTo (xOf (pre), yOf (level));
        for (int i = 1; i <= 90; ++i)
        {
            const double t = pre + (st.rt60 * 1.1 - pre) * std::pow (i / 90.0, 1.8);
            p.lineTo (xOf (t), yOf (level * std::pow (10.0, -3.0 * (t - pre) / st.rt60)));
        }
        return p;
    };
    // the harmony's bloom in Fun mode raises the tail by itself
    const double bloom = ui.snap.fun && plain (pid::bloom) > 0.5f ? ui.snap.harmony.proximity : 0.0;
    if (bloom > 0.02 && wet > 0.0)
    {
        g.setColour (Colours::gold.withAlpha (0.5f));
        g.strokePath (tail (wet + bloom * bloom * 0.2 / 0.72), juce::PathStrokeType (1.2f));
    }
    auto body = tail (wet);
    auto fill = body;
    fill.lineTo (xOf (pre), r.getBottom());
    fill.closeSubPath();
    g.setGradientFill (juce::ColourGradient (Colours::gold.withAlpha (0.16f + 0.24f * glow), r.getX(), 0, Colours::gold.withAlpha (0.03f), xOf (st.rt60), 0, false));
    g.fillPath (fill);
    // the first echoes off the walls (as CathedralReverb.cpp places them)
    const int early = 18 + juce::jmin (16, st.level * 2);
    g.setColour (Colours::gold.withAlpha (0.35f));
    for (int i = 0; i < early; ++i)
    {
        const double t = pre + (4.0 + std::pow ((double) i / early, 1.55) * (45.0 + st.level * 14.0)) / 1000.0;
        g.drawVerticalLine ((int) xOf (t), yOf (wet * (0.95 - 0.4 * i / early)), r.getBottom());
    }
    // shimmer: the high, singing part of the tail
    const double shimmer = st.shimmerMix * plain (pid::shimmer) * 0.24 * 2.0;
    if (shimmer > 0.001)
    {
        g.setColour (Colours::angel (0).withAlpha (0.8f));
        juce::Path dashed;
        const float dashes[] = { 5.0f, 4.0f };
        juce::PathStrokeType (1.3f).createDashedStroke (dashed, tail (shimmer), dashes, 2);
        g.fillPath (dashed);
    }
    g.setColour (Colours::gold);
    g.strokePath (body, juce::PathStrokeType (1.8f));

    const auto head = getLocalBounds().toFloat().removeFromTop (26.0f).reduced (12.0f, 0.0f);
    small (g, "Rings for " + juce::String (st.rt60, 1) + " s", head, juce::Justification::centredRight, Colours::text, 13.0f);
    small (g, "first echo after " + juce::String (juce::roundToInt (st.preDelayMs)) + " ms", head, juce::Justification::centredLeft, Colours::textDim, 12.0f);
    const bool hot = isHeld() || isMouseOver();
    drawHandle (g, { xOf (pre), yOf (wet) }, Colours::gold, hot);
    drawHandle (g, { xOf (st.rt60), r.getBottom() }, Colours::gold, hot);
}

// ====================================================================== the tone

TonePicture::TonePicture (Ui& u) : Picture (u)
{
    setTooltip ("The master tone. Drag the left handle for Warmth (below 180 Hz) and the right one for Silk (above 4.4 kHz). "
                "The gentle fall at the top is part of the choir's sound. Shift: fine, double-click: default.");
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
}

juce::Rectangle<float> TonePicture::area() const { return getLocalBounds().toFloat().withTrimmedBottom (16.0f).withTrimmedLeft (28.0f).withTrimmedRight (8.0f).withTrimmedTop (6.0f); }
float TonePicture::xOf (double hz) const { return area().getX() + area().getWidth() * (float) (std::log (hz / 40.0) / std::log (16000.0 / 40.0)); }
float TonePicture::yOf (double db) const { return juce::jmap ((float) juce::jlimit (-18.0, 9.0, db), 9.0f, -18.0f, area().getY(), area().getBottom()); }

double TonePicture::curveAt (double hz) const
{
    Biquad warm, silk, lp;
    warm.set (Biquad::Type::Lowshelf, 48000, 180, 0, plain (pid::warmth)); // as in MasterBus.cpp
    silk.set (Biquad::Type::Highshelf, 48000, 4400, 0, plain (pid::silk));
    lp.set (Biquad::Type::Lowpass, 48000, 6200, 0.58);
    return warm.gainDbAt (hz, 48000) + silk.gainDbAt (hz, 48000) + lp.gainDbAt (hz, 48000);
}

void TonePicture::collect (std::vector<float>& v)
{
    v.push_back (plain (pid::warmth));
    v.push_back (plain (pid::silk));
}

juce::StringArray TonePicture::grab (juce::Point<float> p, bool pressed)
{
    const juce::String id = p.x < xOf (900.0) ? pid::warmth : pid::silk;
    if (pressed)
        startDb = plain (id);
    return { id };
}

void TonePicture::dragged (juce::Point<float> d) { setPlain (held[0], startDb - d.y / area().getHeight() * 27.0f); }

void TonePicture::paint (juce::Graphics& g)
{
    drawGround (g, getLocalBounds());
    const auto r = area();
    for (const int db : { 6, 0, -6, -12 })
    {
        g.setColour (Colours::line.withAlpha (db == 0 ? 0.9f : 0.45f));
        g.drawHorizontalLine ((int) yOf (db), r.getX(), r.getRight());
        small (g, (db > 0 ? "+" : "") + juce::String (db), { 0.0f, yOf (db) - 7.0f, 24.0f, 14.0f }, juce::Justification::centredRight, Colours::textDim, 10.0f);
    }
    for (const auto& [hz, name] : { std::pair<double, const char*> { 100, "100" }, { 1000, "1k" }, { 10000, "10k" } })
    {
        g.setColour (Colours::line.withAlpha (0.45f));
        g.drawVerticalLine ((int) xOf (hz), r.getY(), r.getBottom());
        small (g, name, { xOf (hz) - 20.0f, r.getBottom() + 2.0f, 40.0f, 12.0f }, juce::Justification::centred, Colours::textDim, 10.0f);
    }
    juce::Path p;
    for (int i = 0; i <= 90; ++i)
    {
        const double hz = 40.0 * std::pow (16000.0 / 40.0, i / 90.0);
        const auto at = juce::Point<float> (xOf (hz), yOf (curveAt (hz)));
        i == 0 ? p.startNewSubPath (at) : p.lineTo (at);
    }
    auto fill = p;
    fill.lineTo (r.getBottomRight());
    fill.lineTo (r.getBottomLeft());
    fill.closeSubPath();
    g.saveState();
    g.reduceClipRegion (r.toNearestInt());
    g.setColour (Colours::gold.withAlpha (0.1f));
    g.fillPath (fill);
    g.setColour (Colours::gold);
    g.strokePath (p, juce::PathStrokeType (1.8f));
    g.restoreState();
    const auto mouse = getMouseXYRelative().toFloat();
    const bool over = isMouseOver() || isHeld();
    const auto active = held.isEmpty() ? (mouse.x < xOf (900.0) ? juce::String (pid::warmth) : juce::String (pid::silk)) : held[0];
    drawHandle (g, { xOf (80.0), yOf (curveAt (80.0)) }, Colours::gold, over && active == pid::warmth);
    drawHandle (g, { xOf (6500.0), yOf (curveAt (6500.0)) }, Colours::gold, over && active == pid::silk);
}

// ====================================================================== the output

void OutputMeter::refresh()
{
    const auto fall = [] (float& shown, float peak) {
        const float db = juce::Decibels::gainToDecibels (peak, -90.0f);
        const float next = juce::jmax (db, shown - 1.2f, -90.0f);
        const bool moved = std::abs (next - shown) > 0.05f && (next > -60.0f || shown > -60.0f);
        shown = next;
        return moved;
    };
    bool moved = fall (left, ui.snap.peakL);
    moved = fall (right, ui.snap.peakR) || moved;
    const float gr = std::abs (ui.snap.compGr);
    if (std::abs (gr - reduction) > 0.05f)
    {
        reduction = gr;
        moved = true;
    }
    if (moved)
        repaint();
}

void OutputMeter::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    const float h = juce::jmin (18.0f, r.getHeight() / 3.0f);
    const auto lane = [&] (const juce::String& name, float amount, juce::Colour c, const juce::String& value, bool fromRight) {
        auto row = r.removeFromTop (h);
        small (g, name, row.removeFromLeft (66.0f), juce::Justification::centredLeft);
        small (g, value, row.removeFromRight (62.0f), juce::Justification::centredRight);
        auto bar = row.withSizeKeepingCentre (row.getWidth(), 6.0f);
        g.setColour (Colours::well);
        g.fillRoundedRectangle (bar, 3.0f);
        g.setColour (c);
        const float w = bar.getWidth() * juce::jlimit (0.0f, 1.0f, amount);
        g.fillRoundedRectangle (fromRight ? bar.withLeft (bar.getRight() - w) : bar.withWidth (w), 3.0f);
    };
    const auto text = [] (float db) { return db <= -60.0f ? juce::String ("silent") : juce::String (juce::jmin (0.0f, db) == 0.0f ? 0.0f : db, 1) + " dB"; };
    const auto colour = [] (float db) { return db > -1.0f ? Colours::warn : Colours::good; };
    lane ("Left", (left + 60.0f) / 60.0f, colour (left), text (left), false);
    lane ("Right", (right + 60.0f) / 60.0f, colour (right), text (right), false);
    lane ("Glue", reduction / 12.0f, Colours::gold, reduction < 0.05f ? juce::String ("resting") : juce::String (-reduction, 1) + " dB", true);
}
} // namespace tta
