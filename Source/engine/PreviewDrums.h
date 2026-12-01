// A small synthesised drum kit, one sound per slice role, so the pattern can be heard in the
// standalone app (or before a sampler is routed). Not a break: just enough to follow the edits.
#pragma once

#include "Mapper.h"

#include <array>
#include <cmath>
#include <cstdint>

namespace amen
{

class PreviewDrums
{
public:
    void prepare (double sampleRate) { sr = sampleRate > 0 ? sampleRate : 44100.0; for (auto& v : voices) v = {}; }

    void trigger (Role role, int velocity, int slice)
    {
        Voice* v = &voices[0];
        for (auto& c : voices) if (! c.active) { v = &c; break; }
        if (v->active) for (auto& c : voices) if (c.age > v->age) v = &c;
        *v = {};
        v->active = true;
        v->role = role;
        v->gain = (float) velocity / 127.0f;
        v->tune = 1.0f + 0.04f * (float) ((slice * 7) % 9 - 4);   // each slice sounds a little different
        v->noise = 0x9E3779B9u ^ (uint32_t) (slice * 2654435761u);
        for (auto& c : voices)
            if (&c != v && c.active && role == Role::Hat && c.role == Role::Hat) c.choke = true;   // closed hats choke
    }

    void render (float* l, float* r, int num, float level)
    {
        const double dt = 1.0 / sr;
        for (auto& v : voices)
        {
            if (! v.active) continue;
            ++v.age;
            for (int i = 0; i < num; ++i)
            {
                const double t = v.t;
                float s = 0.0f, env = 0.0f;
                const float n = nextNoise (v);
                switch (v.role)
                {
                    case Role::Kick:
                    {
                        const double f = 48.0 * v.tune + 140.0 * std::exp (-t * 30.0);
                        v.phase += f * dt;
                        env = (float) std::exp (-t * 7.0);
                        s = (float) std::sin (2.0 * 3.14159265358979 * v.phase) * 1.1f;
                        break;
                    }
                    case Role::Snare:
                    case Role::Ghost:
                    {
                        v.phase += 190.0 * v.tune * dt;
                        env = (float) std::exp (-t * (v.role == Role::Ghost ? 30.0 : 16.0));
                        v.hp = n - v.lp; v.lp += 0.35f * (n - v.lp);
                        s = 0.55f * (float) std::sin (2.0 * 3.14159265358979 * v.phase) * (float) std::exp (-t * 25.0) + 0.7f * v.hp;
                        if (v.role == Role::Ghost) s *= 0.45f;
                        break;
                    }
                    case Role::Hat:
                    case Role::Cymbal:
                    {
                        v.lp += 0.6f * (n - v.lp);
                        s = (n - v.lp) * 0.6f;
                        env = (float) std::exp (-t * (v.role == Role::Hat ? (v.choke ? 200.0 : 45.0) : 5.0));
                        break;
                    }
                    case Role::Other:
                    default:
                    {
                        const double f = 120.0 * v.tune + 60.0 * std::exp (-t * 20.0);
                        v.phase += f * dt;
                        env = (float) std::exp (-t * 10.0);
                        s = (float) std::sin (2.0 * 3.14159265358979 * v.phase) * 0.8f + n * 0.05f;
                        break;
                    }
                }
                const float out = s * env * v.gain * level * 0.5f;
                l[i] += out;
                r[i] += out;
                v.t += dt;
                if (env < 1.0e-4f && t > 0.005) { v.active = false; break; }
            }
        }
    }

private:
    struct Voice
    {
        bool active = false, choke = false;
        Role role = Role::Kick;
        float gain = 0.0f, tune = 1.0f, lp = 0.0f, hp = 0.0f;
        double t = 0.0, phase = 0.0;
        uint32_t noise = 1, age = 0;
    };
    static float nextNoise (Voice& v)
    {
        v.noise ^= v.noise << 13; v.noise ^= v.noise >> 17; v.noise ^= v.noise << 5;
        return (float) ((double) v.noise / 2147483648.0 - 1.0);
    }
    std::array<Voice, 16> voices {};
    double sr = 44100.0;
};

} // namespace amen
