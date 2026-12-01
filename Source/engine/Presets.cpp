#include "Presets.h"

namespace amen
{

namespace
{
    struct Def
    {
        const char* name;
        const char* category;
        int slices;
        const char* steps;     // empty = straight
        const char* roles;     // empty = default for the slice count
        float reorder, drop, roll;
        ReorderMode mode;
        int rollDiv, fillEvery, fillSteps;
        FillType fill;
        int fillDiv;
        float swing, gate;
        int humanize;
        bool keepDownbeats;
    };

    Preset make (const Def& d)
    {
        Preset p;
        p.name = d.name;
        p.category = d.category;
        p.pattern = Pattern::straight (d.slices, 1);
        if (d.steps[0] != 0) p.pattern.stepsFromString (d.steps);
        if (d.roles[0] != 0) p.pattern.rolesFromString (d.roles);
        auto& s = p.settings;
        s.reorder = d.reorder; s.drop = d.drop; s.roll = d.roll; s.reorderMode = d.mode;
        s.rollDiv = d.rollDiv; s.fillEvery = d.fillEvery; s.fillSteps = d.fillSteps; s.fillType = d.fill;
        s.fillDiv = d.fillDiv; s.swing = d.swing; s.gate = d.gate; s.velHumanize = d.humanize;
        s.keepDownbeats = d.keepDownbeats;
        return p;
    }

    using RM = ReorderMode;
    using FT = FillType;

    const Def defs[] = {
        // name                  category      sl  steps / roles                                                                       reo   drop  roll  mode          rd  every len fill           fd  swing  gate  hum  keepDB
        { "Straight 16",         "Basics",     16, "", "",                                                                            0.0f, 0.0f, 0.0f, RM::SameRole,  2, 0,  4,  FT::SnareRoll, 2, 0.50f, 0.90f, 0,  true },
        { "Straight 8",          "Basics",      8, "", "",                                                                            0.0f, 0.0f, 0.0f, RM::SameRole,  2, 0,  4,  FT::SnareRoll, 2, 0.50f, 0.90f, 0,  true },
        { "Light Edits",         "Basics",     16, "", "",                                                                            0.2f, 0.0f, 0.05f, RM::SameRole, 2, 4,  4,  FT::SnareRoll, 2, 0.50f, 0.90f, 6,  true },
        { "Rolling Roller",      "Jungle",     16, "0 1 2 3 4 5 6 7 8 9 2 3 12 13 14 15", "",                                         0.3f, 0.0f, 0.12f, RM::SameRole, 2, 4,  4,  FT::Stutter,   2, 0.52f, 0.90f, 8,  true },
        { "Half-Time Drag",      "Jungle",     16, "0! 1 2 3 . 5~ 6 7 8 9 10 11 4! 13 14 15~", "",                                    0.25f, 0.1f, 0.08f, RM::SameRole, 3, 4, 8,  FT::Reverse,   2, 0.54f, 0.85f, 10, true },
        { "Choppage",            "Jungle",     16, "", "",                                                                            0.6f, 0.1f, 0.2f, RM::Any,       2, 2,  4,  FT::Scatter,   2, 0.50f, 0.80f, 12, true },
        { "Snare Rush",          "Jungle",     16, "", "",                                                                            0.2f, 0.0f, 0.1f, RM::SameRole,  2, 2,  8,  FT::Build,     4, 0.50f, 0.90f, 6,  true },
        { "Reverse Ends",        "Jungle",     16, "", "",                                                                            0.15f, 0.0f, 0.0f, RM::SameRole, 2, 4,  8,  FT::Reverse,   1, 0.50f, 0.90f, 0,  true },
        { "Ghost Notes",         "Jungle",     16, "0 1 2 3~ 4 5 6~ 7 8 9~ 10 11 12 13~ 14~ 15", "",                                  0.3f, 0.25f, 0.06f, RM::SameRole, 3, 8, 4,  FT::SnareRoll, 3, 0.53f, 0.85f, 18, true },
        { "Ragga Skip",          "Jungle",     16, "0! . 2 3 4! 5 . 7 8 9 10 . 12! 13 14 .", "",                                      0.2f, 0.0f, 0.1f, RM::Neighbour, 3, 4,  4,  FT::Mixed,     3, 0.58f, 0.80f, 10, true },
        { "Two-Step Jungle",     "Jungle",     16, "0! . . 0 4! . . 2 . 2 0 . 4! . . 7", "",                                          0.25f, 0.05f, 0.1f, RM::SameRole, 2, 4, 4,  FT::SnareRoll, 2, 0.55f, 0.85f, 8,  true },
        { "Tear Out",            "Jungle",     16, "", "",                                                                            0.5f, 0.05f, 0.3f, RM::Neighbour, 4, 2, 4,  FT::Mixed,     4, 0.50f, 0.75f, 14, true },
        { "Steppers 2-Bar",      "Jungle",     16, "0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 0 1 2 3 4 5 6 7 8 9 2 3 12 13 4 15", "",    0.2f, 0.0f, 0.08f, RM::SameRole, 2, 4,  4,  FT::SnareRoll, 3, 0.52f, 0.90f, 6,  true },
        { "Swung Garage",        "Garage",     16, "0! . 2 3 4! 5 6 . 8 9 10 11 12! . 14 15", "",                                     0.15f, 0.1f, 0.05f, RM::SameRole, 2, 8, 2,  FT::Stutter,   2, 0.66f, 0.70f, 10, true },
        { "Edit Madness",        "Chaos",      16, "", "",                                                                            0.8f, 0.15f, 0.4f, RM::Any,      4, 1,  4,  FT::Mixed,     4, 0.50f, 0.70f, 20, false },
        { "Long Form 4-Bar",     "Jungle",     16, "0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 "
                                                   "0 1 2 3 4 5 6 7 8 9 10 11 4 5 6 7 0 1 2 3 4 5 6 7 8 9 2 3 12 13 14 15", "",       0.2f, 0.05f, 0.08f, RM::SameRole, 3, 4, 8,  FT::Mixed,     3, 0.52f, 0.90f, 8,  true },
        { "32-Slice Break",      "Basics",     32, "", "",                                                                            0.2f, 0.0f, 0.05f, RM::SameRole, 2, 4,  4,  FT::SnareRoll, 2, 0.50f, 0.90f, 4,  true },
        { "Funk Pocket",         "Electrofunk",16, "0! 1 2 3 4! 5~ 6 7 8 9~ 10 11 12! 13 14~ 15", "",                                0.1f, 0.05f, 0.04f, RM::SameRole, 2, 8, 2,  FT::Stutter,   2, 0.57f, 0.80f, 12, true },
    };
}

const std::vector<Preset>& factoryPresets()
{
    static const std::vector<Preset> list = []
    {
        std::vector<Preset> v;
        for (const auto& d : defs)
        {
            auto p = make (d);
            if (p.pattern.numSlices == 32 && d.steps[0] == 0)
                p.pattern = Pattern::straight (32, 2);   // one slice per step over two bars
            v.push_back (p);
        }
        return v;
    }();
    return list;
}

void applyPresetSettings (const Settings& f, Settings& t)
{
    t.reorder = f.reorder; t.reorderMode = f.reorderMode; t.keepDownbeats = f.keepDownbeats;
    t.drop = f.drop; t.roll = f.roll; t.rollDiv = f.rollDiv;
    t.fillEvery = f.fillEvery; t.fillSteps = f.fillSteps; t.fillType = f.fillType; t.fillDiv = f.fillDiv;
    t.swing = f.swing; t.gate = f.gate; t.velHumanize = f.velHumanize;
}

} // namespace amen
