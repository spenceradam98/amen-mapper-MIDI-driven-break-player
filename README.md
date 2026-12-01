# Amen Mapper (working name)

A MIDI utility for jungle and breakbeat edits (VST3, AU, AU MIDI FX and standalone). Cut a break into slices in any slicer (Chop Shop, Simpler, a REX player) and Amen Mapper plays those slices as a step pattern, locked to the host's tempo and swing. As it plays it reorders steps by chance, drops and rolls some, and writes a fill every few bars, so the break keeps changing without you editing it by hand.

- **Slice map across the keyboard:** 4 to 32 slices from a base note (C1 = 36 by default, which matches Chop Shop), chromatic or white keys only. Each slice has a role (kick, snare, hat, ghost, cymbal, other).
- **Probability-based reordering:** Reorder, Drop and Roll chances per step, with three modes (Same Role, Neighbour, Any Slice). Beats 1 and 3 can be locked.
- **Fill and roll generator:** fills every 1 to 16 bars, from an 1/8 to a whole bar, as Snare Roll, Stutter, Scatter, Reverse Run, Build or Mixed, at 1/16 to 1/64.
- **Tempo and swing locked to the host:** sample-accurate MIDI against the host transport, 50% to 75% swing on the off-beat 16ths. Key Hold and Internal clocks for live use and the standalone app.
- **Seeds:** every bar is a pure function of the pattern, the settings and a seed, so a seed recalls the same edits. Lock repeats one variation every loop.
- **Perform keys** (the octave below the base note): C fill now, D new seed, E straight (no edits), F stutter the last slice. All hold-to-use except D.
- **Drag MIDI:** drag the pattern, with its variations and fills, into the DAW as a `.mid` clip.
- A small **preview kit** (one synthesised drum per role) so the pattern can be heard before it is routed to a sampler.
- 18 factory presets, user presets, 4 themes.

See `docs/DESIGN.md` for how it works.

![Themes](docs/screenshots/themes.png)

## Using it in a DAW

VST3 has no proper "MIDI effect" type, so the VST3 loads as an instrument that outputs MIDI:

- **Ableton Live:** put Amen Mapper on a MIDI track. On your sampler's track set *MIDI From* to that track and pick *Amen Mapper* in the second menu.
- **Bitwig, Reaper, FL Studio, Cubase, Studio One:** route the plugin's MIDI output to the sampler (in Reaper, put Amen Mapper before the sampler on the same track).
- **Logic Pro:** use **Amen Mapper MIDI FX** in the MIDI FX slot (AU MIDI-processor build, macOS only).
- **Standalone:** runs on its own clock with the preview kit on. Choose a MIDI output under *Options > Audio/MIDI Settings* to drive an external sampler.

## Build

CI (`.github/workflows/build.yml`) builds universal macOS (11+) VST3 + AU + AU MIDI FX + standalone and Windows x64 VST3 + standalone. It runs the engine tests and makes a `.pkg` and a `Setup.exe`, and publishes both to a GitHub Release.

```
cmake -B build -DCMAKE_BUILD_TYPE=Release            # fetches JUCE 8.0.4
# or: cmake -B build -DJUCE_DIR=/path/to/JUCE
cmake --build build --config Release
ctest --test-dir build                                # engine tests
```

macOS builds target macOS 11+ universal (Intel + Apple Silicon). No AVX2 or other `-march` flags are used. Windows builds use the static runtime. Linux needs the usual JUCE packages (ALSA, X11, Xrandr, Xinerama, Xcursor, freetype, fontconfig).

Layout: `Source/engine` is plain C++ with no JUCE (pattern, renderer, real-time player, presets, preview kit), with tests in `tests/`. `Source/plugin` is the JUCE wrapper, the editor and the themes. `tools/Snapshot.cpp` (`-DAMENMAPPER_BUILD_SNAPSHOT=ON`) renders the screenshots and smoke-tests the processor and the built VST3.

User presets are `.amenmap` files in `~/Library/Application Support/Amen Mapper/Presets` (macOS) or `%APPDATA%\Amen Mapper\Presets` (Windows). The session saves the pattern, the slice roles, the seed and every parameter.
