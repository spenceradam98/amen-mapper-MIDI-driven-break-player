// Engine tests: no framework, just checks. Exit code is the number of failures.
#include "Mapper.h"
#include "Player.h"
#include "Presets.h"
#include "PreviewDrums.h"

#include <cmath>
#include <cstdio>
#include <map>
#include <set>
#include <string>
#include <vector>

using namespace amen;

static int failures = 0;
static void check (bool ok, const std::string& what)
{
    std::printf ("%s  %s\n", ok ? "ok  " : "FAIL", what.c_str());
    if (! ok) ++failures;
}
static bool near (double a, double b, double eps = 1e-9) { return std::abs (a - b) < eps; }

static std::vector<NoteEvent> bar (const Pattern& p, const Settings& s, int64_t b, const Perform& pf = {})
{
    BarEvents be;
    renderBar (p, s, b, be, pf);
    return { be.ev.begin(), be.ev.begin() + be.count };
}

// Runs the player for `seconds` against a steady host transport and returns all output events
// with absolute sample positions.
struct Out { int64_t pos; MidiEvent e; };
static std::vector<Out> runHost (Player& pl, double sr, double bpm, double seconds, int block = 512, double startPpq = 0.0)
{
    std::vector<Out> all;
    std::vector<MidiEvent> in, out;
    const int64_t total = (int64_t) (seconds * sr);
    for (int64_t pos = 0; pos < total; pos += block)
    {
        Transport tr { true, startPpq + (double) pos / sr * bpm / 60.0, bpm };
        out.clear();
        pl.process (tr, (int) std::min<int64_t> (block, total - pos), in, out);
        for (auto& e : out) all.push_back ({ pos + e.sampleOffset, e });
    }
    return all;
}

int main()
{
    // ---- map ----
    {
        Settings s;
        check (sliceToNote (s, 0) == 36 && sliceToNote (s, 15) == 51, "chromatic map: slice 0 on C1 (36), slice 15 on 51");
        s.layout = Layout::WhiteKeys;
        check (sliceToNote (s, 0) == 36 && sliceToNote (s, 1) == 38 && sliceToNote (s, 2) == 40 && sliceToNote (s, 3) == 41 && sliceToNote (s, 7) == 48,
               "white-key map skips the black keys");
        check (noteToSlice (s, 41, 16) == 3 && noteToSlice (s, 37, 16) == kRest, "note to slice in white-key layout");
        s.baseNote = 120;
        check (sliceToNote (s, 31) == 127, "notes clamp at 127");
    }

    // ---- straight pattern: every slice on its own step, in time ----
    {
        auto p = Pattern::straight (16, 1);
        Settings s;
        auto ev = bar (p, s, 0);
        bool ok = ev.size() == 16;
        for (int i = 0; ok && i < 16; ++i)
            ok = ev[(size_t) i].slice == i && near (ev[(size_t) i].ppq, i * 0.25) && ev[(size_t) i].note == 36 + i && ev[(size_t) i].kind == EventKind::Normal;
        check (ok, "straight 16: slice i on step i at i/16 bar");
        check (near (ev[0].length, 0.25 * 0.9, 1e-6), "gate sets note length");
    }

    // ---- swing ----
    {
        check (near (stepTime (1, 0.5f), 0.25) && near (stepTime (1, 0.75f), 0.375) && near (stepTime (2, 0.75f), 0.5),
               "swing pushes odd 16ths only (75% = a 32nd late)");
        check (near (stepTime (16, 0.6f), 4.0), "step 16 is the next bar");
    }

    // ---- text form ----
    {
        Pattern p;
        check (p.stepsFromString ("0! . 2~ 3@90 4 5 6 7 8 9 10 11 12 13 14 15") && p.bars == 1, "parse steps");
        check (p.steps[1] == kRest && p.velocity[0] == 127 && p.velocity[2] == 60 && p.velocity[3] == 90, "accent, rest, ghost, explicit velocity");
        Pattern q;
        check (q.stepsFromString (p.stepsToString()) && q.steps == p.steps && q.velocity == p.velocity, "steps text round trip");
        check (! q.stepsFromString ("0 1 2"), "rejects a partial bar");
        check (! q.stepsFromString ("0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 x"), "rejects junk");
        q.rolesFromString ("SSSSKKKK");
        check (q.roles[0] == Role::Snare && q.roles[4] == Role::Kick && q.roles[20] == Role::Other, "roles parse");
        check (Pattern::defaultRoles (16).size() == 16 && Pattern::defaultRoles (16)[4] == 'S', "default roles put a snare on beat 2");
    }

    // ---- determinism and seeds ----
    {
        auto p = Pattern::straight (16, 1);
        Settings s; s.reorder = 0.5f; s.drop = 0.1f; s.roll = 0.2f; s.seed = 42;
        auto a = bar (p, s, 3), b = bar (p, s, 3);
        bool same = a.size() == b.size();
        for (size_t i = 0; same && i < a.size(); ++i) same = a[i].slice == b[i].slice && near (a[i].ppq, b[i].ppq) && a[i].velocity == b[i].velocity;
        check (same, "same seed and bar render the same events");

        bool anyDiff = false;
        for (int64_t k = 0; k < 8 && ! anyDiff; ++k)
        {
            auto c = bar (p, s, k), d = bar (p, s, k + 1);
            anyDiff = c.size() != d.size();
            for (size_t i = 0; ! anyDiff && i < c.size(); ++i) anyDiff = c[i].slice != d[i].slice;
        }
        check (anyDiff, "unlocked: bars vary");

        s.lock = true;
        auto l0 = bar (p, s, 0), l5 = bar (p, s, 5);
        bool locked = l0.size() == l5.size();
        for (size_t i = 0; locked && i < l0.size(); ++i) locked = l0[i].slice == l5[i].slice && l0[i].velocity == l5[i].velocity;
        check (locked, "lock repeats one variation every loop");

        Settings s2 = s; s2.seed = 43; s2.lock = false; s.lock = false;
        int diff = 0;
        for (int64_t k = 0; k < 4; ++k)
        {
            auto x = bar (p, s, k), y = bar (p, s2, k);
            diff += x.size() != y.size();
            for (size_t i = 0; i < std::min (x.size(), y.size()); ++i) diff += x[i].slice != y[i].slice;
        }
        check (diff > 0, "another seed gives another variation");
    }

    // ---- reorder modes ----
    {
        auto p = Pattern::straight (16, 1);
        Settings s; s.reorder = 1.0f; s.keepDownbeats = false; s.reorderMode = ReorderMode::SameRole;
        bool rolesKept = true; int moved = 0;
        for (int64_t b = 0; b < 32; ++b)
            for (auto& e : bar (p, s, b))
            {
                const int orig = p.steps[(size_t) e.step];
                rolesKept = rolesKept && p.roles[(size_t) e.slice] == p.roles[(size_t) orig];
                moved += e.slice != orig;
            }
        check (rolesKept && moved > 300, "Same Role: every step moves to a slice of the same role");

        s.reorderMode = ReorderMode::Neighbour;
        bool close = true;
        for (int64_t b = 0; b < 32; ++b)
            for (auto& e : bar (p, s, b))
            {
                int d = std::abs (e.slice - p.steps[(size_t) e.step]);
                d = std::min (d, 16 - d);
                close = close && d >= 1 && d <= 2;
            }
        check (close, "Neighbour: moves at most two slices away");

        s.reorderMode = ReorderMode::Any;
        std::set<int> used;
        for (int64_t b = 0; b < 32; ++b) for (auto& e : bar (p, s, b)) if (e.step == 3) used.insert (e.slice);
        check (used.size() >= 10 && ! used.count (3), "Any: one step reaches many slices, never itself at 100%");

        s.keepDownbeats = true;
        bool kept = true;
        for (int64_t b = 0; b < 32; ++b)
            for (auto& e : bar (p, s, b)) if (e.step % 8 == 0) kept = kept && e.slice == e.step && e.kind == EventKind::Normal;
        check (kept, "keep downbeats: beats 1 and 3 never move");
    }

    // ---- drop and roll ----
    {
        auto p = Pattern::straight (16, 1);
        Settings s; s.drop = 1.0f;
        auto ev = bar (p, s, 0);
        check (ev.size() == 2 && ev[0].step == 0 && ev[1].step == 8, "drop 100% leaves only the protected downbeats");

        s = {}; s.roll = 1.0f; s.rollDiv = 4; s.keepDownbeats = false;
        ev = bar (p, s, 0);
        check (ev.size() == 64, "roll 100% at 1/64: four hits per step");
        check (near (ev[1].ppq - ev[0].ppq, 0.0625) && ev[0].kind == EventKind::Roll && ev[1].velocity < ev[0].velocity,
               "roll hits are evenly spaced and fade");

        s.roll = 0.25f; s.rollDiv = 2;
        int rolled = 0, total = 0;
        for (int64_t b = 0; b < 200; ++b) { for (auto& e : bar (p, s, b)) if (e.kind == EventKind::Roll && e.ppq == stepTime (e.step, s.swing)) ++rolled; total += 16; }
        check (std::abs ((double) rolled / total - 0.25) < 0.04, "roll chance is respected (" + std::to_string (rolled) + "/" + std::to_string (total) + ")");
    }

    // ---- fills ----
    {
        auto p = Pattern::straight (16, 1);
        Settings s; s.fillEvery = 4; s.fillSteps = 4; s.fillType = FillType::SnareRoll; s.fillDiv = 2;
        check (! isFillBar (s, 0) && ! isFillBar (s, 2) && isFillBar (s, 3) && isFillBar (s, 7) && ! isFillBar (s, 8), "fill every 4 bars lands on bars 4, 8 ...");
        auto plain = bar (p, s, 0), fill = bar (p, s, 3);
        check (plain.size() == 16, "non-fill bar is untouched");
        int fillHits = 0; bool allSnare = true, before = true;
        for (auto& e : fill)
        {
            if (e.kind == EventKind::Fill) { ++fillHits; allSnare = allSnare && p.roles[(size_t) e.slice] == Role::Snare; before = before && e.step >= 12; }
        }
        check (fillHits == 8 && allSnare && before, "snare roll: 4 steps x 2 hits, all snares, only in the last beat");
        check (fill.back().velocity > fill[fill.size() - 8].velocity, "fill velocity rises");

        s.fillType = FillType::Reverse; s.fillSteps = 8; s.fillDiv = 1;
        auto rev = bar (p, s, 3);
        bool reversed = true;
        for (auto& e : rev) if (e.kind == EventKind::Fill) reversed = reversed && e.slice == 15 - (e.step - 8);
        check (reversed, "reverse run plays the fill region backwards");

        s.fillType = FillType::Build; s.fillSteps = 16; s.fillDiv = 4;
        auto build = bar (p, s, 3);
        std::map<int, int> perStep;
        for (auto& e : build) perStep[e.step]++;
        check (perStep[0] == 1 && perStep[15] == 4 && perStep[8] >= perStep[4], "build: hits per step rise through the fill");

        s.fillType = FillType::Mixed;
        std::set<int> kinds;
        for (int64_t b = 3; b < 400; b += 4)
        {
            auto ev = bar (p, s, b);
            int fills = 0; for (auto& e : ev) fills += e.kind == EventKind::Fill;
            kinds.insert (fills);
        }
        check (kinds.size() >= 3, "mixed fills vary in shape");

        Perform pf; pf.fill = true;
        s.fillType = FillType::SnareRoll; s.fillDiv = 2;
        auto forced = bar (p, s, 0, pf);
        check (forced.size() == 32, "perform fill: the whole bar becomes fill");
        pf = {}; pf.straight = true; s.reorder = 1.0f; s.roll = 1.0f;
        auto straight = bar (p, s, 3, pf);
        bool clean = straight.size() == 16;
        for (auto& e : straight) clean = clean && e.kind == EventKind::Normal && e.slice == e.step;
        check (clean, "perform straight: no edits, no fill");
        pf = {}; pf.stutterSlice = 5;
        auto stut = bar (p, s, 1, pf);
        bool st5 = stut.size() == 32; for (auto& e : stut) st5 = st5 && e.slice == 5;
        check (st5, "perform stutter repeats one slice");
    }

    // ---- multi-bar patterns ----
    {
        auto p = Pattern::straight (32, 2);
        Settings s;
        auto b0 = bar (p, s, 0), b1 = bar (p, s, 1), b2 = bar (p, s, 2);
        check (b0.front().slice == 0 && b1.front().slice == 16 && b2.front().slice == 0, "2-bar loop: bar 2 plays slices 16-31, then wraps");
        auto neg = bar (p, s, -1);
        check (neg.front().slice == 16, "negative bars (pre-roll) wrap correctly");
    }

    // ---- presets ----
    {
        const auto& fp = factoryPresets();
        check (fp.size() >= 16, "factory presets: " + std::to_string (fp.size()));
        bool valid = true; std::set<std::string> names;
        for (auto& pr : fp)
        {
            names.insert (pr.name);
            valid = valid && pr.pattern.bars >= 1 && pr.pattern.bars <= kMaxBars && pr.pattern.numSlices >= 1;
            for (int i = 0; i < pr.pattern.numSteps(); ++i) valid = valid && pr.pattern.steps[(size_t) i] < pr.pattern.numSlices;
            auto clip = renderClip (pr.pattern, pr.settings, 8);
            valid = valid && ! clip.empty();
            for (auto& e : clip) valid = valid && e.ppq >= 0 && e.ppq < 32.0 && e.velocity >= 1 && e.velocity <= 127;
        }
        check (valid && names.size() == fp.size(), "every preset parses, renders and has a unique name");
        check (fp[15].pattern.bars == 4 && fp[12].pattern.bars == 2, "multi-bar presets keep their length");
        Settings live; live.outChannel = 5; live.runMode = RunMode::Internal; live.baseNote = 48;
        applyPresetSettings (fp[5].settings, live);
        check (live.outChannel == 5 && live.baseNote == 48 && live.runMode == RunMode::Internal && near (live.reorder, fp[5].settings.reorder),
               "applying a preset keeps routing");
    }

    // ---- player: host sync ----
    {
        const double sr = 48000.0, bpm = 120.0;
        Player pl; pl.prepare (sr);
        pl.setPattern (Pattern::straight (16, 1));
        Settings s; s.outChannel = 3;
        pl.setSettings (s);
        auto out = runHost (pl, sr, bpm, 2.0);   // one bar at 120 bpm
        std::vector<Out> ons, offs;
        for (auto& o : out) (o.e.isNoteOn() ? ons : offs).push_back (o);
        check (ons.size() == 16, "one bar at 120 bpm: 16 note-ons (" + std::to_string (ons.size()) + ")");
        bool timed = ons.size() == 16;
        const double samplesPerStep = sr * 60.0 / bpm / 4.0;
        for (size_t i = 0; timed && i < ons.size(); ++i)
            timed = std::abs ((double) ons[i].pos - i * samplesPerStep) <= 1.0 && ons[i].e.data1 == 36 + (int) i && ons[i].e.channel() == 3;
        check (timed, "note-ons land on the 1/16 grid to the sample, on the output channel");
        bool paired = offs.size() >= 15;
        for (size_t i = 0; paired && i < 15; ++i) paired = offs[i].e.data1 == ons[i].e.data1 && offs[i].pos > ons[i].pos && offs[i].pos < ons[i + 1].pos;
        check (paired, "each note-off arrives before the next step");

        // block size does not change timing
        Player p2; p2.prepare (sr); p2.setPattern (Pattern::straight (16, 1)); p2.setSettings (s);
        auto out2 = runHost (p2, sr, bpm, 2.0, 97);
        std::vector<int64_t> a, b;
        for (auto& o : out) if (o.e.isNoteOn()) a.push_back (o.pos);
        for (auto& o : out2) if (o.e.isNoteOn()) b.push_back (o.pos);
        bool sameTimes = a.size() == b.size();
        for (size_t i = 0; sameTimes && i < a.size(); ++i) sameTimes = std::abs (a[i] - b[i]) <= 1;
        check (sameTimes, "timing is the same with 97-sample blocks");

        // stop flushes notes
        Player p3; p3.prepare (sr); p3.setPattern (Pattern::straight (16, 1)); s.gate = 1.0f; p3.setSettings (s);
        std::vector<MidiEvent> in, o3;
        p3.process (Transport { true, 0.0, bpm }, 512, in, o3);
        const int onsBefore = (int) o3.size();
        o3.clear();
        p3.process (Transport { false, 0.02, bpm }, 512, in, o3);
        check (onsBefore == 1 && o3.size() == 1 && o3[0].isNoteOff() && o3[0].sampleOffset == 0, "transport stop sends the pending note-off at once");

        // a loop jump closes notes and restarts the bar
        Player p4; p4.prepare (sr); p4.setPattern (Pattern::straight (16, 1)); p4.setSettings (s);
        std::vector<MidiEvent> o4;
        p4.process (Transport { true, 3.9, bpm }, 4800, in, o4);   // 3.9 .. 4.1 ppq: crosses into bar 2
        o4.clear();
        p4.process (Transport { true, 0.0, bpm }, 512, in, o4);   // host looped back to 0
        check (o4.size() == 2 && o4[0].isNoteOff() && o4[1].isNoteOn() && o4[1].data1 == 36, "loop jump: note-off, then slice 0 again");

        // host pre-roll from a negative position
        Player p5; p5.prepare (sr); p5.setPattern (Pattern::straight (16, 1)); s.gate = 0.9f; p5.setSettings (s);
        auto pre = runHost (p5, sr, bpm, 1.0, 512, -1.0);
        int preOns = 0; for (auto& o : pre) preOns += o.e.isNoteOn();
        check (preOns == 8, "pre-roll from -1 beat plays the end of the loop then the start");
    }

    // ---- player: live keys ----
    {
        const double sr = 48000.0;
        Settings s; s.layout = Layout::WhiteKeys; s.outChannel = 2;
        Player pl; pl.prepare (sr); pl.setPattern (Pattern::straight (16, 1)); pl.setSettings (s);
        std::vector<MidiEvent> in { MidiEvent::noteOn (10, 1, 38, 90), MidiEvent::noteOff (200, 1, 38), MidiEvent::noteOn (300, 1, 70, 80) }, out;
        pl.process (Transport { false, 0.0, 120.0 }, 512, in, out);
        check (out.size() == 3 && out[0].isNoteOn() && out[0].data1 == 40 && out[0].channel() == 2 && out[0].sampleOffset == 10,
               "thru: live slice key 2 is remapped to its white key, on the output channel");
        check (out[1].isNoteOff() && out[1].data1 == 40 && out[1].sampleOffset == 200, "thru note-off follows the remap");
        check (out[2].data1 == 70 && out[2].channel() == 1, "keys above the slice zone pass unchanged");

        s.thru = false; pl.setSettings (s); out.clear();
        pl.process (Transport { false, 0.0, 120.0 }, 512, std::vector<MidiEvent> { MidiEvent::noteOn (0, 1, 38, 90) }, out);
        check (out.empty(), "thru off swallows slice keys");

        // perform keys: base-12 = fill, base-10 = reshuffle
        s.layout = Layout::Chromatic; pl.setSettings (s); out.clear();
        const int before = pl.reshuffles.load();
        pl.process (Transport { false, 0.0, 120.0 }, 512, std::vector<MidiEvent> { MidiEvent::noteOn (0, 1, 24, 100), MidiEvent::noteOn (5, 1, 26, 100) }, out);
        check (out.empty() && pl.performState().fill && pl.reshuffles.load() == before + 1, "perform keys: fill held, reshuffle counted, nothing passed");
        pl.process (Transport { false, 0.0, 120.0 }, 512, std::vector<MidiEvent> { MidiEvent::noteOff (0, 1, 24) }, out);
        check (! pl.performState().fill, "releasing the fill key ends the fill");
    }

    // ---- player: key hold and internal clock ----
    {
        const double sr = 48000.0;
        Settings s; s.runMode = RunMode::KeyHold; s.internalBpm = 120.0;
        Player pl; pl.prepare (sr); pl.setPattern (Pattern::straight (16, 1)); pl.setSettings (s);
        std::vector<MidiEvent> out;
        pl.process (Transport { false, 0.0, 0.0 }, 512, std::vector<MidiEvent> { MidiEvent::noteOn (100, 1, 60, 100) }, out);
        check (out.size() == 1 && out[0].isNoteOn() && out[0].data1 == 36 && out[0].sampleOffset == 100, "key hold: pattern starts at the key, from slice 0");
        int ons = 0;
        for (int k = 0; k < 100; ++k) { out.clear(); pl.process (Transport { false, 0.0, 0.0 }, 512, std::vector<MidiEvent> {}, out); for (auto& e : out) ons += e.isNoteOn(); }
        check (ons >= 6, "key hold keeps playing at the internal tempo");
        out.clear();
        pl.process (Transport { false, 0.0, 0.0 }, 512, std::vector<MidiEvent> { MidiEvent::noteOff (0, 1, 60) }, out);
        out.clear();
        pl.process (Transport { false, 0.0, 0.0 }, 48000, std::vector<MidiEvent> {}, out);
        bool silent = true; for (auto& e : out) silent = silent && ! e.isNoteOn();
        check (silent, "key hold stops when the key is released");

        s.runMode = RunMode::Internal; s.internalPlay = true; pl.setSettings (s);
        out.clear();
        pl.process (Transport { false, 0.0, 0.0 }, 48000, std::vector<MidiEvent> {}, out);   // 1 s = 2 beats at 120
        int inOns = 0; for (auto& e : out) inOns += e.isNoteOn();
        check (inOns == 8, "internal clock: 8 steps per second at 120 bpm");
    }

    // ---- preview kit ----
    {
        PreviewDrums d; d.prepare (48000.0);
        std::vector<float> l (4800, 0.0f), r (4800, 0.0f);
        for (int role = 0; role < (int) Role::Count; ++role) d.trigger ((Role) role, 110, role);
        d.render (l.data(), r.data(), 4800, 1.0f);
        float peak = 0; bool finite = true;
        for (float v : l) { peak = std::max (peak, std::abs (v)); finite = finite && std::isfinite (v); }
        check (finite && peak > 0.05f && peak < 2.0f, "preview kit makes a sane sound");
    }

    std::printf ("\n%d failure(s)\n", failures);
    return failures;
}
