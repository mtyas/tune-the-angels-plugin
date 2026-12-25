#include "Pages.h"
#include "BinaryData.h"

namespace tta
{
// ====================================================================== 2D stage (fallback, and for hosts without a web view)

class StageCanvas : public juce::Component
{
public:
    explicit StageCanvas (Ui& u) : ui (u) {}

    void resized() override { scenery = {}; }

    void paint (juce::Graphics& g) override
    {
        using namespace juce;
        auto r = getLocalBounds().toFloat();
        const auto& s = ui.snap;
        const float bloom = (float) s.harmony.proximity;

        // the building does not move: it is painted once, at the screen's resolution
        const float density = jmin (2.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
        const int w = jmax (1, roundToInt (r.getWidth() * density)), h_ = jmax (1, roundToInt (r.getHeight() * density));
        if (scenery.getWidth() != w || scenery.getHeight() != h_)
            paintScenery (w, h_, density);
        g.drawImage (scenery, r);
        const float rw = jmin (r.getWidth(), r.getHeight()) * 0.17f;
        const Point<float> rc (r.getCentreX(), r.getY() + rw + 44.0f);
        if (bloom > 0.02f) // the window lights up as a harmony nears
        {
            g.setGradientFill (ColourGradient (Colours::gold.withAlpha (0.35f * bloom), rc, Colours::gold.withAlpha (0.0f), rc.translated (rw * 2.2f, 0), true));
            g.fillEllipse (Rectangle<float> (rw * 4.4f, rw * 4.4f).withCentre (rc));
        }

        // the four angels
        const float floor = r.getBottom() - r.getHeight() * 0.2f;
        const float slot = r.getWidth() / 4.0f;
        for (int a = 0; a < kAngels; ++a)
        {
            const auto& an = s.angels[(size_t) a];
            const auto c = Colours::angel (a);
            const float h = r.getHeight() * (0.34f + 0.025f * a);
            const float cx = r.getX() + slot * (a + 0.5f);
            const float lvl = jlimit (0.0f, 1.0f, an.level * 14.0f);
            const float alpha = an.audible ? 1.0f : 0.35f;
            const bool selected = ui.selected == a;

            // halo beam when singing
            if (lvl > 0.01f)
            {
                const auto glow = Rectangle<float> (slot * 1.1f, h * 1.5f).withCentre ({ cx, floor - h * 0.62f });
                g.setGradientFill (ColourGradient (c.withAlpha (0.38f * lvl), glow.getCentre(), c.withAlpha (0.0f), glow.getCentre().translated (slot * 0.5f, 0), true));
                g.fillEllipse (glow);
            }
            // wings
            Path wings;
            const float wy = floor - h * 0.72f;
            const float flap = std::sin (phase * 2.0f + a) * 4.0f * (an.sleeping ? 0.2f : 1.0f);
            wings.addTriangle (cx, wy, cx - slot * 0.34f, wy - h * 0.18f + flap, cx - slot * 0.14f, wy + h * 0.28f);
            wings.addTriangle (cx, wy, cx + slot * 0.34f, wy - h * 0.18f + flap, cx + slot * 0.14f, wy + h * 0.28f);
            g.setColour (Colour (0xffc9d2e0).withAlpha (0.5f * alpha));
            g.fillPath (wings);
            // robe
            Path robe;
            robe.addTriangle (cx, floor - h * 0.78f, cx - slot * 0.2f, floor, cx + slot * 0.2f, floor);
            g.setGradientFill (ColourGradient (c.brighter (0.2f).withAlpha (alpha), cx, floor - h, c.darker (0.5f).withAlpha (alpha), cx, floor, false));
            g.fillPath (robe);
            // head
            const float hr = h * 0.09f;
            const float hy = floor - h * 0.84f;
            g.setColour (Colour (0xffe0cbb8).withAlpha (alpha));
            g.fillEllipse (cx - hr, hy - hr, hr * 2, hr * 2);
            // mouth follows jaw/lip telemetry
            const float jaw = an.voiced || ! an.sleeping ? jlimit (0.0f, 1.0f, an.tele.artic[0]) : 0.05f;
            const float lip = jlimit (0.1f, 1.0f, an.tele.artic[9]);
            g.setColour (Colour (0xff5a2230).withAlpha (alpha));
            g.fillEllipse (cx - hr * 0.35f * lip, hy + hr * 0.35f, hr * 0.7f * lip, hr * (0.1f + 0.55f * jaw * lvl + 0.05f));
            // halo
            const float glow = 0.3f + 0.7f * jmax (lvl, (float) s.harmony.lockProgress * (an.audible ? 1.0f : 0.0f));
            g.setColour (Colours::gold.withAlpha (glow));
            g.drawEllipse (cx - hr * 1.1f, hy - hr * 1.7f, hr * 2.2f, hr * 0.6f, 2.5f);
            // name
            g.setColour ((selected ? c.brighter (0.3f) : Colours::text).withAlpha (alpha));
            g.setFont (FontOptions (14.0f, selected ? Font::bold : Font::plain));
            const auto& info = angelInfos()[(size_t) a];
            g.drawText (String (info.name) + (an.voiced ? "  " + MidiMessage::getMidiNoteName (jlimit (0, 127, (int) std::lround (an.pitch)), true, true, 4) : String()),
                        Rectangle<float> (cx - slot * 0.5f, floor + 6, slot, 20), Justification::centred);
            if (selected)
            {
                g.setColour (c);
                g.fillRoundedRectangle (cx - 26.0f, floor + 28.0f, 52.0f, 2.5f, 1.2f);
            }
            hits[(size_t) a] = Rectangle<float> (cx - slot * 0.4f, floor - h, slot * 0.8f, h + 30).toNearestInt();
        }

        // overlay: chord and lyric
        g.setColour (Colours::text);
        g.setFont (FontOptions (18.0f));
        if (! overlay)
            return;
        g.drawText (chordDisplayName (s.harmony), r.removeFromTop (34), Justification::centred);
        if (s.fun)
        {
            auto bar = Rectangle<float> (r.getCentreX() - 110, r.getY(), 220, 4);
            g.setColour (Colours::line);
            g.fillRoundedRectangle (bar, 2);
            g.setColour (Colours::gold);
            g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * (float) s.harmony.lockProgress), 2);
        }
        g.setColour (Colours::text);
        g.setFont (FontOptions (20.0f));
        g.drawText (lyricLine, getLocalBounds().removeFromBottom (36), Justification::centred);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        for (int a = 0; a < kAngels; ++a)
            if (hits[(size_t) a].contains (e.getPosition()) && ui.selectAngel)
                ui.selectAngel (a);
    }

    bool overlay = true; // the chord and the words over the stage

    void tick (const juce::String& line)
    {
        phase += 0.033f;
        // at rest only the wings stir: a third of the pictures is plenty
        bool asleep = true;
        for (auto& an : ui.snap.angels)
            asleep = asleep && an.sleeping && ! an.voiced;
        if (asleep && line == lyricLine && ui.selected == lastSelected && ++skipped < 4)
            return;
        skipped = 0;
        lastSelected = ui.selected;
        lyricLine = line;
        repaint();
    }

private:
    Ui& ui;
    float phase = 0;
    juce::String lyricLine;
    std::array<juce::Rectangle<int>, kAngels> hits;
    juce::Image scenery;
    int skipped = 0, lastSelected = -1;

    void paintScenery (int w, int h, float density)
    {
        using namespace juce;
        scenery = Image (Image::RGB, w, h, false);
        Graphics g (scenery);
        g.addTransform (AffineTransform::scale (density));
        const auto r = Rectangle<float> ((float) w / density, (float) h / density);
        const float floor = r.getBottom() - r.getHeight() * 0.2f;
        g.setGradientFill (ColourGradient (Colour (0xff1a2130), r.getCentreX(), 0, Colours::bg, r.getCentreX(), floor, false));
        g.fillAll();
        Random rnd (12252026);
        for (int i = 0; i < 90; ++i)
        {
            g.setColour (Colours::text.withAlpha (0.08f + 0.35f * rnd.nextFloat()));
            g.fillEllipse (rnd.nextFloat() * r.getWidth(), rnd.nextFloat() * r.getHeight() * 0.5f, 1.4f, 1.4f);
        }
        // arches along the nave
        const float slot = r.getWidth() / 4.0f;
        for (int a = 0; a < kAngels; ++a)
        {
            const float cx = slot * ((float) a + 0.5f), half = slot * 0.44f, top = r.getHeight() * 0.40f, spring = r.getHeight() * 0.56f;
            Path arch;
            arch.startNewSubPath (cx - half, floor);
            arch.lineTo (cx - half, spring);
            arch.quadraticTo (cx - half, top + 14.0f, cx, top);
            arch.quadraticTo (cx + half, top + 14.0f, cx + half, spring);
            arch.lineTo (cx + half, floor);
            g.setColour (Colours::panel.withAlpha (0.55f));
            g.fillPath (arch);
            g.setColour (Colours::line);
            g.strokePath (arch, PathStrokeType (1.2f));
        }
        // the rose window: quiet glass in the four angels' colours
        const float rw = jmin (r.getWidth(), r.getHeight()) * 0.17f;
        const Point<float> rc (r.getCentreX(), rw + 44.0f);
        for (int ring = 0; ring < 2; ++ring)
            for (int k = 0; k < 12; ++k)
            {
                const float from = (float) k * MathConstants<float>::twoPi / 12.0f, size = rw * (ring == 0 ? 0.96f : 0.6f);
                Path seg;
                seg.addPieSegment (rc.x - size, rc.y - size, size * 2, size * 2, from + 0.03f, from + MathConstants<float>::twoPi / 12.0f - 0.03f, ring == 0 ? 0.64f : 0.3f);
                g.setColour (Colours::angel ((k + ring) % 4).withAlpha (ring == 0 ? 0.38f : 0.28f));
                g.fillPath (seg);
            }
        g.setColour (Colours::gold.withAlpha (0.55f));
        g.drawEllipse (Rectangle<float> (rw * 2, rw * 2).withCentre (rc), 1.5f);
        // the floor
        g.setGradientFill (ColourGradient (Colours::panelHi, 0, floor, Colours::panel, 0, r.getBottom(), false));
        g.fillRect (r.withTop (floor));
        g.setColour (Colours::line);
        g.drawHorizontalLine ((int) floor, 0, r.getWidth());
    }
};

// ====================================================================== page

namespace
{
    juce::String mimeFor (const juce::String& path)
    {
        const auto ext = path.fromLastOccurrenceOf (".", false, false).toLowerCase();
        if (ext == "html")
            return "text/html";
        if (ext == "js")
            return "text/javascript";
        if (ext == "css")
            return "text/css";
        if (ext == "png")
            return "image/png";
        if (ext == "jpg" || ext == "jpeg")
            return "image/jpeg";
        if (ext == "svg")
            return "image/svg+xml";
        if (ext == "json")
            return "application/json";
        if (ext == "wasm")
            return "application/wasm";
        return "application/octet-stream";
    }

    bool webStageAvailable()
    {
#if JUCE_WINDOWS && ! defined(TTA_HAVE_WEBVIEW2)
        return false;
#else
        return true;
#endif
    }

    juce::var floats (const float* d, int n)
    {
        juce::Array<juce::var> a;
        a.ensureStorageAllocated (n);
        for (int i = 0; i < n; ++i)
            a.add (std::round (d[i] * 1000.0f) / 1000.0f);
        return a;
    }
} // namespace

StagePage::StagePage (Ui& u)
    : Page (u), vowelPad (u, VoicePad::vowel(), VoicePad::breath()), purityPad (u, VoicePad::purity(), VoicePad::grace())
{
    canvas = std::make_unique<StageCanvas> (ui);
    addChildComponent (*canvas);

    auto& st = ui.proc.uiState;
    viewAll.setClickingTogglesState (true);
    viewAll.setToggleState (st.getProperty ("viewAll", true), juce::dontSendNotification);
    xray.setClickingTogglesState (true);
    xray.setToggleState (st.getProperty ("xray", false), juce::dontSendNotification);
    hudBtn.setClickingTogglesState (true);
    hudBtn.setToggleState (st.getProperty ("hud", true), juce::dontSendNotification);
    hudBtn.setTooltip ("Show the chord and the words over the stage");
    quality.setTooltip ("How finely the 3D stage is drawn: Eco spares the graphics card");
    mode3d.setClickingTogglesState (true);
    mode3d.setToggleState ((bool) st.getProperty ("use3d", true) && webStageAvailable(), juce::dontSendNotification);
    mode3d.setEnabled (webStageAvailable());
    quality.addItemList ({ "Auto quality", "High quality", "Eco (light GPU)" }, 1);
    quality.setSelectedId ((int) st.getProperty ("quality", 1), juce::dontSendNotification);
    for (auto* b : { &viewAll, &xray, &hudBtn, &mode3d })
    {
        addAndMakeVisible (b);
        b->onClick = [this] {
            auto& s = ui.proc.uiState;
            s.setProperty ("viewAll", viewAll.getToggleState(), nullptr);
            s.setProperty ("xray", xray.getToggleState(), nullptr);
            s.setProperty ("hud", hudBtn.getToggleState(), nullptr);
            s.setProperty ("use3d", mode3d.getToggleState(), nullptr);
            useCanvas (! mode3d.getToggleState());
            sendConfig();
        };
    }
    viewAll.setTooltip ("Frame the whole choir, or follow the selected angel");
    xray.setTooltip ("See the vocal tracts through the angels");
    mode3d.setTooltip ("3D cathedral (GPU) or the light 2D stage");
    quality.onChange = [this] {
        ui.proc.uiState.setProperty ("quality", quality.getSelectedId(), nullptr);
        sendConfig();
    };
    addAndMakeVisible (quality);

    angelStatus.setFont (juce::FontOptions (14.0f));
    angelStatus.setColour (juce::Label::textColourId, Colours::textDim);
    chord.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    chord.setColour (juce::Label::textColourId, Colours::gold);
    chord.setJustificationType (juce::Justification::centredRight);
    for (auto* l : { &angelStatus, &chord })
    {
        l->setMinimumHorizontalScale (0.8f);
        addAndMakeVisible (l);
    }
    addAndMakeVisible (vowelPad);
    addAndMakeVisible (purityPad);
    for (int a = 0; a < kAngels; ++a)
    {
        auto& b = names[(size_t) a];
        b.setButtonText (angelInfos()[(size_t) a].name);
        b.setTooltip (juce::String (angelInfos()[(size_t) a].name) + ", " + angelInfos()[(size_t) a].role);
        b.setColour (juce::TextButton::buttonOnColourId, Colours::angel (a));
        b.onClick = [this, a] {
            if (ui.selectAngel)
                ui.selectAngel (a);
        };
        addAndMakeVisible (b);
        faders[(size_t) (a * 2)] = std::make_unique<Knob> (ui, angelParam (a, pid::vol), "Volume", Knob::Horizontal, Colours::angel (a));
        faders[(size_t) (a * 2 + 1)] = std::make_unique<Knob> (ui, angelParam (a, pid::pan), "Pan", Knob::Horizontal, Colours::angel (a));
        addChildComponent (*faders[(size_t) (a * 2)]);
        addChildComponent (*faders[(size_t) (a * 2 + 1)]);
    }

    if (mode3d.getToggleState())
        useCanvas (false);
    else
        useCanvas (true);
    selectAngel (ui.selected);
}

StagePage::~StagePage() = default;

void StagePage::createWeb()
{
    if (web != nullptr || ! webStageAvailable())
        return;
    zipStream = std::make_unique<juce::MemoryInputStream> (TtaData::stage_zip, (size_t) TtaData::stage_zipSize, false);
    zip = std::make_unique<juce::ZipFile> (*zipStream);

    auto options = juce::WebBrowserComponent::Options {}
                       .withNativeIntegrationEnabled()
                       .withKeepPageLoadedWhenBrowserIsHidden()
                       .withResourceProvider ([this] (const juce::String& url) { return resource (url); })
                       .withEventListener ("ready", [this] (const juce::var&) {
                           webReady = true;
                           useCanvas (! mode3d.getToggleState());
                           resized();
                           sendConfig();
                       })
                       .withEventListener ("angelClick", [this] (const juce::var& v) {
                           if (ui.selectAngel)
                               ui.selectAngel ((int) v.getProperty ("index", 0));
                       });
#if JUCE_WINDOWS
    options = options.withBackend (juce::WebBrowserComponent::Options::Backend::webview2)
                  .withWinWebView2Options (juce::WebBrowserComponent::Options::WinWebView2 {}
                                               .withUserDataFolder (juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("TuneTheAngelsWebView2"))
                                               .withBackgroundColour (Colours::bg)
                                               .withStatusBarDisabled());
#endif
    web = std::make_unique<juce::WebBrowserComponent> (options);
    addAndMakeVisible (*web);
    web->goToURL (juce::WebBrowserComponent::getResourceProviderRoot());
    webStarted = juce::Time::getMillisecondCounterHiRes();
    webReady = false;
    resized();
}

std::optional<juce::WebBrowserComponent::Resource> StagePage::resource (const juce::String& url)
{
    auto path = url.upToFirstOccurrenceOf ("?", false, false).trimCharactersAtStart ("/");
    if (path.isEmpty())
        path = "index.html";
    if (zip == nullptr)
        return std::nullopt;
    const int idx = zip->getIndexOfFileName (path);
    if (idx < 0)
        return std::nullopt;
    std::unique_ptr<juce::InputStream> in (zip->createStreamForEntry (idx));
    if (in == nullptr)
        return std::nullopt;
    juce::MemoryBlock mb;
    in->readIntoMemoryBlock (mb);
    std::vector<std::byte> data (mb.getSize());
    std::memcpy (data.data(), mb.getData(), mb.getSize());
    return juce::WebBrowserComponent::Resource { std::move (data), mimeFor (path) };
}

void StagePage::useCanvas (bool c)
{
    if (! c && ! webFailed)
        createWeb();
    if (web != nullptr)
        web->setVisible (! c && ! webFailed);
    canvas->setVisible (c || webFailed || web == nullptr || ! webReady); // the 2D stage stands in while the 3D one loads
}

void StagePage::visibilityChanged()
{
    if (isVisible())
        sendConfig();
}

void StagePage::selectAngel (int a)
{
    a = juce::jlimit (0, kAngels - 1, a);
    ui.selected = a;
    for (int i = 0; i < kAngels; ++i)
    {
        names[(size_t) i].setToggleState (i == a, juce::dontSendNotification);
        faders[(size_t) (i * 2)]->setVisible (i == a);
        faders[(size_t) (i * 2 + 1)]->setVisible (i == a);
    }
    vowelPad.setAngel (a);
    purityPad.setAngel (a);
    shownAngel = a;
    sendConfig();
    resized();
}

void StagePage::sendConfig()
{
    if (web == nullptr || ! webReady)
        return;
    auto* o = new juce::DynamicObject();
    o->setProperty ("sel", ui.selected);
    o->setProperty ("viewAll", viewAll.getToggleState());
    o->setProperty ("xray", xray.getToggleState());
    o->setProperty ("hud", hudBtn.getToggleState());
    static const char* q[] = { "auto", "high", "eco" };
    o->setProperty ("quality", q[juce::jlimit (0, 2, quality.getSelectedId() - 1)]);
    web->emitEventIfBrowserIsVisible ("config", juce::var (o));
    wasStill = false;
}

static void lyricParts (Ui& ui, juce::String& pre, juce::String& cur, juce::String& post)
{
    const auto& s = ui.snap;
    if (s.mode == (int) Mode::Speak)
    {
        const auto lines = juce::StringArray::fromLines (ui.proc.getSpeech());
        int idx = -1;
        for (auto& an : s.angels)
            if (an.voiced)
                idx = an.syllable;
        if (idx >= 0 && idx < lines.size())
            cur = lines[idx];
        return;
    }
    if (s.mode != (int) Mode::Sing || s.lyricsGeneration != ui.proc.engine.lyricsGeneration())
        return;
    const auto& syl = ui.proc.engine.syllables();
    const int c = s.cursor;
    if (c < 0 || c >= (int) syl.size())
        return;
    const auto text = ui.proc.getLyrics().toStdString();
    const auto& sy = syl[(size_t) c];
    size_t ls = (size_t) juce::jlimit (0, (int) text.size(), sy.start);
    while (ls > 0 && text[ls - 1] != '\n')
        --ls;
    size_t le = (size_t) juce::jlimit (0, (int) text.size(), sy.end);
    while (le < text.size() && text[le] != '\n')
        ++le;
    const auto st = (size_t) juce::jlimit ((int) ls, (int) le, sy.start), en = (size_t) juce::jlimit ((int) st, (int) le, sy.end);
    pre = juce::String::fromUTF8 (text.data() + ls, (int) (st - ls));
    cur = juce::String::fromUTF8 (text.data() + st, (int) (en - st));
    post = juce::String::fromUTF8 (text.data() + en, (int) (le - en));
}

void StagePage::sendState()
{
    if (web == nullptr || ! webReady || ! web->isVisible())
        return;
    const auto& s = ui.snap;
    // nothing moves while the choir sleeps: now and then is enough
    bool still = ! s.fun;
    for (auto& an : s.angels)
        still = still && an.sleeping && ! an.voiced;
    const double ms = juce::Time::getMillisecondCounterHiRes();
    if (still && wasStill && ms - lastSent < 400.0)
        return;
    wasStill = still;
    lastSent = ms;
    juce::Array<juce::var> angels;
    for (int a = 0; a < kAngels; ++a)
    {
        const auto& an = s.angels[(size_t) a];
        const auto& t = an.tele;
        auto* o = new juce::DynamicObject();
        o->setProperty ("on", an.enabled);
        o->setProperty ("aud", an.audible);
        o->setProperty ("voiced", an.voiced);
        o->setProperty ("sleep", an.sleeping);
        o->setProperty ("f0", t.f0);
        o->setProperty ("rms", t.out_rms);
        o->setProperty ("pl", t.p_lung);
        o->setProperty ("vo", t.voicing);
        o->setProperty ("ns", t.noise);
        o->setProperty ("vp", t.velum_port);
        o->setProperty ("gate", t.gate);
        o->setProperty ("art", floats (t.artic, 17));
        const int nph = juce::jlimit (0, (int) TTA_TELE_AREAS, t.n_ph), nor = juce::jlimit (0, (int) TTA_TELE_AREAS - nph, t.n_or);
        o->setProperty ("ph", floats (t.areas, nph));
        o->setProperty ("or", floats (t.areas + nph, nor));
        o->setProperty ("vh", an.health);
        o->setProperty ("bt", 1.0f - an.healths[1]);
        o->setProperty ("gh", an.healths[3]);
        o->setProperty ("dev", s.harmony.deviationCents[(size_t) a]);
        angels.add (juce::var (o));
    }
    auto* o = new juce::DynamicObject();
    o->setProperty ("a", angels);
    o->setProperty ("prox", s.harmony.proximity);
    o->setProperty ("near", s.harmony.nearMatch);
    o->setProperty ("lock", s.harmony.lockProgress);
    o->setProperty ("chord", chordDisplayName (s.harmony));
    o->setProperty ("cel", (int) s.celebrations);
    o->setProperty ("celH", s.celebrationHarmony);
    o->setProperty ("celName", s.celebrationHarmony >= 0 ? juce::String (noteName (s.celebrationRoot)) + " " + harmonyDefs()[(size_t) s.celebrationHarmony].name : juce::String());
    o->setProperty ("rev", s.reverbLevel);
    juce::String pre, cur, post;
    lyricParts (ui, pre, cur, post);
    o->setProperty ("pre", pre);
    o->setProperty ("cur", cur);
    o->setProperty ("post", post);
    o->setProperty ("fun", s.fun);
    web->emitEventIfBrowserIsVisible ("state", juce::var (o));
}

void StagePage::refresh()
{
    if (! isVisible())
        return;
    if (web != nullptr && ! webReady && ! webFailed && juce::Time::getMillisecondCounterHiRes() - webStarted > 8000.0)
    {
        // no answer from the web view (no WebView2 runtime, blocked GPU...): the 2D stage takes over
        webFailed = true;
        useCanvas (true);
    }
    if (canvas->isVisible())
    {
        juce::String pre, cur, post;
        lyricParts (ui, pre, cur, post);
        canvas->overlay = hudBtn.getToggleState();
        canvas->tick (cur.isEmpty() ? pre + post : pre + "[" + cur + "]" + post);
    }
    sendState();

    const auto& an = ui.snap.angels[(size_t) ui.selected];
    angelStatus.setText ((an.voiced ? "Sings " + juce::MidiMessage::getMidiNoteName (juce::jlimit (0, 127, (int) std::lround (an.pitch)), true, true, 4) + ", " : juce::String ("Resting, "))
                             + vowelText (an.vowelLabel) + ", " + hintText (an.hint).toLowerCase(),
                         juce::dontSendNotification);
    chord.setText (hudBtn.getToggleState() ? juce::String() : chordDisplayName (ui.snap.harmony), juce::dontSendNotification);
    vowelPad.refresh();
    purityPad.refresh();
}

void StagePage::paint (juce::Graphics& g)
{
    drawSection (g, getLocalBounds().reduced (10).removeFromRight (310), {});
}

void StagePage::resized()
{
    auto r = getLocalBounds().reduced (10);
    auto side = r.removeFromRight (310).reduced (12, 10);
    r.removeFromRight (10);
    auto bar = r.removeFromBottom (28);
    quality.setBounds (bar.removeFromLeft (150));
    bar.removeFromLeft (6);
    layoutRow (bar.removeFromLeft (juce::jmin (bar.getWidth() * 2 / 3, 410)), { &mode3d, &viewAll, &xray, &hudBtn }, 6);
    chord.setBounds (bar.withTrimmedLeft (8));
    r.removeFromBottom (8);
    if (web != nullptr)
        web->setBounds (webReady ? r : juce::Rectangle<int> (0, 0, 1, 1)); // out of the way until it has drawn something
    canvas->setBounds (getLocalBounds().reduced (10).withTrimmedRight (320).withTrimmedBottom (36));

    layoutRow (side.removeFromTop (28), { &names[0], &names[1], &names[2], &names[3] }, 4);
    side.removeFromTop (4);
    angelStatus.setBounds (side.removeFromTop (24));
    side.removeFromTop (4);
    auto low = side.removeFromBottom (56);
    for (int a = 0; a < kAngels; ++a)
    {
        auto f = low;
        faders[(size_t) (a * 2)]->setBounds (f.removeFromTop (28));
        faders[(size_t) (a * 2 + 1)]->setBounds (f);
    }
    side.removeFromBottom (6);
    vowelPad.setBounds (side.removeFromTop ((side.getHeight() - 10) / 2));
    side.removeFromTop (10);
    purityPad.setBounds (side);
}
} // namespace tta
