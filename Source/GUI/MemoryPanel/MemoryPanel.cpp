#include "MemoryPanel.h"
using namespace ui;

MemoryPanel::MemoryPanel (EditorContext& c) : ctx (c)
{
    auto& mem = c.proc.engine.analysis.memory;
    auto& h = table.getHeader();
    const int f = juce::TableHeaderComponent::notSortable & ~juce::TableHeaderComponent::draggable;
    int id = 1;
    for (auto [n, w] : { std::pair{ "ID", 45 },
                         { "FREQUENCY", 90 },
                         { "NOTE", 60 },
                         { "AVG", 65 },
                         { "MAX", 65 },
                         { "COUNT", 55 },
                         { "DURATION", 75 },
                         { "STABILITY", 75 },
                         { "CONF.", 55 },
                         { "CLASS", 80 },
                         { "Q", 45 },
                         { "REDUCTION", 80 },
                         { "EXCITED BY", 80 },
                         { "DECISION", 90 } })
        h.addColumn (n, id++, w, 30, -1, f);
    table.setModel (this);
    table.setRowHeight (22);
    table.setHeaderHeight (22);
    table.setMultipleSelectionEnabled (true);
    addAndMakeVisible (table);
    for (auto* b : { &learn, &clear, &approve, &ignore, &pending, &remove, &toFilter, &save, &load, &rename, &del, &csv, &json })
        addAndMakeVisible (style (*b));
    style (learn, col::amber);
    addAndMakeVisible (time);
    addAndMakeVisible (profiles);
    profiles.setTextWhenNothingSelected ("Select a profile");
    profiles.setTextWhenNoChoicesAvailable ("No saved profiles");
    timeAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (c.apvts, pid::learnTime, time);
    learn.onClick = [this, &mem]
    {
        if (mem.isLearning())
            mem.stopLearning();
        else
            mem.startLearning (ctx.params.value (pid::learnTime));
    };
    clear.onClick = [this, &mem]
    {
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, "Clear memory",
                                            "Remove all learned resonances from this instance? Saved profiles are kept.", "Clear", "Cancel",
                                            this,
                                            juce::ModalCallbackFunction::create (
                                                [safe = juce::Component::SafePointer<MemoryPanel> (this), &mem] (int r)
                                                {
                                                    if (r && safe)
                                                    {
                                                        mem.clear();
                                                        safe->reload();
                                                    }
                                                }));
    };
    auto decide = [this, &mem] (rh::Approval a)
    {
        selected ([&mem, a] (auto& e) { mem.setApproval (e.id, a); });
        reload();
    };
    approve.onClick = [decide]
    {
        decide (rh::Approval::Approved);
    };
    ignore.onClick = [decide]
    {
        decide (rh::Approval::Ignored);
    };
    pending.onClick = [decide]
    {
        decide (rh::Approval::Pending);
    };
    remove.onClick = [this, &mem]
    {
        selected ([&mem] (auto& e) { mem.remove (e.id); });
        table.deselectAllRows();
        reload();
    };
    approve.setTooltip ("Detected again, this resonance is treated sooner");
    ignore.setTooltip ("Automatic processing leaves this frequency alone");
    toFilter.onClick = [this]
    {
        ctx.proc.undo.beginNewTransaction ("Filters from memory");
        selected (
            [this] (auto& e)
            {
                if (ctx.userFilterAt (e.freq) < 0)
                    ctx.params.createFilter (e.freq, e.suggestedQ, juce::jmax (1.0, e.suggestedReduction),
                                             e.cls == rh::ResonanceClass::Moving ? rh::FilterMode::Tracking : rh::FilterMode::Dynamic,
                                             juce::jlimit (-60.0, 0.0, e.avgDb - e.suggestedReduction));
            });
    };
    auto& lib = c.proc.profiles;
    save.onClick = [this, &lib, &mem]
    {
        askName (this, "Save profile", profiles.getText(),
                 [this, &lib, &mem] (juce::String n)
                 {
                     const auto r = lib.save (n, mem);
                     showError (this, r);
                     reloadProfiles (n);
                     if (r.wasOk())
                         status = "Saved \"" + n + "\"";
                 });
    };
    load.onClick = [this, &lib, &mem]
    {
        if (profiles.getSelectedId())
        {
            const auto r = lib.load (profiles.getText(), mem);
            showError (this, r);
            reload();
            if (r.wasOk())
                status = "Loaded \"" + profiles.getText() + "\"";
        }
    };
    rename.onClick = [this, &lib]
    {
        if (const auto old = profiles.getText(); old.isNotEmpty())
            askName (this, "Rename profile", old,
                     [this, &lib, old] (juce::String n)
                     {
                         const auto r = lib.rename (old, n);
                         showError (this, r);
                         reloadProfiles (r.wasOk() ? n : old);
                     });
    };
    del.onClick = [this, &lib]
    {
        if (const auto n = profiles.getText(); n.isNotEmpty())
            juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, "Delete profile", "Delete \"" + n + "\" from disk?",
                                                "Delete", "Cancel", this,
                                                juce::ModalCallbackFunction::create (
                                                    [safe = juce::Component::SafePointer<MemoryPanel> (this), &lib, n] (int r)
                                                    {
                                                        if (r && safe)
                                                        {
                                                            showError (safe, lib.remove (n));
                                                            safe->reloadProfiles();
                                                        }
                                                    }));
    };
    csv.onClick = [this]
    {
        exportTo (false);
    };
    json.onClick = [this]
    {
        exportTo (true);
    };
    reloadProfiles();
    reload();
}

void MemoryPanel::selected (const std::function<void (const rh::MemoryEntry&)>& fn)
{
    const auto s = table.getSelectedRows();
    for (int i = 0; i < s.size(); ++i)
        if (juce::isPositiveAndBelow (s[i], (int)rows.size()))
            fn (rows[(size_t)s[i]]);
}

void MemoryPanel::reloadProfiles (const juce::String& sel)
{
    profiles.clear (juce::dontSendNotification);
    profiles.addItemList (ctx.proc.profiles.names(), 1);
    if (sel.isNotEmpty())
        for (int i = 0; i < profiles.getNumItems(); ++i)
            if (profiles.getItemText (i) == sel)
                profiles.setSelectedItemIndex (i, juce::dontSendNotification);
}

void MemoryPanel::reload()
{
    rows = ctx.proc.engine.analysis.memory.copy();
    std::sort (rows.begin(), rows.end(), [] (auto& a, auto& b) { return a.freq < b.freq; });
    table.updateContent();
    table.repaint();
}

void MemoryPanel::exportTo (bool asJson)
{
    chooser = std::make_unique<juce::FileChooser> ("Export analysis",
                                                   juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                                                       .getChildFile (asJson ? "resonance-analysis.json" : "resonance-analysis.csv"),
                                                   asJson ? "*.json" : "*.csv");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles |
                              juce::FileBrowserComponent::warnAboutOverwriting,
                          [this, asJson] (const juce::FileChooser& fc)
                          {
                              const auto f = fc.getResult();
                              if (f == juce::File())
                                  return;
                              auto& m = ctx.proc.engine.analysis.memory;
                              const bool ok = f.replaceWithText (asJson ? m.toJson() : m.toCsv());
                              showError (this, ok ? juce::Result::ok() : juce::Result::fail ("Could not write the file."));
                              if (ok)
                                  status = "Exported " + f.getFileName();
                          });
}

void MemoryPanel::refresh()
{
    auto& m = ctx.proc.engine.analysis.memory;
    const bool now = m.isLearning();
    progress = m.learnProgress();
    if (now != learning)
    {
        learning = now;
        reload();
    }
    learn.setToggleState (now, juce::dontSendNotification);
    learn.setButtonText (now ? "STOP LEARNING" : "START LEARNING");
    if (now && ++tick % 10 == 0)
        reload();
    const bool any = table.getNumSelectedRows() > 0;
    for (auto* b : { &approve, &ignore, &pending, &remove, &toFilter })
        b->setEnabled (any);
    for (auto* b : { &load, &rename, &del })
        b->setEnabled (profiles.getSelectedId() > 0);
    repaint (0, 0, getWidth(), 60);
}

void MemoryPanel::resized()
{
    auto r = getLocalBounds().reduced (24, 14);
    auto a = r.removeFromTop (28);
    learn.setBounds (a.removeFromLeft (140));
    a.removeFromLeft (14);
    a.removeFromLeft (56);
    time.setBounds (a.removeFromLeft (230));
    clear.setBounds (a.removeFromRight (120));
    a.removeFromRight (8);
    json.setBounds (a.removeFromRight (105));
    a.removeFromRight (6);
    csv.setBounds (a.removeFromRight (105));
    r.removeFromTop (20);
    auto b = r.removeFromBottom (28);
    r.removeFromBottom (12);
    table.setBounds (r);
    for (auto* x : { &approve, &ignore, &pending, &remove })
    {
        x->setBounds (b.removeFromLeft (82));
        b.removeFromLeft (6);
    }
    toFilter.setBounds (b.removeFromLeft (120));
    for (auto* x : { &del, &rename, &load, &save })
    {
        x->setBounds (b.removeFromRight (82));
        b.removeFromRight (6);
    }
    profiles.setBounds (b.removeFromRight (210));
}

void MemoryPanel::paint (juce::Graphics& g)
{
    panel (g, getLocalBounds().reduced (12, 6));
    g.setColour (col::dim);
    g.setFont (font (12));
    g.drawText ("Duration", 178, 14, 56, 28, juce::Justification::centredLeft);
    const juce::Rectangle<float> bar (24, 49, (float)getWidth() - 48, 4);
    g.setColour (col::well);
    g.fillRect (bar);
    if (learning)
    {
        g.setColour (col::amber);
        g.fillRect (bar.withWidth (bar.getWidth() * (float)progress));
    }
    g.setColour (learning ? col::amber : col::dim);
    g.drawText (learning ? "Learning " + juce::String (juce::roundToInt (progress * 100)) + "%  -  play the material" : status, 480, 14,
                300, 28, juce::Justification::centredLeft);
}

void MemoryPanel::paintRowBackground (juce::Graphics& g, int r, int, int, bool s)
{
    g.fillAll (s ? col::petrol.withAlpha (0.55f) : r % 2 ? col::panel.withAlpha (0.5f) : col::well);
}

void MemoryPanel::paintCell (juce::Graphics& g, int r, int c, int w, int h, bool)
{
    if (! juce::isPositiveAndBelow (r, (int)rows.size()))
        return;
    const auto& e = rows[(size_t)r];
    auto n = [] (double v, int d = 1)
    {
        return juce::String (v, d);
    };
    juce::String t;
    auto cl = e.approval == rh::Approval::Ignored ? col::dim : col::text;
    switch (c)
    {
    case 1: t = juce::String (e.id); break;
    case 2: t = hz (e.freq); break;
    case 3: t = noteName (rh::noteFor (e.freq)); break;
    case 4: t = n (e.avgDb) + " dB"; break;
    case 5: t = n (e.maxDb) + " dB"; break;
    case 6: t = juce::String (e.occurrences); break;
    case 7: t = n (e.avgDuration, 2) + " s"; break;
    case 8: t = n (e.stabilityCents) + " ct"; break;
    case 9: t = juce::String (juce::roundToInt (e.confidence * 100)) + "%"; break;
    case 10:
        t = className (e.cls);
        cl = classColour (e.cls);
        break;
    case 11: t = n (e.suggestedQ); break;
    case 12: t = n (-e.suggestedReduction) + " dB"; break;
    case 13: t = noteName (e.topNote()); break;
    case 14:
    {
        static const char* k[]{ "PENDING", "APPROVED", "IGNORED" };
        t = k[(int)e.approval];
        if (e.approval == rh::Approval::Approved)
            cl = col::teal;
        break;
    }
    default: break;
    }
    g.setColour (cl);
    g.setFont (font (12.5f));
    g.drawFittedText (t, 5, 0, w - 6, h, juce::Justification::centredLeft, 1);
}
