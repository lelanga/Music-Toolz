#pragma once
#include "Params.h"
#include <vector>

namespace eq
{
// Starter settings. Unlisted bands stay off; unlisted values use parameter defaults.
struct PresetBand { int band; Type type; float freq, gain, q; int slope = 2; Place place = Place::stereo; float dynThr = -24.0f, dynRange = 0.0f; };
struct Preset { const char* name; const char* description; std::vector<PresetBand> bands; };

inline const std::vector<Preset>& presets()
{
    static const std::vector<Preset> p {
        { "Clean Slate", "All bands off.", {} },
        { "Vocal Clarity", "Rumble cut, less boxiness, presence, air, dynamic de-ess.",
          { { 1, Type::lowCut, 90, 0, 0.71f, 2 }, { 3, Type::bell, 320, -2.5f, 1.2f }, { 5, Type::bell, 3000, 2.0f, 0.9f },
            { 6, Type::bell, 6500, 0, 3.0f, 2, Place::stereo, -30, -6 }, { 7, Type::highShelf, 11000, 2.5f, 0.71f } } },
        { "Kick Tight", "Sub control, punch, less cardboard, beater click.",
          { { 1, Type::lowCut, 28, 0, 0.71f, 3 }, { 2, Type::bell, 60, 3.0f, 1.2f }, { 3, Type::bell, 350, -4.0f, 1.5f }, { 6, Type::bell, 4000, 3.0f, 1.5f } } },
        { "Bass Tidy", "Steep sub cut, dynamic low-mid control, gentle top roll-off.",
          { { 1, Type::lowCut, 35, 0, 0.71f, 4 }, { 3, Type::bell, 250, 0, 1.2f, 2, Place::stereo, -26, -5 }, { 8, Type::highCut, 8000, 0, 0.71f, 1 } } },
        { "Mud Remover", "Dynamic low-mid dip that only works when the mud builds up.",
          { { 3, Type::bell, 280, -1.0f, 1.4f, 2, Place::stereo, -28, -4 } } },
        { "Harshness Tamer", "Two dynamic bells on the harsh upper mids.",
          { { 5, Type::bell, 2500, 0, 2.5f, 2, Place::stereo, -30, -5 }, { 6, Type::bell, 4500, 0, 2.5f, 2, Place::stereo, -32, -5 } } },
        { "Mono Lows", "Removes stereo width below 150 Hz for a solid low end.",
          { { 1, Type::lowCut, 150, 0, 0.71f, 2, Place::side } } },
        { "Mix Air", "Subtle low warmth, airy top, side-only sub cut.",
          { { 1, Type::lowCut, 100, 0, 0.71f, 1, Place::side }, { 2, Type::lowShelf, 80, 1.0f, 0.71f }, { 7, Type::highShelf, 12000, 2.5f, 0.71f } } },
        { "Telephone", "Narrow mid-range lo-fi effect.",
          { { 1, Type::lowCut, 400, 0, 0.71f, 2 }, { 5, Type::bell, 1200, 6.0f, 1.0f }, { 8, Type::highCut, 3000, 0, 0.71f, 2 } } },
    };
    return p;
}
} // namespace eq
