#include "Pages.h"
#include "BinaryData.h"

namespace tta
{
// ====================================================================== 2D stage (fallback, and for hosts without a web view)

class StageCanvas : public juce::Component
{
public:
    explicit StageCanvas (Ui& u) : ui (u) {}

    void paint (juce::Graphics& g) override
    {
        using namespace juce;
        auto r = getLocalBounds().toFloat();
        const auto& s = ui.snap;
        const float bloom = (float) s.harmony.proximity;

        // night sky + cathedral glow
        g.setGradientFill (ColourGradient (Colour (0xff101a3d).interpolatedWith (Colours::gold, bloom * 0.12f), r.getCentreX(), r.getY(),
                                           Colours::bg, r.getCentreX(), r.getBottom(), false));
        g.fillAll();
        Random rnd (12252026);
        for (int i = 0; i < 90; ++i)
        {
            const float x = rnd.nextFloat() * r.getWidth(), y = rnd.nextFloat() * r.getHeight() * 0.55f;
            const float tw = 0.4f + 0.6f * (0.5f + 0.5f * std::sin (phase * (1.0f + rnd.nextFloat()) + (float) i));
            g.setColour (Colours::text.withAlpha (0.15f + 0.5f * tw * rnd.nextFloat()));
            g.fillEllipse (x, y, 1.6f, 1.6f);
        }
        // rose window
        const float rw = jmin (r.getWidth(), r.getHeight()) * 0.16f;
        const Point<float> rc (r.getCentreX(), r.getY() + rw * 1.25f);
        for (int k = 0; k < 12; ++k)
        {
            const auto c = Colour::fromHSV ((float) k / 12.0f, 0.6f, 0.9f, 0.35f + bloom * 0.4f);
            Path seg;
            seg.addPieSegment (rc.x - rw, rc.y - rw, rw * 2, rw * 2, k * MathConstants<float>::twoPi / 12, (k + 1) * MathConstants<float>::twoPi / 12, 0.25f);
            g.setColour (c);
            g.fillPath (seg);
        }
        g.setColour (Colours::gold.withAlpha (0.7f));
        g.drawEllipse (rc.x - rw, rc.y - rw, rw * 2, rw * 2, 2.0f);
        // snowy floor
        g.setColour (Colour (0xffdfe8f7).withAlpha (0.9f));
        g.fillRect (r.withTop (r.getBottom() - r.getHeight() * 0.2f));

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
                g.setGradientFill (ColourGradient (c.withAlpha (0.35f * lvl), cx, floor - h, c.withAlpha (0.0f), cx, floor, false));
                g.fillRect (cx - slot * 0.32f, floor - h * 1.1f, slot * 0.64f, h * 1.1f);
            }
            // wings
            Path wings;
            const float wy = floor - h * 0.72f;
            const float flap = std::sin (phase * 2.0f + a) * 4.0f * (an.sleeping ? 0.2f : 1.0f);
            wings.addTriangle (cx, wy, cx - slot * 0.34f, wy - h * 0.18f + flap, cx - slot * 0.14f, wy + h * 0.28f);
            wings.addTriangle (cx, wy, cx + slot * 0.34f, wy - h * 0.18f + flap, cx + slot * 0.14f, wy + h * 0.28f);
            g.setColour (Colour (0xffe8eeff).withAlpha (0.55f * alpha));
            g.fillPath (wings);
            // robe
            Path robe;
            robe.addTriangle (cx, floor - h * 0.78f, cx - slot * 0.2f, floor, cx + slot * 0.2f, floor);
            g.setGradientFill (ColourGradient (c.brighter (0.2f).withAlpha (alpha), cx, floor - h, c.darker (0.5f).withAlpha (alpha), cx, floor, false));
            g.fillPath (robe);
            // head
            const float hr = h * 0.09f;
            const float hy = floor - h * 0.84f;
            g.setColour (Colour (0xfff3d9c4).withAlpha (alpha));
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
            g.setColour ((selected ? Colours::gold : Colours::text).withAlpha (alpha));
            g.setFont (FontOptions (14.0f, selected ? Font::bold : Font::plain));
            const auto& info = angelInfos()[(size_t) a];
            g.drawText (String (info.name) + (an.voiced ? "  " + MidiMessage::getMidiNoteName (jlimit (0, 127, (int) std::lround (an.pitch)), true, true, 4) : String()),
                        Rectangle<float> (cx - slot * 0.5f, floor + 6, slot, 20), Justification::centred);
            if (selected)
            {
                g.setColour (Colours::gold.withAlpha (0.5f));
                g.drawRoundedRectangle (cx - slot * 0.42f, floor - h * 1.02f, slot * 0.84f, h * 1.02f + 30, 10.0f, 1.0f);
            }
            hits[(size_t) a] = Rectangle<float> (cx - slot * 0.4f, floor - h, slot * 0.8f, h + 30).toNearestInt();
        }

        // overlay: chord and lyric
        g.setColour (Colour (0xfff6e7b8));
        g.setFont (FontOptions (18.0f));
        g.drawText (chordDisplayName (s.harmony), r.removeFromTop (34), Justification::centred);
        if (s.fun)
        {
            auto bar = Rectangle<float> (r.getCentreX() - 110, r.getY(), 220, 4);
            g.setColour (Colours::line);
            g.fillRoundedRectangle (bar, 2);
            g.setColour (Colours::gold);
            g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * (float) s.harmony.lockProgress), 2);
        }
        g.setColour (Colours::bg.withAlpha (0.9f));
        g.setFont (FontOptions (20.0f));
        g.drawText (lyricLine, getLocalBounds().removeFromBottom (36), Justification::centred);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        for (int a = 0; a < kAngels; ++a)
            if (hits[(size_t) a].contains (e.getPosition()) && ui.selectAngel)
                ui.selectAngel (a);
    }

    void tick (const juce::String& line)
    {
        phase += 0.033f;
        lyricLine = line;
        repaint();
    }

private:
    Ui& ui;
    float phase = 0;
    juce::String lyricLine;
    std::array<juce::Rectangle<int>, kAngels> hits;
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

StagePage::StagePage (Ui& u) : Page (u)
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

    angelName.setFont (juce::FontOptions (20.0f, juce::Font::bold));
    angelStatus.setFont (juce::FontOptions (14.0f));
    angelStatus.setColour (juce::Label::textColourId, Colours::textDim);
    chord.setFont (juce::FontOptions (15.0f));
    chord.setColour (juce::Label::textColourId, Colours::gold);
    chord.setJustificationType (juce::Justification::centred);
    for (auto* l : { &angelName, &angelStatus, &chord })
        addAndMakeVisible (l);
    for (auto& m : healths)
        addAndMakeVisible (m);

    static const char* names[] = { pid::vowel, pid::breath, pid::purity, pid::grace, pid::vol };
    static const char* labels[] = { "Vowel", "Breath", "Purity", "Grace", "Volume" };
    for (int a = 0; a < kAngels; ++a)
        for (int k = 0; k < 5; ++k)
        {
            auto& kn = knobs[(size_t) (a * 5 + k)];
            kn = std::make_unique<Knob> (ui, angelParam (a, names[k]), labels[k], Knob::Rotary, Colours::angel (a));
            addChildComponent (*kn);
        }

    modeBox.addItemList (modeNames(), 1);
    addAndMakeVisible (modeBox);
    if (auto* prm = ui.param (pid::mode))
    {
        modeAttachment = std::make_unique<juce::ParameterAttachment> (*prm, [this] (float v) { modeBox.setSelectedItemIndex ((int) v, juce::dontSendNotification); });
        modeAttachment->sendInitialUpdate();
        modeBox.onChange = [this] { modeAttachment->setValueAsCompleteGesture ((float) modeBox.getSelectedItemIndex()); };
    }

    if (mode3d.getToggleState())
        createWeb();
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
    canvas->setVisible (c || webFailed || web == nullptr);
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
    for (int i = 0; i < kAngels * 5; ++i)
        knobs[(size_t) i]->setVisible (i / 5 == a);
    const auto& info = angelInfos()[(size_t) a];
    angelName.setText (juce::String (info.name) + "  -  " + info.role, juce::dontSendNotification);
    angelName.setColour (juce::Label::textColourId, Colours::angel (a));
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
        canvas->tick (cur.isEmpty() ? pre + post : pre + "[" + cur + "]" + post);
    }
    sendState();

    const auto& an = ui.snap.angels[(size_t) ui.selected];
    angelStatus.setText ((an.voiced ? "Singing " + juce::MidiMessage::getMidiNoteName (juce::jlimit (0, 127, (int) std::lround (an.pitch)), true, true, 4) + "   " : juce::String ("Resting   "))
                             + vowelText (an.vowelLabel) + "   " + hintText (an.hint),
                         juce::dontSendNotification);
    for (int k = 0; k < 4; ++k)
    {
        const float v = an.healths[k];
        healths[(size_t) k].set (v, v > 0.75f ? Colours::good : (v > 0.5f ? Colours::warn : Colours::bad));
    }
    chord.setText (chordDisplayName (ui.snap.harmony), juce::dontSendNotification);
}

void StagePage::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().reduced (10);
    drawSection (g, r.removeFromRight (280), "Selected angel");
}

void StagePage::resized()
{
    auto r = getLocalBounds().reduced (10);
    auto side = r.removeFromRight (280).reduced (14, 30);
    r.removeFromRight (10);
    auto bar = r.removeFromBottom (34);
    layoutRow (bar.removeFromLeft (juce::jmin (bar.getWidth(), 520)), { &viewAll, &xray, &hudBtn, &mode3d, &quality }, 6);
    r.removeFromBottom (6);
    if (web != nullptr)
        web->setBounds (r);
    canvas->setBounds (r);

    angelName.setBounds (side.removeFromTop (28));
    angelStatus.setBounds (side.removeFromTop (22));
    side.removeFromTop (8);
    const int a = shownAngel < 0 ? 0 : shownAngel;
    auto row1 = side.removeFromTop (100);
    layoutRow (row1, { knobs[(size_t) (a * 5 + 0)].get(), knobs[(size_t) (a * 5 + 1)].get() });
    auto row2 = side.removeFromTop (100);
    layoutRow (row2, { knobs[(size_t) (a * 5 + 2)].get(), knobs[(size_t) (a * 5 + 3)].get() });
    side.removeFromTop (8);
    for (auto& m : healths)
        m.setBounds (side.removeFromTop (20));
    side.removeFromTop (8);
    knobs[(size_t) (a * 5 + 4)]->setBounds (side.removeFromTop (90).withSizeKeepingCentre (110, 90));
    side.removeFromTop (8);
    modeBox.setBounds (side.removeFromBottom (28));
    side.removeFromBottom (8);
    chord.setBounds (side.removeFromBottom (40));
}
} // namespace tta
