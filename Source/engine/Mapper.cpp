#include "Mapper.h"

#include <algorithm>
#include <cmath>
#include <sstream>

namespace amen
{

const char* roleName (Role r)
{
    switch (r)
    {
        case Role::Kick:   return "Kick";
        case Role::Snare:  return "Snare";
        case Role::Hat:    return "Hat";
        case Role::Ghost:  return "Ghost";
        case Role::Cymbal: return "Cymbal";
        case Role::Other:  return "Other";
        default:           return "?";
    }
}

char roleLetter (Role r)
{
    static const char letters[] = "KSHGCO";
    const auto i = (int) r;
    return i >= 0 && i < (int) Role::Count ? letters[i] : 'O';
}

Role roleFromLetter (char c)
{
    switch (c)
    {
        case 'K': case 'k': return Role::Kick;
        case 'S': case 's': return Role::Snare;
        case 'H': case 'h': return Role::Hat;
        case 'G': case 'g': return Role::Ghost;
        case 'C': case 'c': return Role::Cymbal;
        default:            return Role::Other;
    }
}

const char* reorderModeName (ReorderMode m)
{
    switch (m)
    {
        case ReorderMode::SameRole:  return "Same Role";
        case ReorderMode::Neighbour: return "Neighbour";
        case ReorderMode::Any:       return "Any Slice";
        default:                     return "?";
    }
}

const char* fillTypeName (FillType f)
{
    switch (f)
    {
        case FillType::SnareRoll: return "Snare Roll";
        case FillType::Stutter:   return "Stutter";
        case FillType::Scatter:   return "Scatter";
        case FillType::Reverse:   return "Reverse Run";
        case FillType::Build:     return "Build";
        case FillType::Mixed:     return "Mixed";
        default:                  return "?";
    }
}

const char* layoutName (Layout l)
{
    return l == Layout::WhiteKeys ? "White Keys" : "Chromatic";
}

const char* runModeName (RunMode m)
{
    switch (m)
    {
        case RunMode::Host:     return "Host Transport";
        case RunMode::KeyHold:  return "Key Hold";
        case RunMode::Internal: return "Internal";
        default:                return "?";
    }
}

// ---------------------------------------------------------------------------------------------
Pattern::Pattern()
{
    steps.fill ((int8_t) kRest);
    velocity.fill (100);
    rolesFromString (defaultRoles (kMaxSlices));
}

std::string Pattern::defaultRoles (int slices)
{
    // One bar of a typical funk break cut in 16ths; 8 slices take every other one.
    static const std::string bar16 = "KHKGSHGSHGKKSHGS";
    std::string out;
    for (int i = 0; i < slices; ++i)
        out += slices <= 8 ? bar16[(size_t) ((i * 2) % 16)] : bar16[(size_t) (i % 16)];
    return out;
}

Pattern Pattern::straight (int slices, int numBars)
{
    Pattern p;
    p.numSlices = std::clamp (slices, 1, kMaxSlices);
    p.bars = std::clamp (numBars, 1, kMaxBars);
    for (int i = 0; i < kMaxSteps; ++i)
        p.steps[(size_t) i] = (int8_t) (i % p.numSlices);
    p.rolesFromString (defaultRoles (p.numSlices));
    return p;
}

std::string Pattern::stepsToString() const
{
    std::string s;
    for (int i = 0; i < numSteps(); ++i)
    {
        if (i > 0) s += ' ';
        const int sl = steps[(size_t) i];
        if (sl < 0) { s += '.'; continue; }
        s += std::to_string (sl);
        const int v = velocity[(size_t) i];
        if (v >= 120) s += '!';
        else if (v <= 70) s += '~';
        else if (v != 100) s += '@' + std::to_string (v);
    }
    return s;
}

std::string Pattern::rolesToString() const
{
    std::string s;
    for (int i = 0; i < kMaxSlices; ++i) s += roleLetter (roles[(size_t) i]);
    return s;
}

bool Pattern::stepsFromString (const std::string& text)
{
    std::istringstream in (text);
    std::string tok;
    int n = 0;
    std::array<int8_t, kMaxSteps> st {};
    std::array<uint8_t, kMaxSteps> ve {};
    st.fill ((int8_t) kRest);
    ve.fill (100);
    while (in >> tok && n < kMaxSteps)
    {
        if (tok == ".") { ++n; continue; }
        size_t used = 0;
        int sl = 0;
        try { sl = std::stoi (tok, &used); } catch (...) { return false; }
        if (sl < 0 || sl >= kMaxSlices) return false;
        st[(size_t) n] = (int8_t) sl;
        const std::string rest = tok.substr (used);
        if (rest == "!") ve[(size_t) n] = 127;
        else if (rest == "~") ve[(size_t) n] = 60;
        else if (rest.size() > 1 && rest[0] == '@')
        {
            try { ve[(size_t) n] = (uint8_t) std::clamp (std::stoi (rest.substr (1)), 1, 127); } catch (...) { return false; }
        }
        else if (! rest.empty()) return false;
        ++n;
    }
    if (n == 0 || n % kStepsPerBar != 0) return false;
    steps = st;
    velocity = ve;
    bars = n / kStepsPerBar;
    return true;
}

void Pattern::rolesFromString (const std::string& s)
{
    for (int i = 0; i < kMaxSlices; ++i)
        roles[(size_t) i] = i < (int) s.size() ? roleFromLetter (s[(size_t) i]) : Role::Other;
}

// ---------------------------------------------------------------------------------------------
uint32_t hash32 (uint32_t seed, int64_t bar, int step, uint32_t salt)
{
    uint64_t x = (uint64_t) seed * 0x9E3779B97F4A7C15ull;
    x ^= (uint64_t) bar * 0xBF58476D1CE4E5B9ull + 0x632BE59BD9B4E019ull;
    x ^= (uint64_t) (step + 1) * 0x94D049BB133111EBull;
    x ^= (uint64_t) (salt + 7) * 0xD6E8FEB86659FD93ull;
    x ^= x >> 30; x *= 0xBF58476D1CE4E5B9ull;
    x ^= x >> 27; x *= 0x94D049BB133111EBull;
    x ^= x >> 31;
    return (uint32_t) (x >> 32);
}

float unit (uint32_t seed, int64_t bar, int step, uint32_t salt)
{
    return (float) ((double) hash32 (seed, bar, step, salt) / 4294967296.0);
}

namespace
{
    enum Salt : uint32_t { kDrop = 1, kReorder, kPick, kRoll, kVel, kFillType, kFillPick, kFillRest, kFillVel };

    int whiteKeyOffset (int index)
    {
        static const int white[7] = { 0, 2, 4, 5, 7, 9, 11 };
        return (index / 7) * 12 + white[index % 7];
    }

    int posMod (int64_t a, int64_t m) { auto r = a % m; return (int) (r < 0 ? r + m : r); }

    int clampVel (int v) { return std::clamp (v, 1, 127); }

    int pickReplacement (const Pattern& p, const Settings& s, int slice, int64_t vb, int step)
    {
        const int n = p.numSlices;
        if (n <= 1) return slice;
        const uint32_t h = hash32 (s.seed, vb, step, kPick);
        auto neighbour = [&]
        {
            static const int offs[4] = { -2, -1, 1, 2 };
            return posMod (slice + offs[h % 4], n);
        };
        switch (s.reorderMode)
        {
            case ReorderMode::SameRole:
            {
                std::array<int, kMaxSlices> cands {};
                int count = 0;
                for (int c = 0; c < n; ++c)
                    if (c != slice && p.roles[(size_t) c] == p.roles[(size_t) slice]) cands[(size_t) count++] = c;
                return count > 0 ? cands[h % (uint32_t) count] : neighbour();
            }
            case ReorderMode::Neighbour: return neighbour();
            case ReorderMode::Any:
            default:                     return posMod (slice + 1 + (int) (h % (uint32_t) (n - 1)), n);
        }
    }

    // The slice a fill should lean on for snare rolls: a random snare, else the slice on beat 2.
    int snareSlice (const Pattern& p, const Settings& s, int64_t vb)
    {
        std::array<int, kMaxSlices> cands {};
        int count = 0;
        for (int c = 0; c < p.numSlices; ++c)
            if (p.roles[(size_t) c] == Role::Snare) cands[(size_t) count++] = c;
        if (count > 0) return cands[hash32 (s.seed, vb, 0, kFillPick) % (uint32_t) count];
        const int fallback = p.steps[4];
        return fallback >= 0 ? fallback % p.numSlices : 0;
    }

    struct Emitter
    {
        const Pattern& p;
        const Settings& s;
        BarEvents& out;

        void hits (int step, int slice, int vel, int divs, EventKind kind, float velStep = 0.0f)
        {
            const double t0 = stepTime (step, s.swing);
            const double len = stepTime (step + 1, s.swing) - t0;
            const double sub = len / (double) std::max (1, divs);
            for (int k = 0; k < divs; ++k)
            {
                NoteEvent e;
                e.ppq = t0 + sub * k;
                e.length = std::max (sub * (double) s.gate, 0.005);
                e.slice = (int8_t) slice;
                e.velocity = (uint8_t) clampVel ((int) std::lround (vel * (1.0f + velStep * (float) k)));
                e.note = (uint8_t) sliceToNote (s, slice);
                e.kind = kind;
                e.step = (int8_t) step;
                out.add (e);
            }
        }
    };
}

int sliceToNote (const Settings& s, int slice)
{
    const int off = s.layout == Layout::WhiteKeys ? whiteKeyOffset (slice) : slice;
    return std::clamp (s.baseNote + off, 0, 127);
}

int noteToSlice (const Settings& s, int note, int numSlices)
{
    for (int i = 0; i < numSlices; ++i)
        if (sliceToNote (s, i) == note) return i;
    return kRest;
}

double stepTime (int step, float swing)
{
    const double sw = std::clamp ((double) swing, 0.5, 0.75);
    const int bar = step / kStepsPerBar;
    const int s = step % kStepsPerBar;
    double t = s * kStepPpq;
    if (s % 2 == 1) t += (sw - 0.5) * 2.0 * kStepPpq;
    return bar * kBarPpq + t;
}

bool isFillBar (const Settings& s, int64_t bar)
{
    return s.fillEvery > 0 && posMod (bar + 1, s.fillEvery) == 0;
}

void renderBar (const Pattern& p, const Settings& s, int64_t bar, BarEvents& out, const Perform& perform)
{
    out.clear();
    if (p.numSlices <= 0) return;
    const int loopBar = posMod (bar, p.bars);
    const int64_t vb = s.lock ? (int64_t) loopBar : bar;   // the bar the randomness is keyed on
    const int base = loopBar * kStepsPerBar;
    const bool varied = ! perform.straight;
    Emitter em { p, s, out };

    if (perform.stutterSlice >= 0)
    {
        for (int st = 0; st < kStepsPerBar; ++st)
            em.hits (st, perform.stutterSlice % p.numSlices, 110, std::max (1, s.fillDiv), EventKind::Fill);
        return;
    }

    int fillStart = kStepsPerBar;
    if (varied && perform.fill) fillStart = 0;
    else if (varied && isFillBar (s, bar)) fillStart = kStepsPerBar - std::clamp (s.fillSteps, 1, kStepsPerBar);

    auto patternSlice = [&] (int st) { const int v = p.steps[(size_t) (base + st)]; return v < 0 ? kRest : v % p.numSlices; };

    for (int st = 0; st < fillStart; ++st)
    {
        int slice = patternSlice (st);
        if (slice == kRest) continue;
        int vel = p.velocity[(size_t) (base + st)];
        EventKind kind = EventKind::Normal;
        const bool locked = s.keepDownbeats && st % 8 == 0;
        if (varied && ! locked)
        {
            if (unit (s.seed, vb, st, kDrop) < s.drop) continue;
            if (unit (s.seed, vb, st, kReorder) < s.reorder)
            {
                const int r = pickReplacement (p, s, slice, vb, st);
                if (r != slice) { slice = r; kind = EventKind::Reordered; }
            }
        }
        if (s.velHumanize > 0)
            vel += (int) (hash32 (s.seed, vb, st, kVel) % (uint32_t) (2 * s.velHumanize + 1)) - s.velHumanize;
        if (varied && ! locked && unit (s.seed, vb, st, kRoll) < s.roll)
            em.hits (st, slice, vel, std::max (2, s.rollDiv), EventKind::Roll, -0.12f);
        else
            em.hits (st, slice, vel, 1, kind);
    }

    if (fillStart >= kStepsPerBar) return;

    const int fillLen = kStepsPerBar - fillStart;
    FillType type = s.fillType;
    if (type == FillType::Mixed || type == FillType::Count)
        type = (FillType) (hash32 (s.seed, vb, 0, kFillType) % (uint32_t) FillType::Mixed);
    const int divs = std::max (1, s.fillDiv);

    // velocity ramps from soft to loud across the fill
    auto ramp = [&] (int st, int lo, int hi) { return lo + (hi - lo) * (st - fillStart + 1) / fillLen; };

    switch (type)
    {
        case FillType::SnareRoll:
        {
            const int sn = snareSlice (p, s, vb);
            for (int st = fillStart; st < kStepsPerBar; ++st)
                em.hits (st, sn, ramp (st, 64, 127), divs, EventKind::Fill);
            break;
        }
        case FillType::Stutter:
        {
            int sl = kRest;
            for (int st = fillStart; st >= 0 && sl == kRest; --st) sl = patternSlice (st);
            if (sl == kRest) sl = 0;
            for (int st = fillStart; st < kStepsPerBar; ++st)
                em.hits (st, sl, ramp (st, 90, 122), divs, EventKind::Fill);
            break;
        }
        case FillType::Scatter:
        {
            for (int st = fillStart; st < kStepsPerBar; ++st)
            {
                const double t0 = stepTime (st, s.swing);
                const double sub = (stepTime (st + 1, s.swing) - t0) / divs;
                for (int k = 0; k < divs; ++k)
                {
                    const int key = st * 8 + k;
                    if (unit (s.seed, vb, key, kFillRest) < 0.15f) continue;
                    const int sl = (int) (hash32 (s.seed, vb, key, kFillPick) % (uint32_t) p.numSlices);
                    NoteEvent e;
                    e.ppq = t0 + sub * k;
                    e.length = std::max (sub * (double) s.gate, 0.005);
                    e.slice = (int8_t) sl;
                    e.velocity = (uint8_t) (70 + hash32 (s.seed, vb, key, kFillVel) % 51u);
                    e.note = (uint8_t) sliceToNote (s, sl);
                    e.kind = EventKind::Fill;
                    e.step = (int8_t) st;
                    out.add (e);
                }
            }
            break;
        }
        case FillType::Reverse:
        {
            for (int st = fillStart; st < kStepsPerBar; ++st)
            {
                const int sl = patternSlice (kStepsPerBar - 1 - (st - fillStart));
                if (sl == kRest) continue;
                em.hits (st, sl, ramp (st, 80, 120), st == kStepsPerBar - 1 ? divs : 1, EventKind::Fill);
            }
            break;
        }
        case FillType::Build:
        default:
        {
            const int sn = snareSlice (p, s, vb);
            const int top = std::max (2, divs);
            for (int st = fillStart; st < kStepsPerBar; ++st)
            {
                const int d = 1 + (st - fillStart) * top / fillLen;   // 1 .. top, rising
                em.hits (st, sn, ramp (st, 60, 127), d, EventKind::Fill);
            }
            break;
        }
    }
}

std::vector<NoteEvent> renderClip (const Pattern& p, const Settings& s, int bars)
{
    std::vector<NoteEvent> all;
    BarEvents be;
    for (int b = 0; b < bars; ++b)
    {
        renderBar (p, s, b, be);
        for (int i = 0; i < be.count; ++i)
        {
            auto e = be.ev[(size_t) i];
            e.ppq += b * kBarPpq;
            all.push_back (e);
        }
    }
    return all;
}

} // namespace amen
