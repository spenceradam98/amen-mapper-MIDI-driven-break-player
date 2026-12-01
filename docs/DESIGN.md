# Amen Mapper (working name): design

MIDI break-slice sequencer for jungle. JUCE 8 + CMake. VST3 + AU + Standalone (instrument with MIDI out) and an AU MIDI FX build for Logic.
macOS 11+ universal (scalar C++, no `-march`) and Windows x64 (static CRT).

## Builds

| | Amen Mapper | Amen Mapper MIDI FX |
|---|---|---|
| Slot | Instrument: MIDI in, MIDI out, stereo out (preview kit) | AU MIDI processor (Logic's MIDI FX slot) |
| Formats | VST3, AU, Standalone | AU (macOS only) |

Both are the same code; `JucePlugin_IsMidiEffect` only removes the audio bus.

## Signal flow

```
host transport ----------------------> clock (Host / Key Hold / Internal)
                                          |
pattern (steps, velocities, roles) --> renderBar(bar, seed) --> scheduler --> MIDI out (note on/off, sample-accurate)
settings (reorder, drop, roll, fills)     ^                         |
perform keys (fill, straight, stutter) ---+                         +--> preview kit (optional audio)
live slice keys --> thru (remapped to the output layout) -----------^
```

## Slice map (Source/engine/Mapper.cpp)

- Slice `i` plays note `base + i` (Chromatic) or the `i`th white key from the base (White Keys). The default base is 36 (C1), the same as Chop Shop's root note.
- 4 to 32 slices. Each slice has a role: Kick, Snare, Hat, Ghost, Cymbal or Other. The default roles follow a typical one-bar funk break cut in 16ths (`KHKGSHGSHGKKSHGS`).
- Live keys in the slice zone come in chromatic and go out in the output layout (Key Thru). Other notes, CCs and sysex pass through.

## Pattern

- 1, 2 or 4 bars of 16 steps. Each step is a slice or a rest, with a velocity (Accent 127, Normal 100, Ghost 60).
- Text form, used by presets and the saved state: `0! . 2~ 3@90 ...` (`!` accent, `~` ghost, `@n` velocity, `.` rest).
- Editor tools: Straight (every slice in order), Shuffle (each step takes a random slice of the same role, beats 1 and 3 stay), Reverse, Copy Bar 1.

## Variation (renderBar)

Every bar is a pure function of `(pattern, settings, seed, bar)`. Randomness is a 64-bit hash of `(seed, bar, step, purpose)`, not a running generator, so:
the realtime player and the MIDI export agree exactly; seeking or looping in the host replays the same edits; and *Lock* just keys the hash on `bar mod loop length`.

Per step, in order (steps on beats 1 and 3 are skipped when *Keep 1 + 3* is on):

1. **Drop:** skip the step with chance *Drop*.
2. **Reorder:** with chance *Reorder*, play another slice. *Same Role* picks a random slice with the same role (falls back to Neighbour when it has none), *Neighbour* picks one or two slices away, *Any Slice* picks any other slice.
3. **Velocity humanize:** plus or minus up to 40.
4. **Roll:** with chance *Roll*, the step ratchets 2, 3 or 4 times (1/32, 1/48, 1/64), each hit 12% softer.

Swing pushes odd 16ths late by `(swing - 0.5) x 2` of a step: 75% puts them a 32nd late. Rolls and fills subdivide the swung step.

## Fills

A fill bar is one where `(bar + 1) mod every == 0`. The last 2, 4, 8 or 16 steps are replaced, with velocity rising across the fill:

| Type | What it plays |
|---|---|
| Snare Roll | A snare-role slice (seeded pick) at the fill rate |
| Stutter | The last slice the pattern played before the fill, repeated |
| Scatter | A random slice per hit, 15% rests |
| Reverse Run | The fill region's pattern steps backwards, the last step rolled |
| Build | Snare hits whose rate rises from 1 per step to the fill rate |
| Mixed | One of the above per fill (seeded) |

## Real-time player (Source/engine/Player.h)

- The block is split at each incoming MIDI event, so live keys act at their own sample.
- Each segment maps to a ppq range `[p0, p1)`. Every bar touching it is rendered (at most 64 events, no allocation) and events inside the range go out at `offset = (t - p0) x samplesPerPpq`.
- Note-offs are kept in a pending list by end ppq. A retrigger of a sounding note closes it first. A transport stop, a jump (host loop, locate) or a run-mode change sends every pending note-off at once.
- Clocks: *Host Transport* uses the host's ppq (pre-roll and negative positions wrap correctly); *Key Hold* starts a clock at 0 on the first held key and stops on the last release; *Internal* runs from PLAY at the BPM knob. The standalone app defaults to Internal with the preview kit on.
- Perform keys (the octave below the base note): C holds a fill over the whole bar, D rolls a new seed, E plays the pattern straight, F repeats the last slice at the fill rate.

## MIDI export

DRAG MIDI renders `max(4 bars, loop length, fill period)` bars (rounded up to whole loops, at most 16) with `renderClip`, the same function the player uses, at 960 ticks per quarter, on the output channel, with a tempo and 4/4 meta event.

## Preview kit (Source/engine/PreviewDrums.h)

One synthesised voice per role: a pitch-swept sine kick, a tone plus noise snare (ghosts quieter and shorter), high-passed noise hats (a new hat chokes the last), a long noise cymbal and a tom for Other. Each slice is detuned a little so reordered slices of one role still sound different. 16 voices, oldest stolen.

## Tests

`tests/EngineTests.cpp` (run by CTest and CI): key layouts, the step text form, swing timing, seed determinism, lock, each reorder mode, Keep 1 + 3, drop, roll spacing and rate, each fill type, perform keys, multi-bar and negative bars, every factory preset, player timing to the sample against a host (and with odd block sizes), note-off pairing, stop and loop flushes, Key Thru remapping, Key Hold and Internal clocks, and the preview kit.

`tools/Snapshot.cpp` drives the real processor with a fake host playhead (MIDI out, preview audio), checks the state round trip and the MIDI export, plays every factory preset, renders the screenshots, and loads the built VST3 like a host.
