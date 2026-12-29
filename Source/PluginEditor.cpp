#include "PluginEditor.h"
using namespace ui;

void ResonanceHunterEditor::Header::paint (juce::Graphics& g)
{
    auto r = getLocalBounds();
    g.setGradientFill ({ juce::Colour (0xff30363b), 0, 0, col::panel, 0, 50, false });
    g.fillRect (r.removeFromTop (50));
    g.setColour (col::edge);
    g.fillRect (0, 50, getWidth(), 1);
    // Mark: a resonance peak with a notch cut out of its summit
    juce::Path p;
    p.startNewSubPath (16, 37);
    p.cubicTo (27, 37, 28, 14, 32, 13);
    p.lineTo (35, 24);
    p.lineTo (38, 13);
    p.cubicTo (42, 14, 43, 37, 54, 37);
    g.setColour (col::teal);
    g.strokePath (p, juce::PathStrokeType (2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (col::amber);
    g.fillEllipse (33, 26, 4, 4);
    g.setColour (col::text);
    g.setFont (font (18, true));
    g.drawText ("RESONANCE HUNTER", 66, 8, 230, 34, juce::Justification::centredLeft);
}

ResonanceHunterEditor::ResonanceHunterEditor (ResonanceHunterProcessor& p)
    : AudioProcessorEditor (p), proc (p), ctx (p), mode (p.state, pid::mode, { "AUTOMATIC", "MANUAL", "HYBRID" })
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.setBounds (0, 0, kW, kH);
    content.addAndMakeVisible (header);
    header.setBounds (0, 0, kW, 84);
    for (auto* b : { &preset, &prev, &next, &bypass, &undo, &redo })
        content.addAndMakeVisible (style (*b));
    content.addAndMakeVisible (mode);
    prev.setBounds (306, 12, 26, 26);
    preset.setBounds (335, 12, 230, 26);
    next.setBounds (568, 12, 26, 26);
    undo.setBounds (604, 12, 56, 26);
    redo.setBounds (664, 12, 56, 26);
    mode.setBounds (752, 11, 320, 28);
    bypass.setBounds (1090, 12, 98, 26);
    style (bypass, col::red);
    bypass.setClickingTogglesState (true);
    bypassAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.state, pid::bypass, bypass);
    preset.onClick = [this]
    {
        presetMenu();
    };
    prev.onClick = [this]
    {
        stepPreset (-1);
    };
    next.onClick = [this]
    {
        stepPreset (1);
    };
    undo.onClick = [this]
    {
        proc.undo.undo();
    };
    redo.onClick = [this]
    {
        proc.undo.redo();
    };
    const auto names = pageNames();
    int x = 12;
    for (int i = 0; i < names.size(); ++i)
    {
        auto* b = tabs.add (new juce::TextButton (names[i]));
        style (*b);
        b->setBounds (x, 56, 138, 24);
        x += 142;
        b->onClick = [this, i]
        {
            showPage (i);
        };
        content.addAndMakeVisible (b);
    }
    ctx.filterSelectionChanged = [this]
    {
        if (auto* m = dynamic_cast<MainPage*> (pages[0].get()))
            m->filter.rebind();
    };
    showPage (0);
    refreshPresetName();

    const float s = proc.editorScale;
    setResizable (true, true);
    setResizeLimits (kW / 2, kH / 2, kW * 3 / 2, kH * 3 / 2);
    getConstrainer()->setFixedAspectRatio ((double)kW / kH);
    setSize (juce::roundToInt (kW * s), juce::roundToInt (kH * s));
    sized = true;
    startTimerHz (30);
}

ResonanceHunterEditor::~ResonanceHunterEditor()
{
    stopTimer();
    for (auto& p : pages)
        p.reset();
    setLookAndFeel (nullptr);
}

void ResonanceHunterEditor::resized()
{
    const float s = (float)getWidth() / kW;
    content.setTransform (juce::AffineTransform::scale (s));
    if (sized)
        proc.editorScale = juce::jlimit (0.5f, 1.5f, s);
}

void ResonanceHunterEditor::showPage (int i)
{
    if (i == page)
        return;
    if (page >= 0)
        pages[(size_t)page]->setVisible (false);
    page = i;
    auto& p = pages[(size_t)i];
    if (p == nullptr) // pages are built on first use
    {
        switch (i)
        {
        case 0: p = std::make_unique<MainPage> (ctx); break;
        case 1: p = std::make_unique<AnalysisPage> (ctx); break;
        case 2: p = std::make_unique<FilterMatrix> (ctx); break;
        case 3: p = std::make_unique<MemoryPanel> (ctx); break;
        default:
            p = std::make_unique<SettingsPage> (ctx, [this] (float s) { setSize (juce::roundToInt (kW * s), juce::roundToInt (kH * s)); });
            break;
        }
        p->setBounds (0, 82, kW, kH - 82);
        content.addChildComponent (*p);
        p->sendLookAndFeelChange(); // built outside the hierarchy: pick up our colours
    }
    p->setVisible (true);
    for (int k = 0; k < tabs.size(); ++k)
        tabs[k]->setToggleState (k == i, juce::dontSendNotification);
}

void ResonanceHunterEditor::timerCallback()
{
    auto& snaps = proc.engine.analysis.snapshots;
    if (snaps.update() && ! ctx.frozen)
        ctx.snap = snaps.read();
    if (auto* r = dynamic_cast<Refreshable*> (pages[(size_t)page].get()))
        r->refresh();
    undo.setEnabled (proc.undo.canUndo());
    redo.setEnabled (proc.undo.canRedo());
    refreshPresetName();
    if (! juce::Component::isMouseButtonDownAnywhere())
        proc.undo.beginNewTransaction(); // one undo step per gesture
}

void ResonanceHunterEditor::refreshPresetName()
{
    if (preset.getButtonText() != proc.presets.current)
        preset.setButtonText (proc.presets.current);
}

void ResonanceHunterEditor::stepPreset (int d)
{
    const auto l = proc.presets.list();
    const int n = (int)l.size();
    int at = 0;
    for (int i = 0; i < n; ++i)
        if (l[(size_t)i].name == proc.presets.current && l[(size_t)i].factory == proc.presets.currentIsFactory)
            at = i;
    const auto& t = l[(size_t)((at + d + n) % n)];
    showError (this, proc.presets.load (t.name, t.factory));
}

void ResonanceHunterEditor::presetMenu()
{
    juce::PopupMenu m;
    auto& ps = proc.presets;
    const auto l = ps.list();
    std::map<juce::String, juce::PopupMenu> sub;
    for (auto& i : l)
        sub[i.category].addItem (i.name, true, i.name == ps.current && i.factory == ps.currentIsFactory,
                                 [this, i] { showError (this, proc.presets.load (i.name, i.factory)); });
    for (auto* c : { "PROCESSING", "INSTRUMENTS", "MIXING", "USER" })
        if (sub.count (c))
            m.addSubMenu (c, sub[c]);
    m.addSeparator();
    const auto cur = ps.current;
    const bool fac = ps.currentIsFactory;
    m.addItem ("Save", ! fac, false, [this, cur] { showError (this, proc.presets.save (cur, true)); });
    m.addItem ("Save as...",
               [this] { askName (this, "Save preset", {}, [this] (juce::String n) { showError (this, proc.presets.save (n, false)); }); });
    m.addItem ("Duplicate...",
               [this, cur, fac]
               {
                   askName (this, "Duplicate preset", cur + " copy",
                            [this, cur, fac] (juce::String n) { showError (this, proc.presets.duplicate (cur, fac, n)); });
               });
    m.addItem ("Rename...", ! fac, false, [this, cur]
               { askName (this, "Rename preset", cur, [this, cur] (juce::String n) { showError (this, proc.presets.rename (cur, n)); }); });
    m.addItem ("Delete", ! fac, false,
               [this, cur]
               {
                   juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, "Delete preset",
                                                       "Delete \"" + cur + "\" from disk?", "Delete", "Cancel", this,
                                                       juce::ModalCallbackFunction::create (
                                                           [safe = SafePointer<ResonanceHunterEditor> (this), cur] (int r)
                                                           {
                                                               if (r && safe)
                                                                   showError (safe, safe->proc.presets.remove (cur));
                                                           }));
               });
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (preset));
}
