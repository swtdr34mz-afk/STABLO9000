/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz */
/* STABLO9000's factory: the INIT PATCH and three SIGNATURE sounds to learn from (a poly, a pad, a bass). Additive the
 * Programma's way: each voice its own spectrum, the six slightly apart (so the chords breathe), the DSP doing the
 * room and the balls doing the slow motion. The rest is the player's to make. */
#include "Presets.h"
#include <cstdio>
#include <utility>
#include <vector>

namespace f5
{
namespace
{
using KV = std::pair<int, int>;
struct Def {
    const char *name;
    std::vector<KV> kv;
};

Program make(const Def &d)
{
    Program p;
    programInit(p);
    std::snprintf(p.name, NAME_LEN, "%s", d.name);
    for (auto &kv : d.kv)
        p.p[kv.first] = (int16_t)kv.second;
    return p;
}

/* all six voices: the same spectrum, each a few cents apart */
void voices(std::vector<KV> &kv, int odd, int even, int part, int tilt, int oct, const int *cents)
{
    for (int v = 0; v < NVOICE; v++) {
        kv.push_back({vp(v, VP_ODD), odd});
        kv.push_back({vp(v, VP_EVEN), even});
        kv.push_back({vp(v, VP_PART), part});
        kv.push_back({vp(v, VP_TILT), tilt});
        kv.push_back({vp(v, VP_OCT), oct});
        kv.push_back({vp(v, VP_TUNE), cents[v]});
    }
}
void env(std::vector<KV> &kv, int g, int mode, int a, int d, int s, int r)
{
    kv.push_back({ep(g, EP_MODE), mode});
    kv.push_back({ep(g, EP_1), a});
    kv.push_back({ep(g, EP_2), d});
    kv.push_back({ep(g, EP_3), s});
    kv.push_back({ep(g, EP_4), r});
}
void ball(std::vector<KV> &kv, int b, int dest, int depth, int xf, int yf)
{
    kv.push_back({bp(b, BP_RUN), 1});
    kv.push_back({bp(b, BP_DEST), dest});
    kv.push_back({bp(b, BP_DEPTH), depth});
    kv.push_back({bp(b, BP_XF), xf});
    kv.push_back({bp(b, BP_YF), yf});
}

std::vector<Def> defs()
{
    std::vector<Def> out;
    out.push_back({"Init Patch", {}});

    /* POLY: a glassy choir - soft odd and even partials, a slow tilt bloom from the balls, the wide FDN room */
    {
        Def d{"SIG Glass Choir", {}};
        static const int cents[6] = {-6, 4, 0, 7, -3, 9};
        voices(d.kv, 56, 74, 46, -18, 0, cents);
        d.kv.push_back({vp(1, VP_EVEN), 92});      /* every other voice a little brighter: chords shimmer */
        d.kv.push_back({vp(3, VP_EVEN), 92});
        d.kv.push_back({vp(5, VP_ODD), 70});
        env(d.kv, 0, EM_ONESHOT, 30, 74, 92, 78);
        env(d.kv, 1, EM_ONESHOT, 36, 78, 88, 82);
        d.kv.push_back({P_DSP_ON, 1});
        d.kv.push_back({P_DSP_ALGO, AL_LORAXAGON});
        d.kv.push_back({P_DSP_MODE, 0});
        d.kv.push_back({P_DSP_1, 70});
        d.kv.push_back({P_DSP_2, 78});
        d.kv.push_back({P_DSP_3, 84});
        d.kv.push_back({P_DSP_4, 70});
        d.kv.push_back({P_DSP_FILTER, -14});
        d.kv.push_back({P_DSP_MIX, 44});
        d.kv.push_back({P_PHYS_ON, 1});
        d.kv.push_back({P_PHYS_SPEED, 18});
        ball(d.kv, 0, 3, 14, 20, 28);              /* tilt 1 */
        ball(d.kv, 1, 9, 14, 26, 18);              /* tilt 2 */
        d.kv.push_back({P_VEL, 80});
        out.push_back(d);
    }

    /* PAD: the cycle envelopes breathing across the voices, two voices multiplied, the frequency-shifted FDN */
    {
        Def d{"SIG Perelman Drift", {}};
        static const int cents[6] = {-9, 5, -2, 11, 0, -12};
        voices(d.kv, 70, 48, 70, -6, 0, cents);
        d.kv.push_back({vp(1, VP_MULT), 1});
        d.kv.push_back({vp(4, VP_MULT), 1});
        d.kv.push_back({vp(4, VP_OCT), 1});
        d.kv.push_back({vp(2, VP_PART), 96});
        env(d.kv, 0, EM_CYCLE, 30, 80, 90, 52);
        env(d.kv, 1, EM_CYCLE, 22, 110, 100, 60);
        d.kv.push_back({P_DSP_ON, 1});
        d.kv.push_back({P_DSP_ALGO, AL_PERELMAN});
        d.kv.push_back({P_DSP_MODE, 2});
        d.kv.push_back({P_DSP_1, 96});
        d.kv.push_back({P_DSP_2, 90});
        d.kv.push_back({P_DSP_3, 72});
        d.kv.push_back({P_DSP_4, 36});
        d.kv.push_back({P_DSP_FILTER, -20});
        d.kv.push_back({P_DSP_MIX, 58});
        d.kv.push_back({P_PHYS_ON, 1});
        d.kv.push_back({P_PHYS_SPEED, 12});
        ball(d.kv, 0, 0, 22, 18, 30);              /* odd 1 */
        ball(d.kv, 1, 13, 22, 24, 20);             /* even 3 */
        ball(d.kv, 2, 26, 18, 14, 34);             /* partials 5 */
        d.kv.push_back({P_GLIDE, 14});
        out.push_back(d);
    }

    /* BASS: hollow odd-heavy low end, a bite of multiplication on one voice, the twin q all-passes for motion */
    {
        Def d{"SIG Fortran Bass", {}};
        static const int cents[6] = {0, -4, 3, -2, 5, -5};
        voices(d.kv, 104, 38, 62, 6, -1, cents);
        d.kv.push_back({vp(2, VP_MULT), 1});
        d.kv.push_back({vp(5, VP_MULT), 1});
        env(d.kv, 0, EM_ONESHOT, 0, 54, 70, 24);
        env(d.kv, 1, EM_ONESHOT, 0, 50, 64, 22);
        d.kv.push_back({P_DSP_ON, 1});
        d.kv.push_back({P_DSP_ALGO, AL_TWINQ});
        d.kv.push_back({P_DSP_MODE, 0});
        d.kv.push_back({P_DSP_1, 40});
        d.kv.push_back({P_DSP_2, 46});
        d.kv.push_back({P_DSP_3, 50});
        d.kv.push_back({P_DSP_4, 30});
        d.kv.push_back({P_DSP_FILTER, -10});
        d.kv.push_back({P_DSP_MIX, 26});
        d.kv.push_back({P_ASSIGN, AS_ROBIN});
        d.kv.push_back({P_LOC_B, 54});
        d.kv.push_back({P_LOC_C, 74});
        d.kv.push_back({P_GLIDE, 6});
        d.kv.push_back({P_VEL, 90});
        out.push_back(d);
    }
    return out;
}

const std::vector<Program> &all()
{
    static const std::vector<Program> v = [] {
        std::vector<Program> r;
        for (auto &d : defs())
            r.push_back(make(d));
        return r;
    }();
    return v;
}
} // namespace

const int NFACTORY = 4;
const Program *const FACTORY = all().data();
const int NLEGACY = 0;
const Program *const LEGACY = nullptr;
} // namespace f5
