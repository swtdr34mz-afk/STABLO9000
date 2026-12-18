/* every control: does it change the sound? Renders a rich patch, then the same with one parameter moved, and prints
 * the parameters whose move changed nothing (some only act in their context: listed apart). */
#include "../dsp/Engine.h"
#include "../dsp/Presets.h"
#include <cmath>
#include <cstdio>
#include <vector>
using namespace f5;
static const double SR = 48000.0;
static std::vector<float> run(const Program &p, int pid, int val)
{
    Engine e;
    e.prepare(SR);
    Program q = p;
    if (pid >= 0) q.p[pid] = (int16_t)val;
    e.setProgram(q);
    e.host(false, 0, 120, false);
    e.modWheel(0.6f);
    int n = (int)(1.0 * SR);
    std::vector<float> L((size_t)n * 2), R((size_t)n);
    const int notes[4] = {41, 48, 55, 64};
    int d = 0;
    for (int j = 0; j < 4; j++) {               /* (one after another: glide and the modes have something to do) */
        e.noteOn(notes[j], 0.6f + 0.1f * (float)j);
        for (int t = 0; t < (int)(0.06 * SR); t += 256, d += 256) e.render(L.data() + d, R.data() + d, 256);
    }
    for (; d < (int)(0.6 * SR); d += 256) e.render(L.data() + d, R.data() + d, 256);
    for (int j = 0; j < 4; j++) e.noteOff(notes[j]);
    for (; d < n; d += 256) { int k = std::min(256, n - d); e.render(L.data() + d, R.data() + d, k); }
    for (int i = 0; i < n; i++) L[(size_t)n + i] = R[i];
    return L;
}
int main()
{
    Program base = FACTORY[0];
    base.p[P_O1_VOL] = base.p[P_O2_VOL] = base.p[P_O3_VOL] = base.p[P_O4_VOL] = 70;
    base.p[P_O1_ON] = base.p[P_O2_ON] = base.p[P_O3_ON] = base.p[P_O4_ON] = 1;
    base.p[P_NOISE_ON] = 1; base.p[P_NOISE_VOL] = 30; base.p[P_EXT_ON] = 1; base.p[P_EXT_VOL] = 30;
    base.p[P_CUTOFF] = 520; base.p[P_EMPH] = 50; base.p[P_CONTOUR] = 60; base.p[P_MODE] = MD_POLY;
    base.p[P_DIST_ON] = 1; base.p[P_CHO_ON] = 1; base.p[P_CHO1] = 1; base.p[P_HALL_ON] = 1;
    base.p[P_MODMIX] = 64; base.p[P_GLIDE_ON] = 1; base.p[P_FE_SUS] = 50; base.p[P_AE_SUS] = 90; base.p[P_MODSRC_B] = 1; base.p[P_LFO_AMT] = 30; base.p[P_LFO2_AMT] = 30; base.p[P_OSC_MOD] = 1; base.p[P_FMOD] = 1;
    auto ref = run(base, -1, 0);
    int dead = 0;
    for (int i = 0; i < NPARAM; i++) {
        const ParamDef &d = PARAMS[i];
        int cur = base.p[i];
        int v = cur != d.hi ? d.hi : d.lo;
        if (d.hi - d.lo > 4 && std::abs(v - cur) < (d.hi - d.lo) / 3) v = cur > (d.lo + d.hi) / 2 ? d.lo : d.hi;
        auto o = run(base, i, v);
        double s = 0, r = 0;
        for (size_t k = 0; k < o.size(); k++) { double x = o[k] - ref[k]; s += x * x; r += (double)ref[k] * ref[k]; }
        double rel = std::sqrt(s / std::max(1e-12, r));
        if (rel < 1e-4) { std::printf("NO EFFECT  %-14s %-22s %d -> %d\n", d.id, d.name, cur, v); dead++; }
    }
    std::printf("%d parameters without an effect in this patch\n", dead);
}
