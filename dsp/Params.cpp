/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz */
#include "Params.h"
#include <cmath>
#include <cstdio>
#include <cstring>

namespace f5
{
static const char *const ONOFF[] = {"Off", "On"};
static const char *const EMODE[] = {"One Shot", "Cycle"};
static const char *const ASSIGN[] = {"Polyphonic", "Round Robin", "Channels 1-6"};
static const char *const BWAVE[] = {"Sine", "Square", "Triangle"};
const char *const ALGO_NAME[NALGO] = {"dorcrinx time", "silver tulips", "loraxagon space", "perelman pearls", "gorbachev gas",
                                      "vector 06-c",   "pentagon2100",  "ut-88 fortran",   "twin q conjecture"};
const char *const ALGO_SLIDER[NALGO][4] = {
    {"Time L", "Time R", "Feedback", "Complicate"},
    {"Rate", "Stage Offset", "Resonance", "Sweep Depth"},
    {"Space L", "Space R", "Feedback", "Damp"},
    {"Decay", "Room Size", "Shift", "Shift Mix"},
    {"Rate", "Offset / Time", "Resonance", "Reverb Mix"},
    {"Frequency", "Depth", "Feedback", "Stretch"},
    {"Density", "Grain Size", "Grain Pitch", "Position"},
    {"Scan Rate", "Stretch", "FDN Feedback", "FDN Mix"},
    {"Delay", "Depth", "Feedback", "Rate"},
};
const char *const ALGO_MODE[NALGO][3] = {
    {"Clean", "Flange", "Smear"},   {"Positive", "Negative", "Through Zero"}, {"Wide", "Large", "Reverse"},
    {"Up", "Down", "Both"},         {"Short", "Medium", "Long"},              {"Positive", "Negative", "Through Zero"},
    {"Forward", "Reverse", "Random"}, {"Forward", "Pendulum", "Random"},      {"Soft", "Hard", "Chaos"},
};
static const char *const ALGO_LIST[NALGO] = {"Dorcrinx Time", "Silver Tulips", "Loraxagon Space", "Perelman Pearls",
                                             "Gorbachev Gas", "Vector 06-C",   "Pentagon2100",    "UT-88 Fortran",
                                             "Twin Q Conjecture"};
static const char *const MODE3[] = {"1", "2", "3"};
static char destNames[NDEST][32];
static const char *destList[NDEST];
static bool destReady = false;
static void makeDest()
{
    if (destReady)
        return;
    static const char *const vn[6] = {"Odd", "Even", "Partials", "Tilt", "Tune", "Octave"};
    static const char *const dn[7] = {"DSP 1", "DSP 2", "DSP 3", "DSP 4", "DSP Filter", "DSP Mix", "Morph"};
    for (int d = 0; d < NDEST; d++) {
        if (d < NVOICE * 6)
            std::snprintf(destNames[d], 32, "%s %d", vn[d % 6], d / 6 + 1);
        else
            std::snprintf(destNames[d], 32, "%s", dn[d - NVOICE * 6]);
        destList[d] = destNames[d];
    }
    destReady = true;
}
int destOf(int p)
{
    for (int d = 0; d < NDEST; d++)
        if (destParam(d) == p)
            return d;
    return -1;
}
const float GEST_BEATS[NGLEN] = {4.0f, 8.0f, 16.0f, 1.0f, 2.0f};
const char *const GEST_LEN_NAME[NGLEN] = {"1 BAR", "2 BAR", "4 BAR", "1/4", "1/2"};
static const char *const BACT[NBACT] = {"Envelope", "Morph", "Spark", "All"};

int destParam(int d)
{
    if (d < 0 || d >= NDEST)
        return -1;
    if (d < NVOICE * 6)
        return vp(d / 6, d % 6);
    static const int t[7] = {P_DSP_1, P_DSP_2, P_DSP_3, P_DSP_4, P_DSP_FILTER, P_DSP_MIX, P_MORPH};
    return t[d - NVOICE * 6];
}
const char *destName(int d)
{
    makeDest();
    return d >= 0 && d < NDEST ? destList[d] : "";
}
struct DestInit {
    DestInit() { makeDest(); }
} destInit;

#define N(id, name, lo, hi, def) {id, name, lo, hi, def, K_NUM, nullptr}
#define S(id, name, lo, hi, def) {id, name, lo, hi, def, K_SIGNED, nullptr}
#define T(id, name, def) {id, name, 0, 127, def, K_PCT, nullptr}
#define C(id, name, n, def, list) {id, name, 0, (n) - 1, def, K_CHOICE, list}
#define B(id, name, def) {id, name, 0, 1, def, K_ONOFF, ONOFF}
#define VOICE(n)                                                                                                     \
    T("v" #n "_odd", "Odd Harmonics " #n, 0), T("v" #n "_even", "Even Harmonics " #n, 0),                            \
        {"v" #n "_part", "Harmonic Partials " #n, 0, 127, 40, K_PARTIALS, nullptr},                                  \
        S("v" #n "_tilt", "Harmonic Tilt " #n, -64, 63, 0), S("v" #n "_tune", "Tuning " #n, -1200, 1200, 0),       \
        S("v" #n "_oct", "Octave " #n, -3, 3, 0), B("v" #n "_mult", "Multiplication " #n, 0),                       \
        {"v" #n "_link", "Link " #n, 0, 63, 0, K_MASK, nullptr}
#define ENV(n, a, d, s, r)                                                                                           \
    C("e" #n "_mode", "Envelope " #n " Mode", NEMODE, EM_ONESHOT, EMODE), T("e" #n "_1", "Envelope " #n " Attack / Rate", a), \
        T("e" #n "_2", "Envelope " #n " Decay / Spread", d), T("e" #n "_3", "Envelope " #n " Sustain / Fade", s),          \
        T("e" #n "_4", "Envelope " #n " Release / Depth", r)
#define BALL(n, dest, xf, yf, yp)                                                                                    \
    B("b" #n "_run", "Ball " #n " Run", 0), {"b" #n "_dest", "Ball " #n " Target", 0, NDEST - 1, dest, K_CHOICE, destList},   \
        T("b" #n "_depth", "Ball " #n " Depth", 40), C("b" #n "_xw", "Ball " #n " X Wave", NBWAVE, BW_SINE, BWAVE),     \
        T("b" #n "_xa", "Ball " #n " Amplitude X", 64), T("b" #n "_xf", "Ball " #n " Frequency X", xf),               \
        T("b" #n "_xp", "Ball " #n " Phase X", 0), C("b" #n "_yw", "Ball " #n " Y Wave", NBWAVE, BW_SINE, BWAVE),     \
        T("b" #n "_ya", "Ball " #n " Amplitude Y", 64), T("b" #n "_yf", "Ball " #n " Frequency Y", yf),               \
        T("b" #n "_yp", "Ball " #n " Phase Y", yp), B("b" #n "_mag", "Ball " #n " Magnet", 0),                        \
        T("b" #n "_mstr", "Ball " #n " Magnet Strength", 0), T("b" #n "_mx", "Ball " #n " Magnet X", 64),            \
        T("b" #n "_my", "Ball " #n " Magnet Y", 64)

const ParamDef PARAMS[NPARAM] = {
    VOICE(1), VOICE(2), VOICE(3), VOICE(4), VOICE(5), VOICE(6),
    ENV(1, 2, 64, 100, 40), ENV(2, 2, 64, 100, 40),
    {"loc_a", "Location A", 0, 127, 64, K_PAN, nullptr},
    {"loc_b", "Location B", 0, 127, 34, K_PAN, nullptr},
    {"loc_c", "Location C", 0, 127, 94, K_PAN, nullptr},
    T("morph", "Morph", 0), B("morph_on", "Morph On", 0), B("lock", "Harmonic Lock", 0),
    C("assign", "Voice Assign", NASSIGN, AS_POLY, ASSIGN), B("keep_pitch", "Keep Pitch", 1),
    B("dsp_on", "DSP On", 0), {"dsp_algo", "DSP Algorithm", 0, NALGO - 1, AL_LORAXAGON, K_CHOICE, ALGO_LIST},
    C("dsp_mode", "DSP Mode", 3, 0, MODE3),
    T("dsp_1", "DSP Parameter 1", 64), T("dsp_2", "DSP Parameter 2", 64), T("dsp_3", "DSP Parameter 3", 64),
    T("dsp_4", "DSP Parameter 4", 64), S("dsp_filter", "DSP Filter", -64, 63, 0), T("dsp_mix", "DSP Mix", 40),
    B("phys_on", "Physics On", 0), T("phys_speed", "Physics Speed", 40),
    BALL(1, 0, 32, 48, 64), BALL(2, 6, 40, 24, 20), BALL(3, 12, 20, 56, 90), BALL(4, 18, 52, 36, 40), BALL(5, 24, 28, 44, 110),
    T("pnl_volume", "Volume", 100), T("velocity", "Velocity", 64), N("pb_range", "Bend Range", 0, 24, 2),
    T("glide", "Glide", 0),
    B("bounce", "Bounce", 0), C("bounce_act", "Bounce Action", NBACT, BA_ENV, BACT), B("phys_sync", "Physics Sync", 0),
};

int partialsOf(int v)
{
    /* 0..127 onto 1 .. 580, slowly at first (the few low partials matter most) */
    float x = (float)(v < 0 ? 0 : v > 127 ? 127 : v) / 127.0f;
    return 1 + (int)std::lround(579.0 * std::pow(x, 2.6));
}

void paramText(int p, int v, char *out, int n)
{
    if (p < 0 || p >= NPARAM) {
        std::snprintf(out, n, "%d", v);
        return;
    }
    const ParamDef &d = PARAMS[p];
    /* the DSP's four: named by the algorithm (shown elsewhere), here the value */
    switch (d.kind) {
    case K_CHOICE:
    case K_ONOFF:
        std::snprintf(out, n, "%s", d.choice && v >= d.lo && v <= d.hi ? d.choice[v - d.lo] : "?");
        break;
    case K_SIGNED:
        if (p >= P_V1 && p < P_E1 && (p - P_V1) % NVP == VP_TUNE)
            std::snprintf(out, n, "%+.2f st", v * 0.01);
        else
            std::snprintf(out, n, v > 0 ? "+%d" : "%d", v);
        break;
    case K_PCT:
        std::snprintf(out, n, "%d", (int)std::lround(v * 100.0 / 127.0));
        break;
    case K_PAN:
        if (v == 64)
            std::snprintf(out, n, "C");
        else
            std::snprintf(out, n, "%c%d", v < 64 ? 'L' : 'R', (int)std::lround(std::abs(v - 64) * 50.0 / 64.0));
        break;
    case K_PARTIALS:
        std::snprintf(out, n, "%d", partialsOf(v));
        break;
    case K_MASK: {
        int k = 0;
        for (int i = 0; i < NVOICE && k < n - 1; i++)
            out[k++] = (v >> i) & 1 ? (char)('1' + i) : '-';
        out[k] = 0;
        break;
    }
    default:
        std::snprintf(out, n, "%d", v);
    }
}

void seqClear(SeqData &s) { std::memset(&s, 0, sizeof s); }

void programInit(Program &p)
{
    std::memset(&p, 0, sizeof p);
    std::snprintf(p.name, NAME_LEN, "Init Patch");
    for (int i = 0; i < NPARAM; i++)
        p.p[i] = (int16_t)PARAMS[i].def;
    seqClear(p.seq);
}

} // namespace f5
