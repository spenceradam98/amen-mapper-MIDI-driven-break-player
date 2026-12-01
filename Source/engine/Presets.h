#pragma once

#include "Mapper.h"

#include <string>
#include <vector>

namespace amen
{

struct Preset
{
    std::string name;
    std::string category;
    Pattern pattern;
    Settings settings;   // only the musical fields are used (not channel, run mode or seed)
};

const std::vector<Preset>& factoryPresets();

// Copies the musical fields of a preset into live settings, keeping routing and run mode.
void applyPresetSettings (const Settings& from, Settings& to);

} // namespace amen
