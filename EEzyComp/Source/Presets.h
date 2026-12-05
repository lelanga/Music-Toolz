#pragma once
#include "Params.h"

namespace cp
{
// Original factory presets. Thresholds assume peaks around -6 dBFS: press Smart Set to fit your track.
struct Preset
{
    const char* name;
    const char* category;
    Style style;
    float thr, ratio, attack, release;
    float knee = 6.0f, range = 40.0f, punch = 0.0f, drive = 0.0f, mix = 100.0f;
    bool smart = true;
    int lookahead = 0;
    ChannelMode mode = ChannelMode::stereo;
    float link = 100.0f, sideOffset = 0.0f, scHpf = 20.0f;
    bool scExt = false;
    float width = 100.0f, monoBass = 0.0f;

    Preset& k (float v)  { knee = v; return *this; }
    Preset& rg (float v) { range = v; return *this; }
    Preset& tg (float v) { punch = v; return *this; }
    Preset& dr (float v) { drive = v; return *this; }
    Preset& mx (float v) { mix = v; return *this; }
    Preset& noSmart()    { smart = false; return *this; }
    Preset& la (int v)   { lookahead = v; return *this; }
    Preset& md (ChannelMode m, float sideOff = 0.0f) { mode = m; sideOffset = sideOff; return *this; }
    Preset& lk (float v) { link = v; return *this; }
    Preset& hp (float v) { scHpf = v; return *this; }
    Preset& ext()        { scExt = true; return *this; }
    Preset& wd (float v) { width = v; return *this; }
    Preset& mb (float v) { monoBass = v; return *this; }
};

inline const std::vector<Preset>& presets()
{
    using S = Style;
    using M = ChannelMode;
    static const std::vector<Preset> p = []
    {
        std::vector<Preset> v;
        const auto add = [&v] (Preset x) -> Preset& { v.push_back (x); return v.back(); };
        add ({ "Default", "Start", S::clean, -18, 3, 10, 150 });
        add ({ "Gentle Leveler", "Start", S::opto, -20, 2.5f, 15, 200 }).k (10);

        add ({ "Kick Punch", "Drums", S::punch, -16, 4, 20, 80 }).tg (40).noSmart().mx (100);
        add ({ "Snare Snap", "Drums", S::fet, -18, 4, 8, 70 }).hp (150).tg (30).dr (15).noSmart();
        add ({ "Hi-Hat Tame", "Drums", S::clean, -24, 3, 1, 50 }).k (4).hp (2000).noSmart();
        add ({ "Room Crush", "Drums", S::fet, -32, 10, 1, 200 }).k (0).hp (100).dr (35).mx (60);
        add ({ "Drum Bus Glue", "Drums", S::glue, -16, 3, 30, 150 }).hp (100).mx (80);
        add ({ "NY Parallel Drums", "Drums", S::fet, -30, 12, 1, 60 }).k (0).hp (100).dr (25).mx (35).noSmart();
        add ({ "Log Drum Knock", "Drums", S::punch, -18, 5, 10, 90 }).hp (70).tg (35).dr (15).mx (80).noSmart();

        add ({ "Bass Guitar Even", "Bass", S::opto, -20, 4, 20, 120 }).hp (90);
        add ({ "808 Control", "Bass", S::punch, -16, 5, 12, 140 }).hp (50).mb (120).dr (10);
        add ({ "Sub Steady", "Bass", S::clean, -18, 4, 25, 200 }).k (8).mb (150);

        add ({ "Lead Vocal Smooth", "Vocals", S::opto, -22, 3.5f, 10, 100 }).hp (90).k (10);
        add ({ "Lead Vocal Upfront", "Vocals", S::fet, -22, 4, 3, 80 }).hp (100).dr (20).mx (85);
        add ({ "Rap Vocal Punch", "Vocals", S::fet, -20, 6, 3, 60 }).hp (100).tg (15).dr (15);
        add ({ "Backing Vocals Tuck", "Vocals", S::opto, -24, 4, 15, 120 }).hp (120).k (10).wd (130);
        add ({ "Vocal Bus Glue", "Vocals", S::glue, -18, 2.5f, 20, 150 }).hp (100);
        add ({ "Podcast Voice", "Vocals", S::opto, -24, 4, 10, 130 }).hp (90).la (2);
        add ({ "Broadband De-Ess", "Vocals", S::clean, -30, 6, 1, 40 }).hp (5500).k (3).noSmart().la (1);

        add ({ "Acoustic Guitar", "Instruments", S::opto, -20, 2.5f, 20, 150 }).hp (100).k (10);
        add ({ "Electric Guitar", "Instruments", S::punch, -18, 4, 15, 120 }).hp (150);
        add ({ "Piano Natural", "Instruments", S::tube, -20, 2.5f, 30, 250 }).hp (80);
        add ({ "Synth Pad Breathe", "Instruments", S::tube, -22, 2.5f, 50, 300 }).hp (150).wd (140);
        add ({ "Keys & Synth Bus", "Instruments", S::glue, -18, 2, 30, 200 }).hp (100).wd (115);

        add ({ "Mix Bus Glue", "Mix Bus", S::glue, -14, 2, 30, 200 }).hp (90).mx (100);
        add ({ "Mix Bus Punch", "Mix Bus", S::punch, -14, 2, 30, 120 }).hp (80).tg (25);
        add ({ "Mix Tube Warmth", "Mix Bus", S::tube, -16, 1.8f, 30, 250 }).dr (25).hp (60);
        add ({ "Amapiano Mix Bus", "Mix Bus", S::glue, -14, 2, 30, 150 }).hp (60).tg (20).mb (100).wd (110);

        add ({ "Master Gentle", "Mastering", S::master, -12, 1.5f, 30, 250 }).hp (30).k (10).la (3);
        add ({ "Master Loud", "Mastering", S::master, -14, 2.5f, 20, 150 }).hp (40).la (3).rg (6);
        add ({ "Master M/S Focus", "Mastering", S::master, -14, 2, 30, 200 }).md (M::midSide, 4).hp (30).la (3);
        add ({ "Master Wide + Mono Bass", "Mastering", S::master, -12, 1.5f, 30, 250 }).hp (30).wd (115).mb (120).la (3);
        add ({ "Tame Wide Sides", "Mastering", S::clean, -20, 3, 20, 150 }).md (M::sideOnly).hp (200);

        add ({ "Sidechain Duck (Ext)", "Creative", S::clean, -30, 8, 1, 180 }).ext().k (3).noSmart();
        add ({ "Tube Smash Parallel", "Creative", S::tube, -36, 10, 5, 120 }).dr (60).mx (40);
        add ({ "Pumping Bus", "Creative", S::punch, -28, 8, 5, 200 }).noSmart().k (0);
        return v;
    }();
    return p;
}
} // namespace cp
