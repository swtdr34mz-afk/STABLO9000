/* the controls that only act in their context (mono, arp, bend, split, sequencer): each moved in its context */
#include "../dsp/Engine.h"
#include "../dsp/Presets.h"
#include <cmath>
#include <cstdio>
#include <functional>
#include <vector>
using namespace f5;
static const double SR = 48000.0;
static std::vector<float> run(const Program &p, std::function<void(Engine &)> pre, std::function<void(Engine &)> mid)
{
    Engine e; e.prepare(SR); e.setProgram(p); e.host(false, 0, 120, false);
    if (pre) pre(e);
    int n = (int)(1.2 * SR), d = 0;
    std::vector<float> L((size_t)n), R((size_t)n);
    const int notes[4] = {41, 48, 55, 64};
    for (int j = 0; j < 4; j++) { e.noteOn(notes[j], 0.8f); for (int t = 0; t < (int)(0.08 * SR); t += 256, d += 256) e.render(L.data() + d, R.data() + d, 256); }
    if (mid) mid(e);
    for (; d < (int)(1.0 * SR); d += 256) e.render(L.data() + d, R.data() + d, 256);
    for (int j = 0; j < 4; j++) e.noteOff(notes[j]);
    for (; d + 256 <= n; d += 256) e.render(L.data() + d, R.data() + d, 256);
    return L;
}
int main()
{
    Program b = FACTORY[0];
    b.p[P_O1_ON] = b.p[P_O2_ON] = b.p[P_O3_ON] = b.p[P_O4_ON] = 1;
    b.p[P_CUTOFF] = 600; b.p[P_AE_SUS] = 90;
    b.p[P_O1_VOL] = b.p[P_O2_VOL] = b.p[P_O3_VOL] = b.p[P_O4_VOL] = 70; b.p[P_MODE] = MD_POLY;
    struct T { const char *what; int pid, v; std::function<void(Program &)> setup; std::function<void(Engine &)> pre, mid; };
    auto mono = [](Program &p) { p.p[P_MODE] = MD_MONO; p.p[P_GLIDE_ON] = 1; p.p[P_GLIDE] = 40; };
    auto arp = [](Program &p) { p.p[P_ARP_ON] = 1; };
    std::vector<T> t = {
        {"MONO", P_GLIDE, 127, mono, nullptr, nullptr}, {"MONO", P_GLIDE_ON, 0, mono, nullptr, nullptr},
        {"ARP", P_BPM, 300, arp, nullptr, nullptr}, {"ARP", P_DIVIDE, 7, arp, nullptr, nullptr}, {"ARP", P_GATE, 100, arp, nullptr, nullptr},
        {"ARP", P_SWING, 100, arp, nullptr, nullptr}, {"ARP", P_ARP_MODE, 1, arp, nullptr, nullptr}, {"ARP", P_ARP_OCT, 4, arp, nullptr, nullptr},
        {"BEND", P_PB_RANGE, 12, nullptr, nullptr, [](Engine &e) { e.bend(1.0f); }},
        {"SPLIT", P_SPLIT_NOTE, 50, [](Program &p) { p.p[P_SPLIT_ON] = 1; }, nullptr, nullptr},
    };
    int bad = 0;
    for (auto &x : t) {
        Program p = b; if (x.setup) x.setup(p);
        auto r = run(p, x.pre, x.mid);
        Program q = p; q.p[x.pid] = (int16_t)x.v;
        auto o = run(q, x.pre, x.mid);
        double s = 0, rr = 0; for (size_t k = 0; k < o.size(); k++) { double dd = o[k] - r[k]; s += dd * dd; rr += (double)r[k] * r[k]; }
        double rel = std::sqrt(s / std::max(1e-12, rr));
        std::printf("%-6s %-16s %s (%.3f)\n", x.what, PARAMS[x.pid].name, rel > 1e-4 ? "ok" : "NO EFFECT", rel);
        bad += rel <= 1e-4;
    }
    {   /* the sequencer: PLAY by its command */
        auto pre = [](Engine &e) { for (int s = 0; s < 8; s++) e.seqToggleStep(s); };
        auto r = run(b, pre, nullptr);
        auto o = run(b, [&](Engine &e) { pre(e); e.seqPlay(true); }, nullptr);
        double s = 0, rr = 0; for (size_t k = 0; k < o.size(); k++) { double dd = o[k] - r[k]; s += dd * dd; rr += (double)r[k] * r[k]; }
        double rel = std::sqrt(s / std::max(1e-12, rr));
        std::printf("SEQ    PLAY (command)   %s (%.3f)\n", rel > 1e-4 ? "ok" : "NO EFFECT", rel);
        bad += rel <= 1e-4;
    }
    return bad;
}
