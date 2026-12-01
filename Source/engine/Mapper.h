// Amen Mapper engine: plain C++ (no JUCE), so it can be unit tested.
//
// A break is cut into N slices (by a sampler such as Chop Shop) that sit on N MIDI notes from a
// base note. Amen Mapper plays those notes as a step pattern, locked to the host's tempo, and
// varies it as it goes: reorders steps by chance, drops some, rolls some, and writes a fill
// every few bars. Every bar is a pure function of (pattern, settings, seed, bar number), so a
// seed recalls a performance exactly and the same render drives the MIDI clip export.
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace amen
{

constexpr int kStepsPerBar = 16;            // 1/16 steps, 4/4
constexpr int kMaxBars = 4;
constexpr int kMaxSteps = kStepsPerBar * kMaxBars;
constexpr int kMaxSlices = 32;
constexpr int kRest = -1;
constexpr double kStepPpq = 0.25;
constexpr double kBarPpq = 4.0;

enum class Role : uint8_t { Kick, Snare, Hat, Ghost, Cymbal, Other, Count };
const char* roleName (Role);
char roleLetter (Role);
Role roleFromLetter (char);

enum class ReorderMode : uint8_t { SameRole, Neighbour, Any, Count };
const char* reorderModeName (ReorderMode);

enum class FillType : uint8_t { SnareRoll, Stutter, Scatter, Reverse, Build, Mixed, Count };
const char* fillTypeName (FillType);

enum class Layout : uint8_t { Chromatic, WhiteKeys, Count };
const char* layoutName (Layout);

enum class RunMode : uint8_t { Host, KeyHold, Internal, Count };
const char* runModeName (RunMode);

// Choice tables shared by the plugin's parameters and the engine.
constexpr std::array<int, 6> kFillEveryBars { 0, 1, 2, 4, 8, 16 };       // 0 = off
constexpr std::array<int, 4> kFillLengthSteps { 2, 4, 8, 16 };           // 1/8, 1 beat, 2 beats, 1 bar
constexpr std::array<int, 4> kFillRateDivs { 1, 2, 3, 4 };               // hits per 1/16 step
constexpr std::array<int, 3> kRollDivs { 2, 3, 4 };                      // 1/32, 1/48, 1/64

struct Pattern
{
    int numSlices = 16;
    int bars = 1;
    std::array<int8_t, kMaxSteps> steps {};        // slice index, or kRest
    std::array<uint8_t, kMaxSteps> velocity {};    // 1..127
    std::array<Role, kMaxSlices> roles {};

    Pattern();
    int numSteps() const { return bars * kStepsPerBar; }
    static Pattern straight (int slices, int bars);   // step i plays slice i % slices
    static std::string defaultRoles (int slices);     // a typical funk-break layout

    // Text form: steps "0 1 . 3! 4~ ..." (number = slice, '.' = rest, '!' accent, '~' ghost),
    // roles "KHKGSHGS...". Used by the factory presets and the plugin's saved state.
    std::string stepsToString() const;
    std::string rolesToString() const;
    bool stepsFromString (const std::string&);
    void rolesFromString (const std::string&);
};

struct Settings
{
    // map
    int baseNote = 36;
    Layout layout = Layout::Chromatic;
    int outChannel = 1;                // 1..16
    // variation
    float reorder = 0.0f;              // chance per step to play another slice
    ReorderMode reorderMode = ReorderMode::SameRole;
    bool keepDownbeats = true;         // beats 1 and 3 never move or drop
    float drop = 0.0f;                 // chance per step to be skipped
    float roll = 0.0f;                 // chance per step to ratchet
    int rollDiv = 2;                   // hits per step when it rolls
    // fills
    int fillEvery = 0;                 // bars, 0 = off
    int fillSteps = 4;                 // fill covers the last N steps of the bar
    FillType fillType = FillType::SnareRoll;
    int fillDiv = 2;                   // hits per step inside the fill
    // groove
    float swing = 0.5f;                // 0.5 straight .. 0.75 hard swing (odd 1/16s)
    float gate = 0.9f;                 // note length as a fraction of the step
    int velHumanize = 0;               // +- velocity
    // variation seed
    uint32_t seed = 1;
    bool lock = false;                 // repeat the same variation every loop
    // running
    RunMode runMode = RunMode::Host;
    bool internalPlay = false;
    double internalBpm = 165.0;
    bool thru = true;                  // pass live slice keys through (remapped)
    bool performKeys = true;           // the octave below the base note is the perform zone
};

enum class EventKind : uint8_t { Normal, Reordered, Roll, Fill };

struct NoteEvent
{
    double ppq = 0.0;                  // within the bar (renderBar) or absolute (renderClip)
    double length = 0.0;
    int8_t slice = 0;
    uint8_t velocity = 100;
    uint8_t note = 36;
    EventKind kind = EventKind::Normal;
    int8_t step = 0;                   // the 1/16 step it belongs to (0..15)
};

struct BarEvents
{
    static constexpr int kCapacity = 256;
    std::array<NoteEvent, kCapacity> ev {};
    int count = 0;
    void clear() { count = 0; }
    void add (const NoteEvent& e) { if (count < kCapacity) ev[(size_t) count++] = e; }
};

// Live performance state (set from the perform keys).
struct Perform
{
    bool fill = false;                 // the whole bar becomes fill while held
    bool straight = false;             // no reorder, drop, roll or fill while held
    int stutterSlice = kRest;          // repeat this slice while held
};

int sliceToNote (const Settings&, int slice);
int noteToSlice (const Settings&, int note, int numSlices);   // kRest when not a slice key
double stepTime (int step, float swing);                      // start of a 1/16 step within the bar, ppq
bool isFillBar (const Settings&, int64_t bar);

void renderBar (const Pattern&, const Settings&, int64_t bar, BarEvents& out, const Perform& perform = {});
std::vector<NoteEvent> renderClip (const Pattern&, const Settings&, int bars);   // absolute ppq from 0

// Deterministic hash randomness, so a seed recalls every bar exactly.
uint32_t hash32 (uint32_t seed, int64_t bar, int step, uint32_t salt);
float unit (uint32_t seed, int64_t bar, int step, uint32_t salt);   // [0, 1)

} // namespace amen
