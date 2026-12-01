// Renders the editor to PNGs (one per theme) for the docs, smoke-tests the processor (MIDI out
// against a fake host transport, state round trip, MIDI clip export, preview kit), and, if paths
// to built VST3 bundles are given, loads each one like a host would.
#include "../Source/plugin/PluginEditor.h"

namespace
{
    struct FakeHead : juce::AudioPlayHead
    {
        double ppq = 0.0, bpm = 170.0;
        bool playing = true;
        juce::Optional<PositionInfo> getPosition() const override
        {
            PositionInfo p;
            p.setIsPlaying (playing);
            p.setPpqPosition (ppq);
            p.setBpm (bpm);
            return p;
        }
    };
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File outDir (argc > 1 ? juce::String (argv[1]) : juce::File::getCurrentWorkingDirectory().getFullPathName());
    outDir.createDirectory();
    int failures = 0;
    auto check = [&] (bool ok, const juce::String& what) { std::printf ("%s  %s\n", ok ? "ok  " : "FAIL", what.toRawUTF8()); if (! ok) ++failures; };

    amen::AmenMapperProcessor proc;
    FakeHead head;
    proc.setPlayHead (&head);
    proc.setPlayConfigDetails (0, 2, 48000.0, 512);
    proc.prepareToPlay (48000.0, 512);
    proc.loadFactoryPreset (3);   // Rolling Roller
    proc.seed = 1207;
    if (auto* prm = proc.params.getParameter ("preview")) prm->setValueNotifyingHost (1.0f);
    if (auto* prm = proc.params.getParameter ("fillEvery")) prm->setValueNotifyingHost (prm->convertTo0to1 (2.0f));   // every 2 bars

    juce::AudioBuffer<float> buf (2, 512);
    juce::MidiBuffer midi;
    int ons = 0, offs = 0;
    double peak = 0;
    const double ppqPerBlock = 512.0 / 48000.0 * head.bpm / 60.0;
    // play to the middle of bar 2's last beat so the fill shows
    while (head.ppq < 7.3)
    {
        midi.clear();
        proc.processBlock (buf, midi);
        for (const auto m : midi) { ons += m.getMessage().isNoteOn(); offs += m.getMessage().isNoteOff(); }
        peak = juce::jmax (peak, (double) buf.getMagnitude (0, 512));
        head.ppq += ppqPerBlock;
    }
    check (ons >= 28 && ons <= 80, "MIDI out follows the host (" + juce::String (ons) + " note-ons in ~2 bars)");
    check (offs >= ons - 2, "note-offs keep up with note-ons");
    check (peak > 0.05, "preview kit is audible (peak " + juce::String (peak, 3) + ")");

    for (int t = 0; t < (int) amen::themes().size(); ++t)
    {
        proc.themeIndex = t;
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        ed->setSize (amen::AmenMapperEditor::W, amen::AmenMapperEditor::H);
        if (auto* e = dynamic_cast<amen::AmenMapperEditor*> (ed.get())) e->refreshNow();
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        auto name = amen::themes()[(size_t) t].name.toLowerCase().replaceCharacter (' ', '-');
        juce::FileOutputStream os (outDir.getChildFile ("theme-" + name + ".png"));
        os.setPosition (0); os.truncate();
        juce::PNGImageFormat().writeImageToStream (img, os);
    }
    proc.themeIndex = 0;

    // state round trip keeps the pattern, roles, seed and parameters
    {
        auto pat = proc.getPattern();
        pat.steps[5] = 9; pat.velocity[5] = 127; pat.roles[9] = amen::Role::Cymbal;
        proc.setPattern (pat);
        if (auto* prm = proc.params.getParameter ("reorder")) prm->setValueNotifyingHost (0.66f);
        juce::MemoryBlock state;
        proc.getStateInformation (state);
        amen::AmenMapperProcessor p2;
        p2.setStateInformation (state.getData(), (int) state.getSize());
        const auto q = p2.getPattern();
        check (q.steps == pat.steps && q.velocity == pat.velocity && q.roles == pat.roles && q.numSlices == pat.numSlices, "pattern restored from state");
        check (p2.seed.load() == 1207u, "seed restored");
        check (std::abs (p2.params.getRawParameterValue ("reorder")->load() - 0.66f) < 0.01f, "parameters restored");
    }

    // MIDI clip export
    {
        const auto f = proc.exportMidi();
        juce::MidiFile mf;
        juce::FileInputStream in (f);
        int notes = 0;
        if (in.openedOk() && mf.readFrom (in))
            for (int i = 0; i < mf.getTrack (0)->getNumEvents(); ++i) notes += mf.getTrack (0)->getEventPointer (i)->message.isNoteOn();
        check (notes >= 40, "MIDI clip export " + f.getFileName() + " (" + juce::String (notes) + " notes, " + juce::String (proc.exportBars()) + " bars)");
    }

    // every factory preset loads and plays
    {
        bool allPlay = true;
        for (int i = 0; i < proc.getNumPrograms(); ++i)
        {
            proc.setCurrentProgram (i);
            head.ppq = 0.0;
            int n = 0;
            for (int b = 0; b < 140; ++b)
            {
                midi.clear(); proc.processBlock (buf, midi);
                for (const auto m : midi) n += m.getMessage().isNoteOn();
                head.ppq += ppqPerBlock;
            }
            allPlay = allPlay && n > 4;
        }
        check (allPlay, "all " + juce::String (proc.getNumPrograms()) + " factory presets play");
    }

    juce::VST3PluginFormat vst3;
    for (int i = 2; i < argc; ++i)
    {
        juce::OwnedArray<juce::PluginDescription> found;
        vst3.findAllTypesForFile (found, argv[i]);
        check (found.size() == 1, "found plugin in " + juce::String (argv[i]));
        if (found.isEmpty()) continue;
        juce::String err;
        auto inst = vst3.createInstanceFromDescription (*found[0], 48000.0, 512, err);
        check (inst != nullptr, "instantiated " + found[0]->name + " " + err);
        if (inst == nullptr) continue;
        std::printf ("      %s: instrument=%d outputs=%d midiIn=%d midiOut=%d\n", found[0]->name.toRawUTF8(), (int) found[0]->isInstrument,
                     inst->getTotalNumOutputChannels(), (int) inst->acceptsMidi(), (int) inst->producesMidi());
        FakeHead h2;
        inst->setPlayHead (&h2);
        inst->prepareToPlay (48000.0, 512);
        juce::AudioBuffer<float> b (juce::jmax (2, inst->getTotalNumOutputChannels()), 512);
        juce::MidiBuffer m;
        int n = 0;
        for (int k = 0; k < 120; ++k)
        {
            m.clear();
            inst->processBlock (b, m);
            for (const auto e : m) n += e.getMessage().isNoteOn();
            h2.ppq += ppqPerBlock;
        }
        check (n > 8, found[0]->name + " sends MIDI notes with the host playing (" + juce::String (n) + ")");
        std::unique_ptr<juce::AudioProcessorEditor> ed (inst->createEditorIfNeeded());
        check (ed != nullptr, "editor opens");
        ed.reset();
        inst->releaseResources();
    }
    return failures == 0 ? 0 : 1;
}
