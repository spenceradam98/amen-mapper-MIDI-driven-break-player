#include "PluginEditor.h"

namespace amen
{
using namespace juce;

namespace
{
    String sliceLabel (int s) { return s < 0 ? String ("-") : String (s + 1); }
    Font font (float size, bool bold = false) { return Font (FontOptions (size, bold ? Font::bold : Font::plain)); }
}

// =============================================================================================
StepGrid::StepGrid (AmenMapperProcessor& p, AmenMapperEditor& o) : proc (p), owner (o)
{
    setTooltip ("Drag a step up or down (or scroll) to change its slice. Double-click for a rest. Right-click for slice and velocity.");
}

Rectangle<float> StepGrid::cellRect (int step) const
{
    const auto pat = proc.getPattern();
    const int rows = pat.bars;
    const float labelW = 34.0f;
    const float rowH = jmin (92.0f, (float) getHeight() / (float) rows);
    const float top = ((float) getHeight() - rowH * (float) rows) * 0.5f;
    const float cw = ((float) getWidth() - labelW) / (float) kStepsPerBar;
    const int row = step / kStepsPerBar, col = step % kStepsPerBar;
    const float gap = col % 4 == 0 ? 4.0f : 1.5f;
    return { labelW + cw * (float) col + gap, top + rowH * (float) row + 2.0f, cw - gap - 1.5f, rowH - 4.0f };
}

int StepGrid::stepAt (Point<float> pt) const
{
    const auto pat = proc.getPattern();
    for (int i = 0; i < pat.numSteps(); ++i)
        if (cellRect (i).expanded (2.0f).contains (pt)) return i;
    return -1;
}

void StepGrid::paint (Graphics& g)
{
    const auto& t = owner.theme();
    const auto pat = proc.getPattern();
    const int playing = owner.playingStep();
    const uint32_t mask = owner.playingSlices();

    for (int b = 0; b < pat.bars; ++b)
    {
        auto c = cellRect (b * kStepsPerBar);
        g.setColour (t.textDim);
        g.setFont (font (11.0f, true));
        g.drawText ("BAR " + String (b + 1), Rectangle<float> (0, c.getY(), 32.0f, c.getHeight()), Justification::centred);
    }

    for (int i = 0; i < pat.numSteps(); ++i)
    {
        auto r = cellRect (i);
        const int sl = pat.steps[(size_t) i];
        const bool rest = sl < 0;
        const auto roleCol = rest ? t.cellOff : t.roles[(size_t) pat.roles[(size_t) (sl % pat.numSlices)]];
        g.setColour (rest ? t.cellOff : roleCol.withAlpha (0.28f));
        g.fillRoundedRectangle (r, t.corner);
        if (! rest)
        {
            const float v = (float) pat.velocity[(size_t) i] / 127.0f;
            g.setColour (roleCol.withAlpha (0.85f));
            g.fillRoundedRectangle (r.withTrimmedTop (r.getHeight() * (1.0f - v * 0.35f)), t.corner);
        }
        if (i == playing)
        {
            g.setColour (t.playhead);
            g.drawRoundedRectangle (r.expanded (1.0f), t.corner, 2.0f);
        }
        else if (i % 4 == 0)
        {
            g.setColour (t.panelEdge);
            g.drawRoundedRectangle (r, t.corner, 1.0f);
        }
        g.setColour (rest ? t.textDim : t.text);
        g.setFont (font (jmin (17.0f, r.getHeight() * 0.42f), true));
        g.drawText (rest ? String ("-") : sliceLabel (sl), r.withTrimmedBottom (r.getHeight() * 0.3f), Justification::centred);
        if (! rest)
        {
            g.setFont (font (9.5f));
            g.setColour (t.bgBottom.withAlpha (0.85f));
            g.drawText (String::charToString ((juce_wchar) roleLetter (pat.roles[(size_t) sl])), r.withTrimmedTop (r.getHeight() * 0.6f), Justification::centred);
        }
        // what actually played on this step, when the variation changed it
        if (i == playing && mask != 0 && (rest || (mask & ~(1u << sl)) != 0))
        {
            String played;
            for (int k = 0; k < 32; ++k) if (mask & (1u << k)) played << (played.isEmpty() ? "" : ",") << (k + 1);
            g.setColour (t.accent);
            g.setFont (font (10.0f, true));
            g.drawText (played, r.withHeight (12.0f).translated (0, -1), Justification::centredRight);
        }
    }
}

void StepGrid::setStep (int step, int slice)
{
    auto pat = proc.getPattern();
    if (step < 0 || step >= pat.numSteps()) return;
    pat.steps[(size_t) step] = (int8_t) slice;
    proc.setPattern (pat);
    if (slice >= 0) owner.setHint ("Step " + String (step % 16 + 1) + " of bar " + String (step / 16 + 1) + " plays slice " + sliceLabel (slice)
                                   + " (" + roleName (pat.roles[(size_t) slice]) + ")");
    repaint();
}

void StepGrid::mouseDown (const MouseEvent& e)
{
    dragStep = stepAt (e.position);
    if (dragStep < 0) return;
    const auto pat = proc.getPattern();
    dragStartSlice = pat.steps[(size_t) dragStep];
    if (e.mods.isPopupMenu())
    {
        PopupMenu m, sliceMenu;
        for (int s = 0; s < pat.numSlices; ++s)
            sliceMenu.addItem (100 + s, "Slice " + String (s + 1) + "  (" + roleName (pat.roles[(size_t) s]) + ")", true, s == dragStartSlice);
        m.addSubMenu ("Slice", sliceMenu);
        m.addItem (1, "Rest", true, dragStartSlice < 0);
        m.addSeparator();
        const int v = pat.velocity[(size_t) dragStep];
        m.addItem (2, "Accent (127)", true, v >= 120);
        m.addItem (3, "Normal (100)", true, v > 70 && v < 120);
        m.addItem (4, "Ghost (60)", true, v <= 70);
        const int step = dragStep;
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (this).withMousePosition(), [this, step] (int r)
        {
            auto p = proc.getPattern();
            if (r >= 100) p.steps[(size_t) step] = (int8_t) (r - 100);
            else if (r == 1) p.steps[(size_t) step] = (int8_t) kRest;
            else if (r == 2) p.velocity[(size_t) step] = 127;
            else if (r == 3) p.velocity[(size_t) step] = 100;
            else if (r == 4) p.velocity[(size_t) step] = 60;
            else return;
            proc.setPattern (p);
            repaint();
        });
        dragStep = -1;
        return;
    }
    if (dragStartSlice >= 0) proc.audition (dragStartSlice);
}

void StepGrid::mouseDrag (const MouseEvent& e)
{
    if (dragStep < 0) return;
    const auto pat = proc.getPattern();
    const int delta = -e.getDistanceFromDragStartY() / 8;
    const int start = dragStartSlice < 0 ? 0 : dragStartSlice;
    const int sl = jlimit (0, pat.numSlices - 1, start + delta);
    if (sl != pat.steps[(size_t) dragStep]) { setStep (dragStep, sl); proc.audition (sl); }
}

void StepGrid::mouseUp (const MouseEvent&) { dragStep = -1; }

void StepGrid::mouseDoubleClick (const MouseEvent& e)
{
    const int st = stepAt (e.position);
    if (st < 0) return;
    const auto pat = proc.getPattern();
    setStep (st, pat.steps[(size_t) st] < 0 ? (st % pat.numSlices) : kRest);
}

void StepGrid::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w)
{
    const int st = stepAt (e.position);
    if (st < 0) return;
    const auto pat = proc.getPattern();
    const int cur = pat.steps[(size_t) st] < 0 ? 0 : pat.steps[(size_t) st];
    const int sl = jlimit (0, pat.numSlices - 1, cur + (w.deltaY > 0 ? 1 : -1));
    setStep (st, sl);
}

// =============================================================================================
KeyMap::KeyMap (AmenMapperProcessor& p, AmenMapperEditor& o) : proc (p), owner (o)
{
    setTooltip ("The slice map: which key plays each slice in your sampler. Click to hear a slice, right-click to set its role (roles steer Same Role reordering and snare fills).");
}

int KeyMap::sliceAt (Point<float> pt) const
{
    const auto pat = proc.getPattern();
    const float w = (float) getWidth() / (float) pat.numSlices;
    const int i = (int) (pt.x / w);
    return i >= 0 && i < pat.numSlices ? i : -1;
}

void KeyMap::paint (Graphics& g)
{
    const auto& t = owner.theme();
    const auto pat = proc.getPattern();
    const auto s = proc.currentSettings();
    const float w = (float) getWidth() / (float) pat.numSlices;
    const int last = owner.lastSlice();
    for (int i = 0; i < pat.numSlices; ++i)
    {
        auto r = Rectangle<float> (w * (float) i, 0, w, (float) getHeight()).reduced (1.0f, 0);
        const auto col = t.roles[(size_t) pat.roles[(size_t) i]];
        const int note = sliceToNote (s, i);
        const bool black = MidiMessage::isMidiNoteBlack (note);
        g.setColour (black ? t.panel.darker (0.35f) : t.panel.brighter (0.06f));
        g.fillRoundedRectangle (r, t.corner);
        g.setColour (col.withAlpha (i == last ? 1.0f : 0.75f));
        g.fillRoundedRectangle (r.removeFromBottom (i == last ? 9.0f : 5.0f), 2.0f);
        auto rr = Rectangle<float> (w * (float) i, 0, w, (float) getHeight() - 8.0f);
        g.setColour (t.text);
        g.setFont (font (w > 40.0f ? 14.0f : 11.0f, true));
        g.drawText (String (i + 1), rr.removeFromTop (rr.getHeight() * 0.42f), Justification::centredBottom);
        g.setFont (font (w > 40.0f ? 10.5f : 8.5f));
        g.setColour (t.textDim);
        g.drawText (MidiMessage::getMidiNoteName (note, true, true, 3), rr.removeFromTop (rr.getHeight() * 0.5f), Justification::centred);
        g.setColour (col);
        g.drawText (w > 40.0f ? String (roleName (pat.roles[(size_t) i])) : String::charToString ((juce_wchar) roleLetter (pat.roles[(size_t) i])), rr, Justification::centredTop);
    }
}

void KeyMap::mouseDown (const MouseEvent& e)
{
    const int i = sliceAt (e.position);
    if (i < 0) return;
    if (e.mods.isPopupMenu())
    {
        const auto pat = proc.getPattern();
        PopupMenu m;
        for (int r = 0; r < (int) Role::Count; ++r) m.addItem (r + 1, roleName ((Role) r), true, pat.roles[(size_t) i] == (Role) r);
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (this).withMousePosition(), [this, i] (int r)
        {
            if (r <= 0) return;
            auto p = proc.getPattern();
            p.roles[(size_t) i] = (Role) (r - 1);
            proc.setPattern (p);
            repaint();
        });
        return;
    }
    proc.audition (i);
    owner.setHint ("Slice " + String (i + 1) + " is on " + MidiMessage::getMidiNoteName (sliceToNote (proc.currentSettings(), i), true, true, 3));
}

// =============================================================================================
void MidiDragButton::mouseDrag (const MouseEvent& e)
{
    if (dragging || e.getDistanceFromDragStart() < 8) return;
    dragging = true;
    const auto f = proc.exportMidi();
    if (f.existsAsFile()) DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
}

// =============================================================================================
AmenMapperEditor::Knob& AmenMapperEditor::knob (const char* id, const String& label)
{
    auto k = std::make_unique<Knob>();
    k->slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    k->slider.setTextBoxStyle (Slider::TextBoxBelow, false, 70, 16);
    k->label.setText (label, dontSendNotification);
    k->label.setJustificationType (Justification::centred);
    k->label.setFont (font (11.5f, true));
    k->att = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.params, id, k->slider);
    addAndMakeVisible (k->slider);
    addAndMakeVisible (k->label);
    auto& ref = *k;
    knobs[id] = std::move (k);
    return ref;
}

AmenMapperEditor::Choice& AmenMapperEditor::choice (const char* id, const String& label)
{
    auto c = std::make_unique<Choice>();
    if (auto* prm = dynamic_cast<AudioParameterChoice*> (proc.params.getParameter (id)))
        c->box.addItemList (prm->choices, 1);
    c->label.setText (label, dontSendNotification);
    c->label.setFont (font (11.5f, true));
    c->att = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.params, id, c->box);
    addAndMakeVisible (c->box);
    addAndMakeVisible (c->label);
    auto& ref = *c;
    choices[id] = std::move (c);
    return ref;
}

AmenMapperEditor::Toggle& AmenMapperEditor::toggle (const char* id, const String& label)
{
    auto t = std::make_unique<Toggle>();
    t->button.setButtonText (label);
    t->att = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.params, id, t->button);
    addAndMakeVisible (t->button);
    auto& ref = *t;
    toggles[id] = std::move (t);
    return ref;
}

AmenMapperEditor::AmenMapperEditor (AmenMapperProcessor& p)
    : AudioProcessorEditor (p), proc (p), grid (p, *this), keys (p, *this), midiButton (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (grid);
    addAndMakeVisible (keys);

    knob ("reorder", "REORDER").slider.setTooltip ("Chance that a step plays a different slice");
    choice ("reorderMode", "MODE").box.setTooltip ("Same Role swaps kick for kick and snare for snare; Neighbour picks a slice next to it; Any picks any slice");
    toggle ("keepDownbeats", "KEEP 1 + 3").button.setTooltip ("Beats 1 and 3 always play their own slice");
    knob ("drop", "DROP").slider.setTooltip ("Chance that a step is skipped");
    knob ("roll", "ROLL").slider.setTooltip ("Chance that a step ratchets");
    choice ("rollRate", "ROLL RATE");
    choice ("fillEvery", "FILL EVERY").box.setTooltip ("Write a fill at the end of every N bars");
    choice ("fillLength", "LENGTH");
    choice ("fillType", "TYPE").box.setTooltip ("Snare Roll, Stutter (repeat the last slice), Scatter (random slices), Reverse Run, Build (rate rises) or Mixed");
    choice ("fillRate", "RATE");
    knob ("swing", "SWING").slider.setTooltip ("Pushes the off-beat 16ths late (50% is straight)");
    knob ("gate", "GATE").slider.setTooltip ("Note length as a share of the step");
    knob ("humanize", "VEL HUMAN").slider.setTooltip ("Random velocity, plus or minus");
    knob ("baseNote", "BASE NOTE").slider.setTooltip ("The key of slice 1. Chop Shop maps slices from C1 (36).");
    choice ("layout", "KEYS");
    knob ("outChannel", "CHANNEL");
    choice ("runMode", "RUN").box.setTooltip ("Host Transport follows the DAW; Key Hold plays while any key is held; Internal uses PLAY and BPM");
    toggle ("play", "PLAY");
    knob ("bpm", "BPM").slider.setTooltip ("Tempo for Internal and Key Hold when the host gives none");
    toggle ("thru", "KEY THRU").button.setTooltip ("Play slices live from the slice keys while the pattern runs");
    toggle ("performKeys", "PERFORM KEYS").button.setTooltip ("Octave below the base note: C fill, D new seed, E straight, F stutter (hold)");
    toggle ("preview", "PREVIEW KIT").button.setTooltip ("A small built-in drum kit (one sound per role) so you can hear the pattern without a sampler");
    knob ("previewLevel", "LEVEL");
    toggle ("lock", "LOCK").button.setTooltip ("Repeat the same variation every loop");

    for (int i = 0; i < (int) themes().size(); ++i) themeBox.addItem (themes()[(size_t) i].name, i + 1);
    themeBox.onChange = [this] { applyTheme (themeBox.getSelectedItemIndex()); };
    themeBox.setTooltip ("Theme");
    addAndMakeVisible (themeBox);

    presetBox.onChange = [this]
    {
        const int id = presetBox.getSelectedId();
        if (id <= 0) return;
        if (id < 1000) proc.loadFactoryPreset (id - 1);
        else
        {
            const auto files = proc.userPresetFiles();
            if (id - 1000 < files.size()) proc.loadPresetFile (files[id - 1000]);
        }
        updatePatternControls();
    };
    addAndMakeVisible (presetBox);
    prevButton.onClick = [this] { proc.loadFactoryPreset ((proc.getCurrentProgram() + (int) factoryPresets().size() - 1) % (int) factoryPresets().size()); rebuildPresetMenu(); updatePatternControls(); };
    nextButton.onClick = [this] { proc.loadFactoryPreset ((proc.getCurrentProgram() + 1) % (int) factoryPresets().size()); rebuildPresetMenu(); updatePatternControls(); };
    saveButton.onClick = [this]
    {
        chooser = std::make_unique<FileChooser> ("Save preset", AmenMapperProcessor::userPresetFolder().getChildFile (proc.presetName + ".amenmap"), "*.amenmap");
        AmenMapperProcessor::userPresetFolder().createDirectory();
        chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles, [this] (const FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (f != File() && proc.saveUserPreset (f.getFileNameWithoutExtension())) { rebuildPresetMenu(); setHint ("Saved " + f.getFileName()); }
        });
    };
    for (auto* b : { &prevButton, &nextButton, &saveButton }) addAndMakeVisible (b);

    for (int s : { 4, 6, 8, 12, 16, 24, 32 }) slicesBox.addItem (String (s) + " slices", s);
    slicesBox.onChange = [this]
    {
        auto pat = proc.getPattern();
        const int n = slicesBox.getSelectedId();
        if (n <= 0 || n == pat.numSlices) return;
        const auto oldRoles = pat.rolesToString();
        pat = Pattern::straight (n, pat.bars);
        proc.setPattern (pat);
        setHint ("Map reset to " + String (n) + " slices, played in order");
    };
    for (int b : { 1, 2, 4 }) barsBox.addItem (String (b) + (b == 1 ? " bar" : " bars"), b);
    barsBox.onChange = [this]
    {
        auto pat = proc.getPattern();
        const int b = barsBox.getSelectedId();
        if (b <= 0 || b == pat.bars) return;
        for (int i = pat.numSteps(); i < b * kStepsPerBar; ++i)   // new bars continue the slice order
        {
            const int prev = i - pat.numSteps();
            pat.steps[(size_t) i] = pat.steps[(size_t) prev] < 0 ? (int8_t) kRest : (int8_t) ((i) % pat.numSlices);
            pat.velocity[(size_t) i] = pat.velocity[(size_t) prev];
        }
        pat.bars = b;
        proc.setPattern (pat);
    };
    slicesLabel.setText ("MAP", dontSendNotification);
    barsLabel.setText ("LOOP", dontSendNotification);
    for (auto* c : { &slicesBox, &barsBox }) addAndMakeVisible (c);

    straightButton.setTooltip ("Reset the pattern to play every slice in order");
    straightButton.onClick = [this] { auto pat = proc.getPattern(); auto r = pat.roles; pat = Pattern::straight (pat.numSlices, pat.bars); pat.roles = r; proc.setPattern (pat); };
    shuffleButton.setTooltip ("Write a new pattern: each step takes a random slice of the same role (beats 1 and 3 stay)");
    shuffleButton.onClick = [this]
    {
        auto pat = proc.getPattern();
        auto& rnd = Random::getSystemRandom();
        for (int i = 0; i < pat.numSteps(); ++i)
        {
            if (i % 8 == 0 || pat.steps[(size_t) i] < 0) continue;
            const auto role = pat.roles[(size_t) pat.steps[(size_t) i]];
            std::vector<int> c;
            for (int s = 0; s < pat.numSlices; ++s) if (pat.roles[(size_t) s] == role) c.push_back (s);
            if (! c.empty()) pat.steps[(size_t) i] = (int8_t) c[(size_t) rnd.nextInt ((int) c.size())];
        }
        proc.setPattern (pat);
    };
    reverseButton.setTooltip ("Play the loop's steps backwards");
    reverseButton.onClick = [this]
    {
        auto pat = proc.getPattern();
        std::reverse (pat.steps.begin(), pat.steps.begin() + pat.numSteps());
        std::reverse (pat.velocity.begin(), pat.velocity.begin() + pat.numSteps());
        proc.setPattern (pat);
    };
    copyButton.setTooltip ("Copy bar 1 into the other bars");
    copyButton.onClick = [this]
    {
        auto pat = proc.getPattern();
        for (int i = kStepsPerBar; i < pat.numSteps(); ++i) { pat.steps[(size_t) i] = pat.steps[(size_t) (i % kStepsPerBar)]; pat.velocity[(size_t) i] = pat.velocity[(size_t) (i % kStepsPerBar)]; }
        proc.setPattern (pat);
    };
    rollButton.setTooltip ("Roll a new variation seed");
    rollButton.onClick = [this] { proc.newSeed(); };
    midiButton.setTooltip ("Drag the pattern, with its variations and fills at this seed, into your DAW as a MIDI clip");
    for (auto* b : { &straightButton, &shuffleButton, &reverseButton, &copyButton, &rollButton, (TextButton*) &midiButton }) addAndMakeVisible (b);
    seedLabel.setJustificationType (Justification::centred);
    seedLabel.setFont (font (13.0f, true));
    seedLabel.setTooltip ("The variation seed: the same seed plays the same edits");
    addAndMakeVisible (seedLabel);

    hint = "Map a sliced break (Chop Shop, Simpler, any slicer) from the base note, route this MIDI to it, and press play.";
    rebuildPresetMenu();
    applyTheme (proc.themeIndex);
    updatePatternControls();
    setSize (W, H);
    startTimerHz (30);
}

AmenMapperEditor::~AmenMapperEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void AmenMapperEditor::applyTheme (int index)
{
    index = jlimit (0, (int) themes().size() - 1, index);
    proc.themeIndex = index;
    lnf.setTheme (themes()[(size_t) index]);
    themeBox.setSelectedItemIndex (index, dontSendNotification);
    const auto& t = lnf.theme();
    for (auto& [id, k] : knobs) { k->label.setColour (Label::textColourId, t.textDim); k->slider.setColour (Slider::textBoxTextColourId, t.text); }
    for (auto& [id, c] : choices) c->label.setColour (Label::textColourId, t.textDim);
    for (auto* l : { &slicesLabel, &barsLabel }) l->setColour (Label::textColourId, t.textDim);
    seedLabel.setColour (Label::textColourId, t.accent2);
    sendLookAndFeelChange();
    repaint();
}

void AmenMapperEditor::rebuildPresetMenu()
{
    presetBox.clear (dontSendNotification);
    const auto& fp = factoryPresets();
    std::string lastCat;
    for (int i = 0; i < (int) fp.size(); ++i)
    {
        if (fp[(size_t) i].category != lastCat) { presetBox.addSectionHeading (fp[(size_t) i].category); lastCat = fp[(size_t) i].category; }
        presetBox.addItem (fp[(size_t) i].name, i + 1);
    }
    const auto files = proc.userPresetFiles();
    if (! files.isEmpty())
    {
        presetBox.addSectionHeading ("User");
        for (int i = 0; i < files.size(); ++i) presetBox.addItem (files[i].getFileNameWithoutExtension(), 1000 + i);
    }
    presetBox.setText (proc.presetName, dontSendNotification);
}

void AmenMapperEditor::updatePatternControls()
{
    const auto pat = proc.getPattern();
    slicesBox.setSelectedId (pat.numSlices, dontSendNotification);
    if (slicesBox.getSelectedId() != pat.numSlices) slicesBox.setText (String (pat.numSlices) + " slices", dontSendNotification);
    barsBox.setSelectedId (pat.bars, dontSendNotification);
    if (barsBox.getSelectedId() != pat.bars) barsBox.setText (String (pat.bars) + " bars", dontSendNotification);
    presetBox.setText (proc.presetName, dontSendNotification);
    lastPatternVersion = proc.patternVersion.load();
    grid.repaint();
    keys.repaint();
}

void AmenMapperEditor::refreshNow() { timerCallback(); updatePatternControls(); }

void AmenMapperEditor::timerCallback()
{
    auto& pl = proc.player();
    const int step = pl.uiStep.load();
    const uint32_t mask = pl.uiSliceMask.load();
    const int hits = pl.uiHits.load();
    const bool fill = pl.uiFillBar.load();
    if (step != shownStep || mask != shownMask || hits != shownHits)
    {
        shownStep = step; shownMask = mask; shownHits = hits; shownSlice = pl.uiSlice.load();
        grid.repaint();
        keys.repaint();
    }
    if (fill != shownFill) { shownFill = fill; repaint (headerArea); }
    if (proc.seed.load() != shownSeed)
    {
        shownSeed = proc.seed.load();
        seedLabel.setText ("SEED " + String ((int) shownSeed).paddedLeft ('0', 4), dontSendNotification);
    }
    if (proc.patternVersion.load() != lastPatternVersion) updatePatternControls();
}

void AmenMapperEditor::paint (Graphics& g)
{
    const auto& t = lnf.theme();
    lnf.paintBackdrop (g, getWidth(), getHeight());

    // header
    g.setColour (t.text);
    g.setFont (font (26.0f, true));
    g.drawText ("AMEN MAPPER", headerArea.withTrimmedLeft (14).withWidth (220), Justification::centredLeft);
    g.setColour (t.textDim);
    g.setFont (font (11.0f));
    g.drawText ("break slice sequencer", headerArea.withTrimmedLeft (16).withWidth (220).translated (0, 17), Justification::centredLeft);
    if (shownFill)
    {
        g.setColour (t.accent);
        g.setFont (font (13.0f, true));
        g.drawText ("FILL", headerArea.withTrimmedLeft (205).withWidth (50), Justification::centredLeft);
    }

    // panels
    auto panel = [&] (Rectangle<int> r)
    {
        g.setColour (t.panel.withAlpha (0.85f));
        g.fillRoundedRectangle (r.toFloat(), t.corner + 2.0f);
        g.setColour (t.panelEdge);
        g.drawRoundedRectangle (r.toFloat().reduced (0.5f), t.corner + 2.0f, 1.0f);
    };
    panel (gridArea.expanded (8, 6).withTrimmedTop (-30));
    panel (keysArea.expanded (8, 6));
    for (auto& [r, title] : sections)
    {
        panel (r);
        g.setColour (t.accent);
        g.setFont (font (12.0f, true));
        g.drawText (title, r.withHeight (22).withTrimmedLeft (10), Justification::centredLeft);
    }

    // hint line
    g.setColour (t.textDim);
    g.setFont (font (12.0f));
    g.drawText (hint, hintArea.withTrimmedLeft (14), Justification::centredLeft);
}

void AmenMapperEditor::resized()
{
    auto area = getLocalBounds();
    headerArea = area.removeFromTop (52);
    hintArea = area.removeFromBottom (26);

    // header controls
    {
        auto h = headerArea.reduced (12, 11);
        h.removeFromLeft (260);
        themeBox.setBounds (h.removeFromRight (140));
        h.removeFromRight (16);
        midiButton.setBounds (h.removeFromRight (100));
        h.removeFromRight (16);
        saveButton.setBounds (h.removeFromRight (56));
        h.removeFromRight (4);
        nextButton.setBounds (h.removeFromRight (28));
        h.removeFromRight (2);
        presetBox.setBounds (h.removeFromRight (220));
        h.removeFromRight (2);
        prevButton.setBounds (h.removeFromRight (28));
    }

    area.reduce (14, 0);
    // pattern toolbar
    auto bar = area.removeFromTop (34).withTrimmedTop (8).withTrimmedBottom (2);
    bar.removeFromLeft (8);
    slicesBox.setBounds (bar.removeFromLeft (110));
    bar.removeFromLeft (6);
    barsBox.setBounds (bar.removeFromLeft (84));
    bar.removeFromLeft (14);
    for (auto* b : { &straightButton, &shuffleButton, &reverseButton, &copyButton }) { b->setBounds (bar.removeFromLeft (92)); bar.removeFromLeft (4); }
    bar.removeFromRight (8);
    rollButton.setBounds (bar.removeFromRight (92));
    bar.removeFromRight (4);
    toggles["lock"]->button.setBounds (bar.removeFromRight (60));
    bar.removeFromRight (4);
    seedLabel.setBounds (bar.removeFromRight (96));

    area.removeFromTop (6);
    gridArea = area.removeFromTop (196).reduced (8, 0);
    grid.setBounds (gridArea);
    area.removeFromTop (14);
    keysArea = area.removeFromTop (58).reduced (8, 0);
    keys.setBounds (keysArea);
    area.removeFromTop (14);

    // control sections
    sections.clear();
    auto ctl = area.withTrimmedBottom (6);
    const int gap = 8;
    auto take = [&] (int w, const char* title) { auto r = ctl.removeFromLeft (w); ctl.removeFromLeft (gap); sections.push_back ({ r, title }); return r.reduced (10, 0).withTrimmedTop (24).withTrimmedBottom (8); };

    auto placeKnob = [this] (const char* id, Rectangle<int> r)
    {
        auto& k = *knobs[id];
        k.label.setBounds (r.removeFromTop (16));
        k.slider.setBounds (r);
    };
    auto placeChoice = [this] (const char* id, Rectangle<int> r)
    {
        auto& c = *choices[id];
        c.label.setBounds (r.removeFromTop (16));
        c.box.setBounds (r.removeFromTop (24));
    };

    const int total = ctl.getWidth() - 4 * gap;
    {
        auto r = take (total * 30 / 100, "VARIATION");
        auto top = r.removeFromTop (r.getHeight() * 55 / 100);
        const int kw = top.getWidth() / 3;
        placeKnob ("reorder", top.removeFromLeft (kw));
        placeKnob ("drop", top.removeFromLeft (kw));
        placeKnob ("roll", top);
        r.removeFromTop (4);
        auto row = r.removeFromTop (40);
        placeChoice ("reorderMode", row.removeFromLeft (row.getWidth() * 55 / 100).withTrimmedRight (6));
        placeChoice ("rollRate", row);
        r.removeFromTop (6);
        toggles["keepDownbeats"]->button.setBounds (r.removeFromTop (24).withWidth (110));
    }
    {
        auto r = take (total * 18 / 100, "FILLS");
        for (auto* id : { "fillEvery", "fillLength", "fillType", "fillRate" }) { placeChoice (id, r.removeFromTop (40)); r.removeFromTop (3); }
    }
    {
        auto r = take (total * 20 / 100, "GROOVE");
        auto top = r.removeFromTop (r.getHeight() * 55 / 100);
        const int kw = top.getWidth() / 2;
        placeKnob ("swing", top.removeFromLeft (kw));
        placeKnob ("gate", top);
        r.removeFromTop (4);
        placeKnob ("humanize", r.withSizeKeepingCentre (kw, r.getHeight()));
    }
    {
        auto r = take (total * 14 / 100, "SLICE MAP");
        auto top = r.removeFromTop (r.getHeight() * 55 / 100);
        placeKnob ("baseNote", top);
        r.removeFromTop (4);
        placeChoice ("layout", r.removeFromTop (40));
        r.removeFromTop (4);
        auto ch = r;
        auto& k = *knobs["outChannel"];
        k.slider.setSliderStyle (Slider::IncDecButtons);
        k.slider.setTextBoxStyle (Slider::TextBoxLeft, false, 40, 20);
        k.label.setBounds (ch.removeFromTop (16));
        k.slider.setBounds (ch.removeFromTop (24));
    }
    {
        auto r = ctl;
        sections.push_back ({ r, "PLAY" });
        r = r.reduced (10, 0).withTrimmedTop (24).withTrimmedBottom (8);
        placeChoice ("runMode", r.removeFromTop (40));
        r.removeFromTop (4);
        auto row = r.removeFromTop (r.getHeight() * 52 / 100);
        auto left = row.removeFromLeft (row.getWidth() / 2);
        placeKnob ("bpm", left);
        toggles["play"]->button.setBounds (row.removeFromTop (24).reduced (4, 0));
        row.removeFromTop (6);
        placeKnob ("previewLevel", row);
        r.removeFromTop (4);
        const int bw = r.getWidth() / 2;
        auto r1 = r.removeFromTop (24);
        toggles["thru"]->button.setBounds (r1.removeFromLeft (bw).reduced (2, 0));
        toggles["preview"]->button.setBounds (r1.reduced (2, 0));
        r.removeFromTop (4);
        toggles["performKeys"]->button.setBounds (r.removeFromTop (24).reduced (2, 0));
    }
}

} // namespace amen
