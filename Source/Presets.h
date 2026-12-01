#pragma once

/** Werkspresets (eigene Einstellungen, keine Herstellerpresets).
    ratio: 0=1.5 1=2 2=3 3=5 4=7 5=10   os: 0=off 1=2x 2=4x */
struct OvcaPreset
{
    const char* name;
    float threshold;     // dBu
    int ratio;
    float makeup;        // dB
    float attackMs;
    float releaseSec;
    bool autoRelease;
    bool limiter;
    float limThreshold;  // dBu
    float scHpf;         // Hz, 0 = off
    float mix;           // %
    int oversampling;
};

static const OvcaPreset ovcaPresets[] = {
    { "default",               0.0f, 2,  0.0f, 10.0f, 0.4f, false, false, 18.0f,   0.0f, 100.0f, 0 },
    { "transparent mix bus",   2.0f, 0,  1.0f, 30.0f, 0.4f, true,  false, 18.0f,  60.0f, 100.0f, 0 },
    { "mix bus glue",          0.0f, 1,  2.0f, 30.0f, 0.3f, true,  false, 18.0f,   0.0f, 100.0f, 0 },
    { "mix bus punch",        -2.0f, 2,  3.0f, 10.0f, 0.1f, false, false, 18.0f,   0.0f, 100.0f, 0 },
    { "master gentle + limit", 4.0f, 0,  1.0f, 60.0f, 0.5f, true,  true,  16.0f,  90.0f, 100.0f, 1 },
    { "drum bus tight",       -6.0f, 3,  5.0f,  3.0f, 0.15f, false, false, 18.0f,  90.0f, 100.0f, 1 },
    { "drum bus smash",      -14.0f, 5, 10.0f,  0.5f, 0.1f, false, true,  14.0f,  60.0f, 100.0f, 1 },
    { "drum bus parallel",   -18.0f, 5, 12.0f,  1.0f, 0.1f, false, false, 18.0f,  60.0f,  40.0f, 1 },
    { "kick",                 -8.0f, 3,  4.0f, 20.0f, 0.15f, false, false, 18.0f,   0.0f, 100.0f, 0 },
    { "snare crack",          -8.0f, 2,  4.0f, 30.0f, 0.1f, false, false, 18.0f,   0.0f, 100.0f, 0 },
    { "overheads",            -4.0f, 1,  2.0f, 10.0f, 0.3f, true,  false, 18.0f, 120.0f, 100.0f, 0 },
    { "bass even",           -10.0f, 3,  5.0f, 30.0f, 0.3f, true,  false, 18.0f,   0.0f, 100.0f, 0 },
    { "bass limit",           -6.0f, 4,  4.0f, 10.0f, 0.2f, false, true,  10.0f,   0.0f, 100.0f, 1 },
    { "lead vocal",          -10.0f, 2,  5.0f,  3.0f, 0.2f, true,  false, 18.0f,  90.0f, 100.0f, 0 },
    { "vocal leveler",       -14.0f, 1,  5.0f, 10.0f, 1.0f, true,  false, 18.0f,  90.0f, 100.0f, 0 },
    { "vocal tape safe",     -10.0f, 2,  5.0f,  1.0f, 0.2f, true,  true,  12.0f,  90.0f, 100.0f, 0 },
    { "acoustic guitar",      -8.0f, 1,  3.0f, 10.0f, 0.3f, true,  false, 18.0f,  90.0f, 100.0f, 0 },
    { "electric guitar bus",  -6.0f, 2,  3.0f, 20.0f, 0.3f, false, false, 18.0f,  60.0f, 100.0f, 0 },
    { "piano",                -6.0f, 1,  3.0f, 30.0f, 0.5f, true,  false, 18.0f,   0.0f, 100.0f, 0 },
    { "strings soft",         -4.0f, 0,  2.0f, 90.0f, 1.0f, true,  false, 18.0f,   0.0f, 100.0f, 0 },
    { "pump",                -14.0f, 4,  8.0f, 30.0f, 0.1f, false, false, 18.0f,   0.0f, 100.0f, 0 },
    { "limiter only",         12.0f, 0,  0.0f, 10.0f, 0.4f, false, true,   8.0f,   0.0f, 100.0f, 2 }
};

static const int ovcaNumPresets = (int) (sizeof (ovcaPresets) / sizeof (ovcaPresets[0]));
