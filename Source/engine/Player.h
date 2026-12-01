// Real-time side: turns rendered bars into MIDI at sample offsets, follows the host transport
// (or its own clock), handles live keys (thru, key-hold, perform zone) and keeps every note-on
// paired with a note-off. No allocation on the audio thread.
#pragma once

#include "Mapper.h"

#include <algorithm>
#include <atomic>
#include <cmath>

namespace amen
{

struct MidiEvent
{
    int sampleOffset = 0;
    uint8_t status = 0, data1 = 0, data2 = 0;
    static MidiEvent noteOn (int off, int ch, int note, int vel)  { return { off, (uint8_t) (0x90 | ((ch - 1) & 15)), (uint8_t) note, (uint8_t) vel }; }
    static MidiEvent noteOff (int off, int ch, int note)          { return { off, (uint8_t) (0x80 | ((ch - 1) & 15)), (uint8_t) note, 0 }; }
    bool isNoteOn() const  { return (status & 0xF0) == 0x90 && data2 > 0; }
    bool isNoteOff() const { return (status & 0xF0) == 0x80 || ((status & 0xF0) == 0x90 && data2 == 0); }
    int channel() const    { return (status & 15) + 1; }
};

struct Transport
{
    bool playing = false;
    double ppq = 0.0;
    double bpm = 0.0;      // 0 = unknown
};

// Keys in the perform zone, as offsets from (base note - 12).
enum PerformKey { kKeyFill = 0, kKeyReshuffle = 2, kKeyStraight = 4, kKeyStutter = 5 };

class Player
{
public:
    void prepare (double sampleRate);
    void setPattern (const Pattern& p) { pattern = p; }
    void setSettings (const Settings& s);
    const Settings& settings() const { return cfg; }
    const Pattern& currentPattern() const { return pattern; }

    // `in` and `out` must not alias. Events in `in` must be sorted by sampleOffset.
    template <typename InVec, typename OutVec>
    void process (const Transport& tr, int numSamples, const InVec& in, OutVec& out)
    {
        int a = 0;
        size_t i = 0;
        while (a < numSamples || i < in.size())
        {
            const int b = i < in.size() ? std::min (std::max (in[i].sampleOffset, a), numSamples) : numSamples;
            if (b > a) runSegment (tr, a, b, out);
            a = b;
            if (i < in.size()) { handleInput (in[i], a, out); ++i; }
            else break;
        }
    }

    template <typename OutVec>
    void allNotesOff (int offset, OutVec& out)
    {
        for (int k = 0; k < pendingCount; ++k)
            out.push_back (MidiEvent::noteOff (offset, pending[(size_t) k].ch, pending[(size_t) k].note));
        pendingCount = 0;
    }

    // UI feedback (read on the message thread)
    std::atomic<int> uiStep { -1 };         // step in the loop (0 .. bars*16-1), -1 when stopped
    std::atomic<int> uiSlice { -1 };        // last slice played
    std::atomic<int> uiKind { 0 };          // EventKind of the last hit
    std::atomic<int> uiHits { 0 };          // bumps on every note-on
    std::atomic<bool> uiFillBar { false };
    std::atomic<int> reshuffles { 0 };      // bumps when the reshuffle key is pressed
    std::atomic<uint32_t> uiSliceMask { 0 };// slices played during the current step (bit per slice)

    bool isRunning() const { return running; }
    const Perform& performState() const { return perform; }

private:
    struct Pending { double endPpq; uint8_t note; uint8_t ch; };

    template <typename OutVec> void runSegment (const Transport& tr, int a, int b, OutVec& out);
    template <typename OutVec> void handleInput (const MidiEvent& e, int offset, OutVec& out);
    template <typename OutVec> void emitRange (double p0, double p1, int a, double samplesPerPpq, OutVec& out);
    template <typename OutVec> void noteOffsBefore (double p1, double p0, int a, double samplesPerPpq, int maxOffset, OutVec& out);
    void addPending (double endPpq, int note, int ch);

    double bpmFor (const Transport& tr) const { return tr.bpm > 0.0 ? tr.bpm : cfg.internalBpm; }

    Pattern pattern;
    Settings cfg;
    Perform perform;
    double sr = 44100.0;
    double clock = 0.0;            // internal / key-hold clock, ppq
    double expected = 0.0;         // where the last segment ended, ppq
    bool running = false;
    bool needFlush = false;
    int held = 0;                  // keys held (key-hold mode)
    std::array<bool, 128> heldKeys {};
    std::array<int8_t, 128> thruMap {};   // live note -> output note it was sent as (-1 none)
    std::array<Pending, 256> pending {};
    int pendingCount = 0;
    int lastStep = -1;
    BarEvents scratch;
};

// ---- template definitions -------------------------------------------------------------------
template <typename OutVec>
void Player::noteOffsBefore (double p1, double p0, int a, double samplesPerPpq, int maxOffset, OutVec& out)
{
    for (int k = 0; k < pendingCount;)
    {
        auto& pd = pending[(size_t) k];
        if (pd.endPpq < p1)
        {
            const int off = std::clamp (a + (int) ((pd.endPpq - p0) * samplesPerPpq), a, maxOffset);
            out.push_back (MidiEvent::noteOff (off, pd.ch, pd.note));
            pending[(size_t) k] = pending[(size_t) --pendingCount];
        }
        else ++k;
    }
}

template <typename OutVec>
void Player::emitRange (double p0, double p1, int a, double samplesPerPpq, OutVec& out)
{
    const int64_t b0 = (int64_t) std::floor (p0 / kBarPpq);
    const int64_t b1 = (int64_t) std::floor ((p1 - 1e-9) / kBarPpq);
    for (int64_t bar = b0; bar <= b1; ++bar)
    {
        renderBar (pattern, cfg, bar, scratch, perform);
        const double barStart = (double) bar * kBarPpq;
        for (int k = 0; k < scratch.count; ++k)
        {
            const auto& e = scratch.ev[(size_t) k];
            const double t = barStart + e.ppq;
            if (t < p0 || t >= p1) continue;
            const int off = a + (int) ((t - p0) * samplesPerPpq);
            // retrigger: end a still-sounding copy of the same note first
            for (int q = 0; q < pendingCount; ++q)
                if (pending[(size_t) q].note == e.note)
                {
                    out.push_back (MidiEvent::noteOff (off, pending[(size_t) q].ch, e.note));
                    pending[(size_t) q] = pending[(size_t) --pendingCount];
                    break;
                }
            out.push_back (MidiEvent::noteOn (off, cfg.outChannel, e.note, e.velocity));
            addPending (t + e.length, e.note, cfg.outChannel);
            uiSlice = e.slice;
            uiKind = (int) e.kind;
            ++uiHits;
            uiSliceMask = (uint32_t) (uiSliceMask.load() | (1u << (e.slice & 31)));
        }
    }
}

template <typename OutVec>
void Player::runSegment (const Transport& tr, int a, int b, OutVec& out)
{
    const double bpm = bpmFor (tr);
    const double ppqPerSample = bpm / 60.0 / sr;
    const double samplesPerPpq = 1.0 / ppqPerSample;

    if (needFlush) { allNotesOff (a, out); needFlush = false; }
    bool shouldRun = false;
    double p0 = 0.0;
    switch (cfg.runMode)
    {
        case RunMode::Host:     shouldRun = tr.playing; p0 = tr.ppq + a * ppqPerSample; break;
        case RunMode::KeyHold:  shouldRun = held > 0;   p0 = clock; break;
        case RunMode::Internal: shouldRun = cfg.internalPlay; p0 = clock; break;
        default: break;
    }

    if (! shouldRun)
    {
        if (running) allNotesOff (a, out);
        running = false;
        uiStep = -1;
        lastStep = -1;
        return;
    }

    const double p1 = p0 + (b - a) * ppqPerSample;
    if (running && std::abs (p0 - expected) > 1e-6)
        allNotesOff (a, out);              // transport jumped (loop, locate): close everything
    running = true;

    noteOffsBefore (p1, p0, a, samplesPerPpq, b - 1, out);
    emitRange (p0, p1, a, samplesPerPpq, out);
    noteOffsBefore (p1, p0, a, samplesPerPpq, b - 1, out);   // very short notes inside the segment

    expected = p1;
    if (cfg.runMode != RunMode::Host) clock = p1;

    const int64_t bar = (int64_t) std::floor (p1 / kBarPpq);
    const int loopBar = (int) (((bar % pattern.bars) + pattern.bars) % pattern.bars);
    const int st = loopBar * kStepsPerBar + std::clamp ((int) std::floor ((p1 - (double) bar * kBarPpq) / kStepPpq), 0, kStepsPerBar - 1);
    if (st != lastStep) { lastStep = st; uiSliceMask = 0; }
    uiStep = st;
    uiFillBar = isFillBar (cfg, bar) || perform.fill;
}

template <typename OutVec>
void Player::handleInput (const MidiEvent& e, int offset, OutVec& out)
{
    const bool on = e.isNoteOn(), off = e.isNoteOff();
    if (! on && ! off) { auto copy = e; copy.sampleOffset = offset; out.push_back (copy); return; }
    const int note = e.data1;

    // perform zone: the octave below the base note
    const int zone = cfg.baseNote - 12;
    if (cfg.performKeys && note >= zone && note < cfg.baseNote)
    {
        switch (note - zone)
        {
            case kKeyFill:      perform.fill = on; break;
            case kKeyReshuffle: if (on) ++reshuffles; break;
            case kKeyStraight:  perform.straight = on; break;
            case kKeyStutter:   perform.stutterSlice = on ? std::max (0, uiSlice.load()) : kRest; break;
            default: break;
        }
        return;
    }

    if (cfg.runMode == RunMode::KeyHold)
    {
        if (on && ! heldKeys[(size_t) note]) { heldKeys[(size_t) note] = true; if (held++ == 0) { clock = 0.0; expected = 0.0; running = false; } }
        if (off && heldKeys[(size_t) note]) { heldKeys[(size_t) note] = false; --held; }
        return;
    }

    const int slice = (note - cfg.baseNote);
    const bool inZone = slice >= 0 && slice < pattern.numSlices;
    if (! inZone) { auto copy = e; copy.sampleOffset = offset; out.push_back (copy); return; }
    if (! cfg.thru) return;

    // live slice keys come in chromatic and go out in the output layout
    if (on)
    {
        const int outNote = sliceToNote (cfg, slice);
        thruMap[(size_t) note] = (int8_t) outNote;
        out.push_back (MidiEvent::noteOn (offset, cfg.outChannel, outNote, e.data2));
        uiSlice = slice;
        ++uiHits;
    }
    else if (thruMap[(size_t) note] >= 0)
    {
        out.push_back (MidiEvent::noteOff (offset, cfg.outChannel, thruMap[(size_t) note]));
        thruMap[(size_t) note] = -1;
    }
}

} // namespace amen
