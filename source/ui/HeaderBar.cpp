#include "Pages.h"

namespace tta
{
// ====================================================================== preset browser

PresetBrowser::PresetBrowser (Ui& u) : ui (u)
{
    search.setTextToShowWhenEmpty ("Search presets...", Colours::textDim);
    search.onTextChange = [this] { rebuild(); };
    addAndMakeVisible (search);
    groups.rows = { { PresetManager::everything, "All presets" }, { PresetManager::favouriteOnes, "Favourites" }, { PresetManager::lastUsed, "Last used" }, { PresetManager::ownOnes, "Your presets" } };
    for (const auto& c : PresetManager::categories())
        if (c != "User")
            groups.rows.push_back ({ c, c });
    groupList.setModel (&groups);
    groupList.setRowHeight (28);
    groupList.setColour (juce::ListBox::backgroundColourId, Colours::panel);
    for (size_t i = 0; i < groups.rows.size(); ++i)
        if (groups.rows[i].first == ui.proc.presets.group())
            groupList.selectRow ((int) i, true, true);
    addAndMakeVisible (groupList);
    random.onClick = [this] { ui.proc.presets.loadRandom(); };
    random.setTooltip ("Loads any other preset of the group on the left");
    renameBtn.onClick = [this] { askForName(); };
    list.setModel (this);
    list.setRowHeight (30);
    list.setColour (juce::ListBox::backgroundColourId, Colours::panel);
    addAndMakeVisible (list);
    for (auto* b : { &close, &random, &renameBtn, &del, &folder, &importBtn, &exportBtn })
        addAndMakeVisible (b);
    close.onClick = [this] {
        if (onClose)
            onClose();
    };
    del.onClick = [this] {
        const int r = list.getSelectedRow();
        if (r < 0 || r >= (int) shown.size())
            return;
        const auto& p = ui.proc.presets.presets()[(size_t) shown[(size_t) r]];
        if (p.factory)
            return;
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, "Delete preset", "Move \"" + p.name + "\" to the trash?", "Delete",
                                            "Cancel", this, juce::ModalCallbackFunction::create ([this, idx = shown[(size_t) r]] (int res) {
                                                if (res == 1)
                                                    ui.proc.presets.remove (idx);
                                            }));
    };
    folder.onClick = [] { PresetManager::userFolder().startAsProcess(); };
    importBtn.onClick = [this] {
        chooser = std::make_unique<juce::FileChooser> ("Import preset", juce::File(), "*.ttapreset");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& fc) {
            if (fc.getResult().existsAsFile())
                ui.proc.presets.importFile (fc.getResult());
        });
    };
    exportBtn.onClick = [this] {
        chooser = std::make_unique<juce::FileChooser> ("Export preset", PresetManager::userFolder().getChildFile (ui.proc.presets.currentName() + ".ttapreset"), "*.ttapreset");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting, [this] (const juce::FileChooser& fc) {
            if (fc.getResult() != juce::File())
                ui.proc.presets.exportCurrent (fc.getResult().withFileExtension ("ttapreset"));
        });
    };
    ui.proc.presets.addChangeListener (this);
    rebuild();
}

PresetBrowser::~PresetBrowser() { ui.proc.presets.removeChangeListener (this); }

void PresetBrowser::rebuild()
{
    const juce::ScopedValueSetter<bool> guard (rebuilding, true);
    shown.clear();
    const auto& all = ui.proc.presets.presets();
    const auto q = search.getText().trim();
    for (const int i : ui.proc.presets.listed (ui.proc.presets.group()))
    {
        const auto& p = all[(size_t) i];
        if (q.isEmpty() || p.name.containsIgnoreCase (q) || p.comment.containsIgnoreCase (q) || p.category.containsIgnoreCase (q))
            shown.push_back (i);
    }
    list.updateContent();
    const auto now = std::find (shown.begin(), shown.end(), ui.proc.presets.currentIndex());
    if (now != shown.end())
        list.selectRow ((int) (now - shown.begin()), false, true);
    else
        list.deselectAllRows();
    updateButtons();
    repaint();
}

void PresetBrowser::updateButtons()
{
    const int r = list.getSelectedRow();
    const bool own = r >= 0 && r < (int) shown.size() && ! ui.proc.presets.presets()[(size_t) shown[(size_t) r]].factory;
    del.setEnabled (own);
    renameBtn.setEnabled (own);
}

void PresetBrowser::askForName()
{
    const int r = list.getSelectedRow();
    if (r < 0 || r >= (int) shown.size())
        return;
    const int index = shown[(size_t) r];
    auto* window = new juce::AlertWindow ("Rename preset", {}, juce::MessageBoxIconType::NoIcon, this);
    window->addTextEditor ("name", ui.proc.presets.presets()[(size_t) index].name, "Name");
    window->addButton ("Rename", 1, juce::KeyPress (juce::KeyPress::returnKey));
    window->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    window->enterModalState (true, juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer<PresetBrowser> (this), window, index] (int res) {
                                 if (res == 1 && safe != nullptr && ! safe->ui.proc.presets.rename (index, window->getTextEditorContents ("name")))
                                     juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Rename preset", "There is already a preset of yours with this name.");
                             }),
                             true);
}

void PresetBrowser::Groups::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected)
{
    if (row < 0 || row >= (int) rows.size())
        return;
    const auto& [group, title] = rows[(size_t) row];
    const int count = (int) browser.ui.proc.presets.listed (group).size();
    if (selected)
    {
        g.setColour (Colours::gold.withAlpha (0.18f));
        g.fillRoundedRectangle (0.0f, 1.0f, (float) w, (float) h - 2.0f, 5.0f);
    }
    if (row == 4)
    {
        g.setColour (Colours::line);
        g.drawHorizontalLine (0, 0.0f, (float) w);
    }
    g.setColour (count == 0 ? Colours::textDim.withAlpha (0.6f) : selected ? Colours::gold : Colours::text);
    g.setFont (juce::FontOptions (15.0f));
    g.drawText (title, 10, 0, w - 50, h, juce::Justification::centredLeft);
    g.setColour (Colours::textDim);
    g.setFont (juce::FontOptions (13.0f));
    g.drawText (juce::String (count), w - 44, 0, 34, h, juce::Justification::centredRight);
}

void PresetBrowser::Groups::selectedRowsChanged (int row)
{
    if (row < 0 || row >= (int) rows.size() || browser.ui.proc.presets.group() == rows[(size_t) row].first)
        return;
    browser.ui.proc.presets.setGroup (rows[(size_t) row].first);
    browser.rebuild();
}

void PresetBrowser::paint (juce::Graphics& g)
{
    g.fillAll (Colours::bg.withAlpha (0.8f));
    const auto r = panelArea();
    g.setColour (Colours::panel);
    g.fillRoundedRectangle (r.toFloat(), 12.0f);
    g.setColour (Colours::line);
    g.drawRoundedRectangle (r.toFloat(), 12.0f, 1.0f);
    g.setColour (Colours::gold);
    g.setFont (juce::FontOptions (20.0f, juce::Font::bold));
    g.drawText ("Presets", r.reduced (20, 12).removeFromTop (28), juce::Justification::centredLeft);
}

juce::Rectangle<int> PresetBrowser::panelArea() const
{
    return getLocalBounds().withSizeKeepingCentre (juce::jmin (1080, getWidth() - 40), juce::jmin (700, getHeight() - 32));
}

void PresetBrowser::mouseDown (const juce::MouseEvent& e)
{
    if (! panelArea().contains (e.getPosition()) && onClose)
        onClose();
}

void PresetBrowser::resized()
{
    auto r = panelArea().reduced (20, 12);
    auto top = r.removeFromTop (28);
    top.removeFromLeft (110);
    search.setBounds (top.removeFromLeft (260));
    top.removeFromLeft (10);
    random.setBounds (top.removeFromLeft (100));
    r.removeFromTop (10);
    auto bottom = r.removeFromBottom (32);
    close.setBounds (bottom.removeFromRight (100));
    bottom.removeFromRight (8);
    for (auto* b : { &renameBtn, &del, &folder, &importBtn, &exportBtn })
    {
        b->setBounds (bottom.removeFromLeft (juce::jmin (120, (bottom.getWidth() - 40) / 5 + 40)));
        bottom.removeFromLeft (8);
    }
    r.removeFromBottom (10);
    groupList.setBounds (r.removeFromLeft (juce::jlimit (130, 190, r.getWidth() / 5)));
    r.removeFromLeft (12);
    list.setBounds (r);
}

void PresetBrowser::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected)
{
    if (row < 0 || row >= (int) shown.size())
        return;
    const auto& p = ui.proc.presets.presets()[(size_t) shown[(size_t) row]];
    if (selected)
    {
        g.setColour (Colours::gold.withAlpha (0.18f));
        g.fillRect (0, 0, w, h);
    }
    const bool favourite = ui.proc.presets.isFavourite (p);
    g.setColour (favourite ? Colours::gold : Colours::line);
    g.setFont (juce::FontOptions (16.0f));
    g.drawText (juce::String::fromUTF8 ("\xe2\x98\x85"), 6, 0, 24, h, juce::Justification::centred);
    g.setColour (shown[(size_t) row] == ui.proc.presets.currentIndex() ? Colours::gold : Colours::text);
    g.setFont (juce::FontOptions (15.0f));
    const int nameW = juce::jmin (280, w / 3), catX = 36 + nameW, textX = catX + 130;
    g.drawText (p.name, 36, 0, nameW - 8, h, juce::Justification::centredLeft);
    g.setColour (Colours::textDim);
    g.setFont (juce::FontOptions (13.0f));
    g.drawText (p.category + (p.factory ? "" : "  (user)"), catX, 0, 124, h, juce::Justification::centredLeft);
    g.drawText (p.comment, textX, 0, w - textX - 14, h, juce::Justification::centredLeft);
}

void PresetBrowser::listBoxItemClicked (int row, const juce::MouseEvent& e)
{
    if (row >= 0 && row < (int) shown.size() && e.x < 32)
        ui.proc.presets.toggleFavourite (ui.proc.presets.presets()[(size_t) shown[(size_t) row]]);
}

/** A click or the up and down keys load a preset while the browser stays open */
void PresetBrowser::selectedRowsChanged (int row)
{
    updateButtons();
    if (list.isMouseButtonDown (true) && list.getMouseXYRelative().x < 32)
        return; // on the star
    if (! rebuilding && row >= 0 && row < (int) shown.size() && shown[(size_t) row] != ui.proc.presets.currentIndex())
        ui.proc.presets.load (shown[(size_t) row]);
}

void PresetBrowser::listBoxItemDoubleClicked (int, const juce::MouseEvent& e)
{
    if (e.x >= 32 && onClose)
        onClose();
}

void PresetBrowser::returnKeyPressed (int)
{
    if (onClose)
        onClose();
}

// ====================================================================== header

ModeBar::ModeBar (Ui& u) : ui (u)
{
    const char* tips[] = { "Vowel: pure sustained vowels, fully polyphonic.", "Sing: one lyric syllable per note (see Lyrics & Speech).",
                           "Speak: each key speaks a line of text (see Lyrics & Speech)." };
    for (int i = 0; i < 3; ++i)
    {
        auto& btn = buttons[(size_t) i];
        btn.setButtonText (modeNames()[i]);
        btn.setTooltip (tips[i]);
        btn.setColour (juce::TextButton::buttonOnColourId, Colours::gold);
        btn.setConnectedEdges ((i > 0 ? juce::Button::ConnectedOnLeft : 0) | (i < 2 ? juce::Button::ConnectedOnRight : 0));
        btn.onPress = [this, i] (bool popup) {
            if (popup)
                ParamMenu::show (*this, ui, { pid::mode });
            else if (attachment != nullptr)
                attachment->setValueAsCompleteGesture ((float) i);
        };
        addAndMakeVisible (btn);
    }
    if (auto* prm = ui.param (pid::mode))
    {
        attachment = std::make_unique<juce::ParameterAttachment> (*prm, [this] (float v) {
            for (int i = 0; i < 3; ++i)
                buttons[(size_t) i].setToggleState (i == juce::roundToInt (v), juce::dontSendNotification);
        });
        attachment->sendInitialUpdate();
    }
}

void ModeBar::paint (juce::Graphics& g)
{
    g.setColour (Colours::gold);
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.drawText ("VOICE", getLocalBounds().removeFromLeft (52), juce::Justification::centredLeft);
}

void ModeBar::resized()
{
    auto r = getLocalBounds().withTrimmedLeft (52).reduced (0, 4);
    const int w = r.getWidth() / 3;
    for (auto& btn : buttons)
        btn.setBounds (r.removeFromLeft (w));
}

#if JUCE_MAC
static const char* const kCommand = "Cmd";
#else
static const char* const kCommand = "Ctrl";
#endif

HeaderBar::HeaderBar (Ui& u) : ui (u)
{
    auto& pm = ui.proc.presets;
    for (auto* btn : { &prev, &next, &name, &fav, &save, &menu, &a, &b, &undoBtn, &redoBtn, &fun, &pro })
        addAndMakeVisible (btn);
    prev.onClick = [&pm] { pm.loadPrevious(); };
    next.onClick = [&pm] { pm.loadNext(); };
    name.onClick = [this] {
        if (onBrowse)
            onBrowse();
    };
    name.setTooltip ("Browse presets");
    fav.onClick = [this, &pm] {
        if (pm.currentIndex() >= 0)
            pm.toggleFavourite (pm.presets()[(size_t) pm.currentIndex()]);
    };
    fav.setTooltip ("Favourite");
    save.onClick = [this] { showSaveDialog(); };
    menu.onClick = [this] { showMenu(); };
    a.setClickingTogglesState (false);
    b.setClickingTogglesState (false);
    a.onClick = [&pm] {
        if (pm.activeSlotB())
            pm.swapAB();
    };
    b.onClick = [&pm] {
        if (! pm.activeSlotB())
            pm.swapAB();
    };
    a.setTooltip ("A/B compare: two versions of the sound. The other slot keeps what you leave.");
    b.setTooltip (a.getTooltip());
    undoBtn.onClick = [this] { ui.proc.undoLastChange(); };
    redoBtn.onClick = [this] { ui.proc.undo.redo(); };
    undoBtn.setTooltip (juce::String ("Undo (") + kCommand + "+Z)");
    redoBtn.setTooltip (juce::String ("Redo (") + kCommand + "+Y or " + kCommand + "+Shift+Z)");

    if (auto* prm = ui.param (pid::experience))
    {
        expAttachment = std::make_unique<juce::ParameterAttachment> (*prm, [this] (float v) {
            fun.setToggleState (v < 0.5f, juce::dontSendNotification);
            pro.setToggleState (v >= 0.5f, juce::dontSendNotification);
        });
        expAttachment->sendInitialUpdate();
    }
    fun.onClick = [this] { expAttachment->setValueAsCompleteGesture (0.0f); };
    pro.onClick = [this] { expAttachment->setValueAsCompleteGesture (1.0f); };
    fun.setTooltip ("Fun: the web app's game. Pure harmonies swell the cathedral, trigger miracles and the festive band.");
    pro.setTooltip ("Professional: a plain, predictable instrument. Nothing reacts to the harmony by itself.");
    fun.setColour (juce::TextButton::buttonOnColourId, Colours::gold);
    pro.setColour (juce::TextButton::buttonOnColourId, Colours::gold);

    cpu.setFont (juce::FontOptions (12.0f));
    cpu.setColour (juce::Label::textColourId, Colours::textDim);
    cpu.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (cpu);
    pm.addChangeListener (this);
    refresh();
}

HeaderBar::~HeaderBar() { ui.proc.presets.removeChangeListener (this); }

void HeaderBar::refresh()
{
    auto& pm = ui.proc.presets;
    name.setButtonText (pm.currentName() + (pm.isDirty() ? " *" : ""));
    const bool isFav = pm.currentIndex() >= 0 && pm.isFavourite (pm.presets()[(size_t) pm.currentIndex()]);
    fav.setColour (juce::TextButton::textColourOffId, isFav ? Colours::gold : Colours::textDim);
    a.setToggleState (! pm.activeSlotB(), juce::dontSendNotification);
    b.setToggleState (pm.activeSlotB(), juce::dontSendNotification);
    undoBtn.setEnabled (ui.proc.undo.canUndo());
    redoBtn.setEnabled (ui.proc.undo.canRedo());
    const auto rate = ui.snap.internalRate;
    const float share = ui.snap.cpu * 100.0f;
    cpu.setTooltip ("How much of this computer the choir uses, all cores together. That is " + juce::String (juce::roundToInt (ui.snap.cpuCore * 100.0f))
                    + "% of a single core." + (ui.proc.apvts.getRawParameterValue (pid::multicore)->load() > 0.5f ? " The four angels share it between several cores." : ""));
    cpu.setText ("CPU " + juce::String (share, share < 9.95f ? 1 : 0) + "%   " + (rate > 0 ? juce::String (rate / 1000.0, 1) + " kHz voice" : juce::String()),
                 juce::dontSendNotification);
}

void HeaderBar::paint (juce::Graphics& g)
{
    g.fillAll (Colours::panel);
    g.setColour (Colours::line);
    g.drawHorizontalLine (getHeight() - 1, 0, (float) getWidth());
    auto r = getLocalBounds().reduced (14, 0);
    g.setColour (Colours::gold);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText ("Tune the Angels", r.removeFromLeft (200), juce::Justification::centredLeft);
}

void HeaderBar::resized()
{
    auto r = getLocalBounds().reduced (10, 11);
    r.removeFromLeft (200);
    auto preset = r.removeFromLeft (juce::jlimit (300, 440, getWidth() / 3));
    prev.setBounds (preset.removeFromLeft (28));
    preset.removeFromLeft (4);
    next.setBounds (preset.removeFromRight (28));
    preset.removeFromRight (4);
    menu.setBounds (preset.removeFromRight (32));
    preset.removeFromRight (4);
    save.setBounds (preset.removeFromRight (52));
    preset.removeFromRight (4);
    fav.setBounds (preset.removeFromRight (30));
    preset.removeFromRight (4);
    name.setBounds (preset);
    r.removeFromLeft (12);
    a.setBounds (r.removeFromLeft (30));
    r.removeFromLeft (2);
    b.setBounds (r.removeFromLeft (30));
    r.removeFromLeft (12);
    undoBtn.setBounds (r.removeFromLeft (54));
    r.removeFromLeft (4);
    redoBtn.setBounds (r.removeFromLeft (54));
    r.removeFromLeft (12);
    fun.setBounds (r.removeFromLeft (48));
    pro.setBounds (r.removeFromLeft (48));
    cpu.setBounds (r);
}

void HeaderBar::showSaveDialog()
{
    auto* w = new juce::AlertWindow ("Save preset", "Your presets live in Documents/Tune the Angels/Presets.", juce::MessageBoxIconType::NoIcon);
    auto& pm = ui.proc.presets;
    w->addTextEditor ("name", pm.currentName() == "Init" ? juce::String ("My choir") : pm.currentName(), "Name");
    w->addComboBox ("category", PresetManager::categories(), "Category");
    if (auto* cb = w->getComboBoxComponent ("category"))
        cb->setText ("User");
    w->addTextEditor ("author", juce::SystemStats::getFullUserName(), "Author");
    w->addTextEditor ("comment", "", "Description");
    w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([w, &pm] (int r) {
        if (r != 1)
            return;
        const auto nm = w->getTextEditorContents ("name").trim();
        if (nm.isEmpty())
            return;
        const auto cat = w->getComboBoxComponent ("category")->getText();
        const auto author = w->getTextEditorContents ("author");
        const auto comment = w->getTextEditorContents ("comment");
        auto doSave = [&pm, nm, cat, author, comment] { pm.save (nm, cat, author, comment); };
        if (PresetManager::userFolder().getChildFile (juce::File::createLegalFileName (nm) + ".ttapreset").existsAsFile())
            juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, "Replace preset?", "\"" + nm + "\" already exists.", "Replace",
                                                "Cancel", nullptr, juce::ModalCallbackFunction::create ([doSave] (int res) {
                                                    if (res == 1)
                                                        doSave();
                                                }));
        else
            doSave();
    }),
                       true);
}

void HeaderBar::showMenu()
{
    juce::PopupMenu m;
    m.addItem (1, "Initialise (default sound)");
    m.addItem (2, "Browse presets...");
    m.addItem (3, "Rescan preset folder");
    m.addItem (4, "Open preset folder");
    m.addSeparator();
    m.addItem (5, "Copy A to B");
    m.addItem (6, "Panic (all notes off)");
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&menu), [this] (int r) {
        auto& pm = ui.proc.presets;
        switch (r)
        {
            case 1: pm.initialise(); break;
            case 2:
                if (onBrowse)
                    onBrowse();
                break;
            case 3: pm.rescan(); break;
            case 4: PresetManager::userFolder().startAsProcess(); break;
            case 5:
                pm.storeAB (false);
                pm.storeAB (true);
                break;
            case 6: ui.proc.engine.panic(); break;
            default: break;
        }
    });
}
} // namespace tta
