#pragma once
#include "Params.h"

namespace lm
{
// Original factory presets. Gain assumes a mix peaking around -6 dBFS: use Learn or Auto Loudness to fit your track.
struct Preset
{
    const char* name;
    const char* category;
    Style style;
    float gain, ceiling;
    int target = 2; // Spotify -14
    float attack = 2.0f, release = 80.0f;
    bool autoAttack = true, autoRelease = true;
    float link = 100.0f;
    Mode mode = Mode::stereo;
    float side = 0.0f, clip = 0.0f;
    ClipType clipType = ClipType::soft;
    SatType satType = SatType::tape;
    float sat = 0.0f, air = 0.0f, low = 0.0f, width = 100.0f, monoBass = 0.0f;

    Preset& tg (int t)   { target = t; return *this; }
    Preset& att (float a, bool autoA = false) { attack = a; autoAttack = autoA; return *this; }
    Preset& rel (float r, bool autoR = true) { release = r; autoRelease = autoR; return *this; }
    Preset& lk (float v) { link = v; return *this; }
    Preset& ms (float s) { mode = Mode::midSide; side = s; return *this; }
    Preset& cl (float a, ClipType t = ClipType::soft) { clip = a; clipType = t; return *this; }
    Preset& st (SatType t, float a) { satType = t; sat = a; return *this; }
    Preset& ai (float v) { air = v; return *this; }
    Preset& lo (float v) { low = v; return *this; }
    Preset& wd (float v) { width = v; return *this; }
    Preset& mb (float v) { monoBass = v; return *this; }
};

inline const std::vector<Preset>& presets()
{
    using S = Style;
    using C = ClipType;
    using T = SatType;
    static const std::vector<Preset> p = []
    {
        std::vector<Preset> v;
        const auto add = [&v] (Preset x) -> Preset& { v.push_back (x); return v.back(); };
        // Targets: 0 Off, 1 Custom, 2 Spotify, 3 Apple, 4 YouTube, 5 Amazon, 6 Tidal, 7 Deezer, 8 SoundCloud, 9 Club, 10 CD, 11 Podcast, 12 EBU, 13 ATSC
        add ({ "Default", "Start", S::clean, 0, -1.0f });
        add ({ "Safety Ceiling", "Start", S::safe, 0, -1.0f }).tg (0);

        add ({ "Streaming -14 Clean", "Mastering", S::clean, 6, -1.0f }).tg (2);
        add ({ "Apple Music -16", "Mastering", S::clean, 4, -1.0f }).tg (3);
        add ({ "Modern Pop Loud", "Mastering", S::modern, 9, -1.0f }).tg (2).cl (35, C::smooth).ai (30);
        add ({ "Club Master -8", "Mastering", S::loud, 12, -0.3f }).tg (9).cl (60, C::soft).st (T::tape, 15).mb (100);
        add ({ "EDM Slam", "Mastering", S::loud, 13, -0.3f }).tg (9).cl (70, C::hard).ai (25).lo (20).mb (120);
        add ({ "Hip-Hop Master", "Mastering", S::punch, 9, -1.0f }).tg (2).cl (40, C::cubic).lo (30).mb (100);
        add ({ "Amapiano Master", "Mastering", S::punch, 9, -1.0f }).tg (2).cl (45, C::smooth).lo (25).ai (20).mb (110).wd (110);
        add ({ "Afro House Master", "Mastering", S::modern, 10, -0.5f }).tg (9).cl (50, C::soft).ai (20).mb (100);
        add ({ "Rock Master", "Mastering", S::punch, 8, -1.0f }).tg (2).st (T::tape, 20).cl (30, C::analog);
        add ({ "Acoustic Natural", "Mastering", S::safe, 4, -1.0f }).tg (3).rel (150).ai (15);
        add ({ "Classical Safe", "Mastering", S::safe, 2, -1.0f }).tg (0).rel (300);
        add ({ "Mid/Side Wide Master", "Mastering", S::modern, 8, -1.0f }).tg (2).ms (-50).wd (115).mb (120).ai (20);
        add ({ "Tape Warm Master", "Mastering", S::clean, 7, -1.0f }).tg (2).st (T::tape, 30).ai (15).lo (15);
        add ({ "Broadcast EBU R128", "Mastering", S::safe, 0, -1.0f }).tg (12);
        add ({ "Broadcast ATSC A/85", "Mastering", S::safe, 0, -2.0f }).tg (13);
        add ({ "Podcast -16", "Mastering", S::bus, 6, -1.0f }).tg (11).st (T::console, 20);

        add ({ "Mix Bus Catch", "Mix Bus", S::bus, 2, -1.0f }).tg (0).rel (120);
        add ({ "Mix Bus Tape Glue", "Mix Bus", S::bus, 3, -1.0f }).tg (0).st (T::tape, 25);
        add ({ "Mix Bus Console Drive", "Mix Bus", S::bus, 3, -1.0f }).tg (0).st (T::console, 50).cl (20, C::analog);

        add ({ "Drum Bus Clip + Limit", "Drums", S::punch, 6, -1.0f }).tg (0).cl (60, C::smooth).att (1.0f).rel (60, false);
        add ({ "Kick Clipper", "Drums", S::punch, 6, -1.0f }).tg (0).cl (80, C::hard).att (0.5f).rel (40, false);
        add ({ "Snare Crack", "Drums", S::punch, 6, -1.0f }).tg (0).cl (70, C::cubic).st (T::transistor, 20).att (0.5f).rel (30, false);
        add ({ "Log Drum Slam", "Drums", S::loud, 8, -1.0f }).tg (0).cl (65, C::soft).st (T::tube, 20).lo (20);
        add ({ "Hi-Hat Tame", "Drums", S::safe, 4, -6.0f }).tg (0).att (0.5f).rel (20, false);

        add ({ "808 Clip", "Bass", S::punch, 6, -1.0f }).tg (0).cl (70, C::sine).st (T::transformer, 25).rel (100, false);
        add ({ "Bass Guitar Limit", "Bass", S::bus, 4, -1.0f }).tg (0).st (T::tube, 15).rel (120);

        add ({ "Vocal Peak Catcher", "Vocals", S::clean, 4, -3.0f }).tg (0).att (1.0f).rel (60);
        add ({ "Rap Vocal Loud", "Vocals", S::punch, 8, -1.0f }).tg (0).cl (30, C::soft).st (T::tube, 20).ai (30);
        add ({ "Vocal Air + Presence", "Vocals", S::clean, 3, -1.0f }).tg (0).ai (50).st (T::exciter, 25);
        add ({ "Backing Vocal Bus", "Vocals", S::bus, 4, -1.0f }).tg (0).wd (130).ai (25);

        add ({ "Synth Lead Bite", "Instruments", S::punch, 5, -1.0f }).tg (0).st (T::transistor, 30).cl (30, C::analog);
        add ({ "Piano Gentle", "Instruments", S::safe, 3, -1.0f }).tg (0).st (T::warm, 20).rel (150);
        add ({ "Guitar Bus Warm", "Instruments", S::bus, 4, -1.0f }).tg (0).st (T::tube, 30);

        add ({ "Tube Glow", "Creative", S::clean, 6, -1.0f }).tg (0).st (T::tube, 60).ai (20);
        add ({ "Crushed Room", "Creative", S::loud, 18, -1.0f }).tg (0).cl (100, C::hard).st (T::transistor, 60);
        return v;
    }();
    return p;
}
} // namespace lm
