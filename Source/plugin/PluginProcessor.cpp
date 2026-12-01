#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace amen
{

namespace
{
    template <typename Fn>
    juce::StringArray namesOf (int count, Fn fn)
    {
        juce::StringArray a;
        for (int i = 0; i < count; ++i) a.add (fn (i));
        return a;
    }

    juce::String pct (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; }
    juce::String noteName (int v, int) { return juce::MidiMessage::getMidiNoteName (v, true, true, 3); }

    template <typename Arr>
    int indexOf (const Arr& arr, int value, int fallback)
    {
        for (size_t i = 0; i < arr.size(); ++i) if (arr[i] == value) return (int) i;
        return fallback;
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout AmenMapperProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    auto id = [] (const char* s) { return ParameterID { s, 1 }; };
    auto fAttr = [] (auto fn) { return AudioParameterFloatAttributes().withStringFromValueFunction (fn); };

    // variation
    l.add (std::make_unique<AudioParameterFloat> (id ("reorder"), "Reorder", NormalisableRange<float> (0.0f, 1.0f), 0.0f, fAttr (pct)));
    l.add (std::make_unique<AudioParameterChoice> (id ("reorderMode"), "Reorder Mode",
                                                   namesOf ((int) ReorderMode::Count, [] (int i) { return reorderModeName ((ReorderMode) i); }), 0));
    l.add (std::make_unique<AudioParameterBool> (id ("keepDownbeats"), "Keep Downbeats", true));
    l.add (std::make_unique<AudioParameterFloat> (id ("drop"), "Drop", NormalisableRange<float> (0.0f, 1.0f), 0.0f, fAttr (pct)));
    l.add (std::make_unique<AudioParameterFloat> (id ("roll"), "Roll", NormalisableRange<float> (0.0f, 1.0f), 0.0f, fAttr (pct)));
    l.add (std::make_unique<AudioParameterChoice> (id ("rollRate"), "Roll Rate", StringArray { "1/32", "1/48", "1/64" }, 0));
    // fills
    l.add (std::make_unique<AudioParameterChoice> (id ("fillEvery"), "Fill Every", StringArray { "Off", "1 bar", "2 bars", "4 bars", "8 bars", "16 bars" }, 0));
    l.add (std::make_unique<AudioParameterChoice> (id ("fillLength"), "Fill Length", StringArray { "1/8", "1 beat", "2 beats", "1 bar" }, 1));
    l.add (std::make_unique<AudioParameterChoice> (id ("fillType"), "Fill Type",
                                                   namesOf ((int) FillType::Count, [] (int i) { return fillTypeName ((FillType) i); }), 0));
    l.add (std::make_unique<AudioParameterChoice> (id ("fillRate"), "Fill Rate", StringArray { "1/16", "1/32", "1/48", "1/64" }, 1));
    // groove
    l.add (std::make_unique<AudioParameterFloat> (id ("swing"), "Swing", NormalisableRange<float> (0.5f, 0.75f), 0.5f, fAttr (pct)));
    l.add (std::make_unique<AudioParameterFloat> (id ("gate"), "Gate", NormalisableRange<float> (0.1f, 1.0f), 0.9f, fAttr (pct)));
    l.add (std::make_unique<AudioParameterInt> (id ("humanize"), "Velocity Humanize", 0, 40, 0));
    l.add (std::make_unique<AudioParameterBool> (id ("lock"), "Lock Variation", false));
    // map + routing
    l.add (std::make_unique<AudioParameterInt> (id ("baseNote"), "Base Note", 12, 108, 36, AudioParameterIntAttributes().withStringFromValueFunction (noteName)));
    l.add (std::make_unique<AudioParameterChoice> (id ("layout"), "Key Layout", StringArray { "Chromatic", "White Keys" }, 0));
    l.add (std::make_unique<AudioParameterInt> (id ("outChannel"), "Output Channel", 1, 16, 1));
    l.add (std::make_unique<AudioParameterChoice> (id ("runMode"), "Run Mode",
                                                   namesOf ((int) RunMode::Count, [] (int i) { return runModeName ((RunMode) i); }), 0));
    l.add (std::make_unique<AudioParameterBool> (id ("play"), "Internal Play", false));
    l.add (std::make_unique<AudioParameterFloat> (id ("bpm"), "Internal BPM", NormalisableRange<float> (60.0f, 220.0f, 0.1f), 165.0f));
    l.add (std::make_unique<AudioParameterBool> (id ("thru"), "Key Thru", true));
    l.add (std::make_unique<AudioParameterBool> (id ("performKeys"), "Perform Keys", true));
    l.add (std::make_unique<AudioParameterBool> (id ("preview"), "Preview Kit", false));
    l.add (std::make_unique<AudioParameterFloat> (id ("previewLevel"), "Preview Level", NormalisableRange<float> (0.0f, 1.0f), 0.7f, fAttr (pct)));
    return l;
}

juce::AudioProcessor::BusesProperties AmenMapperProcessor::makeBuses()
{
#if JucePlugin_IsMidiEffect
    return BusesProperties();
#else
    return BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true);
#endif
}

AmenMapperProcessor::AmenMapperProcessor()
    : AudioProcessor (makeBuses()),
      params (*this, nullptr, "AmenMapperParams", createLayout())
{
    midiIn.reserve (1024);
    midiOut.reserve (2048);
    sharedPattern = factoryPresets()[0].pattern;
    if (wrapperType == wrapperType_Standalone)
    {
        // standalone: audible straight away, on its own clock
        setParam ("runMode", (float) RunMode::Internal);
        setParam ("play", 1.0f);
        setParam ("preview", 1.0f);
        loadFactoryPreset (3);
    }
}

bool AmenMapperProcessor::isMidiEffect() const
{
#if JucePlugin_IsMidiEffect
    return true;
#else
    return false;
#endif
}

bool AmenMapperProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
#if JucePlugin_IsMidiEffect
    juce::ignoreUnused (layouts);
    return true;
#else
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
#endif
}

void AmenMapperProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    mapper.prepare (sampleRate);
    drums.prepare (sampleRate);
    patternDirty = true;
    auditionNote = -1;
}

void AmenMapperProcessor::setParam (const char* id, float plainValue)
{
    if (auto* prm = params.getParameter (id))
        prm->setValueNotifyingHost (prm->convertTo0to1 (plainValue));
}

Settings AmenMapperProcessor::currentSettings() const
{
    Settings s;
    s.reorder = p ("reorder");
    s.reorderMode = (ReorderMode) (int) p ("reorderMode");
    s.keepDownbeats = p ("keepDownbeats") > 0.5f;
    s.drop = p ("drop");
    s.roll = p ("roll");
    s.rollDiv = kRollDivs[(size_t) juce::jlimit (0, (int) kRollDivs.size() - 1, (int) p ("rollRate"))];
    s.fillEvery = kFillEveryBars[(size_t) juce::jlimit (0, (int) kFillEveryBars.size() - 1, (int) p ("fillEvery"))];
    s.fillSteps = kFillLengthSteps[(size_t) juce::jlimit (0, (int) kFillLengthSteps.size() - 1, (int) p ("fillLength"))];
    s.fillType = (FillType) (int) p ("fillType");
    s.fillDiv = kFillRateDivs[(size_t) juce::jlimit (0, (int) kFillRateDivs.size() - 1, (int) p ("fillRate"))];
    s.swing = p ("swing");
    s.gate = p ("gate");
    s.velHumanize = (int) p ("humanize");
    s.lock = p ("lock") > 0.5f;
    s.baseNote = (int) p ("baseNote");
    s.layout = (Layout) (int) p ("layout");
    s.outChannel = (int) p ("outChannel");
    s.runMode = (RunMode) (int) p ("runMode");
    s.internalPlay = p ("play") > 0.5f;
    s.internalBpm = p ("bpm");
    s.thru = p ("thru") > 0.5f;
    s.performKeys = p ("performKeys") > 0.5f;
    s.seed = seed.load();
    return s;
}

Pattern AmenMapperProcessor::getPattern() const
{
    const juce::SpinLock::ScopedLockType lock (patternLock);
    return sharedPattern;
}

void AmenMapperProcessor::setPattern (const Pattern& pat)
{
    {
        const juce::SpinLock::ScopedLockType lock (patternLock);
        sharedPattern = pat;
    }
    patternDirty = true;
    ++patternVersion;
}

void AmenMapperProcessor::newSeed()
{
    seed = 1u + (juce::Random::getSystemRandom().nextInt (9999));
}

void AmenMapperProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    buffer.clear();

    if (patternDirty.load())
    {
        const juce::SpinLock::ScopedTryLockType lock (patternLock);
        if (lock.isLocked())
        {
            audioPattern = sharedPattern;
            mapper.setPattern (audioPattern);
            patternDirty = false;
        }
    }
    const auto s = currentSettings();
    mapper.setSettings (s);

    Transport tr;
    if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition())
        {
            tr.playing = pos->getIsPlaying();
            if (auto ppq = pos->getPpqPosition()) tr.ppq = *ppq;
            else tr.playing = false;
            if (auto bpm = pos->getBpm()) tr.bpm = *bpm;
        }
    }
    if (wrapperType == wrapperType_Standalone) tr = Transport { false, 0.0, 0.0 };

    midiIn.clear();
    juce::MidiBuffer passLong;   // sysex etc. pass straight through
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (meta.numBytes <= 3)
        {
            MidiEvent e;
            e.sampleOffset = meta.samplePosition;
            e.status = meta.data[0];
            e.data1 = meta.numBytes > 1 ? meta.data[1] : 0;
            e.data2 = meta.numBytes > 2 ? meta.data[2] : 0;
            midiIn.push_back (e);
        }
        else passLong.addEvent (m, meta.samplePosition);
    }

    midiOut.clear();
    mapper.process (tr, n, midiIn, midiOut);

    // perform-key reshuffle picks a new seed
    const int rs = mapper.reshuffles.load();
    if (rs != lastReshuffles) { lastReshuffles = rs; seed = 1u + (uint32_t) (juce::Random::getSystemRandom().nextInt (9999)); }

    // click-to-audition from the editor
    const int aud = auditionSlice.exchange (-1);
    if (auditionNote >= 0)
    {
        auditionOffIn -= n;
        if (auditionOffIn <= 0 || aud >= 0) { midiOut.push_back (MidiEvent::noteOff (0, auditionCh, auditionNote)); auditionNote = -1; }
    }
    if (aud >= 0 && aud < audioPattern.numSlices)
    {
        auditionNote = sliceToNote (s, aud);
        auditionCh = s.outChannel;
        auditionOffIn = (int64_t) (0.15 * sr);
        midiOut.push_back (MidiEvent::noteOn (0, auditionCh, auditionNote, 110));
    }

    std::stable_sort (midiOut.begin(), midiOut.end(), [] (const MidiEvent& a, const MidiEvent& b) { return a.sampleOffset < b.sampleOffset; });

    midi.clear();
    for (const auto& e : midiOut)
    {
        const uint8_t bytes[3] = { e.status, e.data1, e.data2 };
        const int len = juce::MidiMessage::getMessageLengthFromFirstByte (e.status);
        midi.addEvent (bytes, len, juce::jlimit (0, juce::jmax (0, n - 1), e.sampleOffset));
    }
    for (const auto meta : passLong) midi.addEvent (meta.getMessage(), meta.samplePosition);

    // preview kit, sample-accurate
    if (p ("preview") > 0.5f && buffer.getNumChannels() > 0)
    {
        float* l = buffer.getWritePointer (0);
        float* r = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : l;
        const float level = p ("previewLevel") * (r == l ? 0.5f : 1.0f);
        int pos = 0;
        for (const auto& e : midiOut)
        {
            if (! e.isNoteOn() || e.channel() != s.outChannel) continue;
            const int at = juce::jlimit (0, n, e.sampleOffset);
            if (at > pos) { drums.render (l + pos, r + pos, at - pos, level); pos = at; }
            const int slice = noteToSlice (s, e.data1, audioPattern.numSlices);
            if (slice >= 0) drums.trigger (audioPattern.roles[(size_t) slice], e.data2, slice);
        }
        if (pos < n) drums.render (l + pos, r + pos, n - pos, level);
    }
}

// ---- presets ---------------------------------------------------------------------------------
void AmenMapperProcessor::loadFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    const auto& pr = list[(size_t) index];
    currentProgram = index;
    presetName = pr.name;
    const auto& f = pr.settings;
    setParam ("reorder", f.reorder);
    setParam ("reorderMode", (float) f.reorderMode);
    setParam ("keepDownbeats", f.keepDownbeats ? 1.0f : 0.0f);
    setParam ("drop", f.drop);
    setParam ("roll", f.roll);
    setParam ("rollRate", (float) indexOf (kRollDivs, f.rollDiv, 0));
    setParam ("fillEvery", (float) indexOf (kFillEveryBars, f.fillEvery, 0));
    setParam ("fillLength", (float) indexOf (kFillLengthSteps, f.fillSteps, 1));
    setParam ("fillType", (float) f.fillType);
    setParam ("fillRate", (float) indexOf (kFillRateDivs, f.fillDiv, 1));
    setParam ("swing", f.swing);
    setParam ("gate", f.gate);
    setParam ("humanize", (float) f.velHumanize);
    setPattern (pr.pattern);
}

void AmenMapperProcessor::setCurrentProgram (int index) { loadFactoryPreset (index); }

const juce::String AmenMapperProcessor::getProgramName (int index)
{
    const auto& list = factoryPresets();
    return index >= 0 && index < (int) list.size() ? juce::String (list[(size_t) index].name) : juce::String();
}

juce::File AmenMapperProcessor::userPresetFolder()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
        .getChildFile ("Amen Mapper").getChildFile ("Presets");
}

juce::Array<juce::File> AmenMapperProcessor::userPresetFiles() const
{
    auto files = userPresetFolder().findChildFiles (juce::File::findFiles, false, "*.amenmap");
    files.sort();
    return files;
}

bool AmenMapperProcessor::saveUserPreset (const juce::String& name)
{
    const auto clean = juce::File::createLegalFileName (name.trim());
    if (clean.isEmpty()) return false;
    userPresetFolder().createDirectory();
    presetName = clean;
    auto tree = stateTree();
    tree.removeProperty ("theme", nullptr);
    tree.removeProperty ("runMode", nullptr);
    if (auto xml = tree.createXml())
        return xml->writeTo (userPresetFolder().getChildFile (clean + ".amenmap"));
    return false;
}

bool AmenMapperProcessor::loadPresetFile (const juce::File& f)
{
    auto xml = juce::XmlDocument::parse (f);
    if (xml == nullptr) return false;
    auto tree = juce::ValueTree::fromXml (*xml);
    if (! tree.isValid()) return false;
    // keep routing and run mode: presets are musical
    const float keep[] = { p ("baseNote"), p ("layout"), p ("outChannel"), p ("runMode"), p ("play"), p ("bpm"), p ("thru"), p ("performKeys"), p ("preview"), p ("previewLevel") };
    const char* ids[] = { "baseNote", "layout", "outChannel", "runMode", "play", "bpm", "thru", "performKeys", "preview", "previewLevel" };
    const int theme = themeIndex;
    restoreTree (tree);
    for (size_t i = 0; i < std::size (ids); ++i) setParam (ids[i], keep[i]);
    themeIndex = theme;
    presetName = f.getFileNameWithoutExtension();
    return true;
}

// ---- state -----------------------------------------------------------------------------------
juce::ValueTree AmenMapperProcessor::stateTree() const
{
    auto tree = const_cast<juce::AudioProcessorValueTreeState&> (params).copyState();
    const auto pat = getPattern();
    juce::ValueTree pt ("Pattern");
    pt.setProperty ("slices", pat.numSlices, nullptr);
    pt.setProperty ("bars", pat.bars, nullptr);
    pt.setProperty ("steps", juce::String (pat.stepsToString()), nullptr);
    pt.setProperty ("roles", juce::String (pat.rolesToString()), nullptr);
    tree.appendChild (pt, nullptr);
    tree.setProperty ("seed", (int) seed.load(), nullptr);
    tree.setProperty ("theme", themeIndex, nullptr);
    tree.setProperty ("preset", presetName, nullptr);
    tree.setProperty ("version", 1, nullptr);
    return tree;
}

void AmenMapperProcessor::restoreTree (const juce::ValueTree& t)
{
    auto tree = t.createCopy();
    const auto pt = tree.getChildWithName ("Pattern");
    if (pt.isValid())
    {
        Pattern pat;
        pat.numSlices = juce::jlimit (1, kMaxSlices, (int) pt.getProperty ("slices", 16));
        if (! pat.stepsFromString (pt.getProperty ("steps").toString().toStdString()))
            pat = Pattern::straight (pat.numSlices, 1);
        pat.rolesFromString (pt.getProperty ("roles").toString().toStdString());
        for (auto& st : pat.steps) if (st >= pat.numSlices) st = (int8_t) (st % pat.numSlices);
        setPattern (pat);
        tree.removeChild (pt, nullptr);
    }
    seed = (uint32_t) juce::jmax (1, (int) tree.getProperty ("seed", 1));
    themeIndex = juce::jlimit (0, (int) themes().size() - 1, (int) tree.getProperty ("theme", themeIndex));
    presetName = tree.getProperty ("preset", presetName).toString();
    params.replaceState (tree);
}

void AmenMapperProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = stateTree().createXml()) copyXmlToBinary (*xml, dest);
}

void AmenMapperProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
    {
        auto tree = juce::ValueTree::fromXml (*xml);
        if (tree.hasType (params.state.getType())) restoreTree (tree);
    }
}

// ---- MIDI export -----------------------------------------------------------------------------
int AmenMapperProcessor::exportBars() const
{
    const auto pat = getPattern();
    const auto s = currentSettings();
    int bars = juce::jmax (4, pat.bars, s.fillEvery);
    bars = juce::jmin (16, ((bars + pat.bars - 1) / pat.bars) * pat.bars);
    return bars;
}

juce::File AmenMapperProcessor::exportMidi() const
{
    const auto pat = getPattern();
    const auto s = currentSettings();
    const int bars = exportBars();
    const auto events = renderClip (pat, s, bars);

    constexpr int tpq = 960;
    juce::MidiMessageSequence seq;
    seq.addEvent (juce::MidiMessage::textMetaEvent (3, "Amen Mapper"), 0);
    seq.addEvent (juce::MidiMessage::timeSignatureMetaEvent (4, 4), 0);
    const double bpm = s.internalBpm > 0 ? s.internalBpm : 165.0;
    seq.addEvent (juce::MidiMessage::tempoMetaEvent ((int) std::lround (60000000.0 / bpm)), 0);
    for (const auto& e : events)
    {
        const double on = std::round (e.ppq * tpq), off = std::round ((e.ppq + e.length) * tpq);
        seq.addEvent (juce::MidiMessage::noteOn (s.outChannel, e.note, (juce::uint8) e.velocity), on);
        seq.addEvent (juce::MidiMessage::noteOff (s.outChannel, e.note), juce::jmax (on + 1.0, off - 1.0));
    }
    seq.addEvent (juce::MidiMessage::endOfTrack(), bars * 4.0 * tpq);
    seq.updateMatchedPairs();

    juce::MidiFile mf;
    mf.setTicksPerQuarterNote (tpq);
    mf.addTrack (seq);

    auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Amen Mapper");
    dir.createDirectory();
    const auto file = dir.getChildFile (juce::File::createLegalFileName (presetName + " seed " + juce::String ((int) s.seed)) + ".mid");
    file.deleteFile();
    juce::FileOutputStream os (file);
    if (os.openedOk()) mf.writeTo (os, 1);
    return file;
}

juce::AudioProcessorEditor* AmenMapperProcessor::createEditor() { return new AmenMapperEditor (*this); }

} // namespace amen

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new amen::AmenMapperProcessor(); }
