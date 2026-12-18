/* before a release: the noise (level, colour), the filter's emphasis (level, bass, self-oscillation), loud chords
   (peaks), and the engine's cost (idle and busy) */
#include "../dsp/Engine.h"
#include "../dsp/Presets.h"
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdio>
#include <vector>
using namespace f5;
static const double SR = 48000.0;
static Program base()
{
    Program p = FACTORY[0];
    p.p[P_AE_SUS] = PARAMS[P_AE_SUS].hi; p.p[P_AE_ATT] = PARAMS[P_AE_ATT].lo;
    return p;
}
static std::vector<float> play(const Program &p, std::vector<int> notes, double secs, float *peak = nullptr)
{
    Engine e; e.prepare(SR); e.setProgram(p); e.host(false, 0, 120, false);
    for (int n : notes) e.noteOn(n, 1.0f);
    int N = (int)(secs * SR); std::vector<float> L((size_t)N), R((size_t)N);
    for (int d = 0; d < N; d += 256) e.render(L.data() + d, R.data() + d, std::min(256, N - d));
    float pk = 0; for (int i = 0; i < N; i++) pk = std::max(pk, std::max(std::fabs(L[i]), std::fabs(R[i])));
    if (peak) *peak = pk;
    return L;
}
static double rms(const std::vector<float> &x, int from) { double s = 0; for (size_t i = from; i < x.size(); i++) s += x[i] * x[i]; return std::sqrt(s / (x.size() - from)); }
static double db(double v) { return 20 * std::log10(std::max(1e-9, v)); }
/* energy in a band by a simple DFT over a window (Goertzel over the band's bins, coarse) */
static double band(const std::vector<float> &x, int from, double f0, double f1)
{
    const int N = 16384; double e = 0;
    for (int k = (int)(f0 * N / SR); k <= (int)(f1 * N / SR); k++) {
        double w = 2 * M_PI * k / N, c = 2 * std::cos(w), s0 = 0, s1 = 0, s2 = 0;
        for (int i = 0; i < N; i++) { double h = 0.5 - 0.5 * std::cos(2 * M_PI * i / N); s0 = x[from + i] * h + c * s1 - s2; s2 = s1; s1 = s0; }
        e += s1 * s1 + s2 * s2 - c * s1 * s2;
    }
    return e;
}
int main()
{
    std::printf("== NOISE (oscillators off, filter open, noise at full)\n");
    for (int pink = 0; pink < 2; pink++) {
        Program p = base();
        p.p[P_O1_ON] = p.p[P_O2_ON] = p.p[P_O3_ON] = p.p[P_O4_ON] = 0; p.p[P_EXT_ON] = 0;
        p.p[P_NOISE_ON] = 1; p.p[P_NOISE_VOL] = PARAMS[P_NOISE_VOL].hi; p.p[P_NOISE_PINK] = pink;
        p.p[P_CUTOFF] = PARAMS[P_CUTOFF].hi; p.p[P_EMPH] = 0;
        float pk; auto x = play(p, {60}, 1.5, &pk);
        double lo = band(x, 24000, 200, 400), hi = band(x, 24000, 6400, 12800);
        double mean = 0; for (size_t i = 24000; i < x.size(); i++) mean += x[i]; mean /= (x.size() - 24000);
        std::printf("  %s: rms %.1f dBFS, peak %.1f dBFS, octave 6.4-12.8k vs 200-400: %+.1f dB (white ~+15, pink ~0), DC %.5f\n",
                    pink ? "PINK " : "WHITE", db(rms(x, 24000)), db(pk), 10 * std::log10(hi / lo), mean);
    }
    std::printf("== EMPHASIS (saw on C2, cutoff in the middle)\n");
    for (int em : {0, 25, 50, 75, 90, 100}) {
        Program p = base();
        p.p[P_O2_ON] = p.p[P_O3_ON] = p.p[P_O4_ON] = 0; p.p[P_O1_ON] = 1; p.p[P_O1_WAVE] = 3;
        p.p[P_CUTOFF] = (PARAMS[P_CUTOFF].lo + PARAMS[P_CUTOFF].hi) / 2;
        p.p[P_EMPH] = (int16_t)(PARAMS[P_EMPH].lo + (PARAMS[P_EMPH].hi - PARAMS[P_EMPH].lo) * em / 100);
        float pk; auto x = play(p, {36}, 1.0, &pk);
        std::printf("  emphasis %3d%%: rms %.1f dBFS, peak %.1f, bass 50-150 Hz %.1f dB\n", em, db(rms(x, 12000)), db(pk), 10 * std::log10(band(x, 12000, 50, 150) + 1e-20));
    }
    {
        Program p = base();
        p.p[P_O1_ON] = p.p[P_O2_ON] = p.p[P_O3_ON] = p.p[P_O4_ON] = 0; p.p[P_NOISE_ON] = 0; p.p[P_EXT_ON] = 0;
        p.p[P_EMPH] = PARAMS[P_EMPH].hi;
        for (int cut : {PARAMS[P_CUTOFF].lo + (PARAMS[P_CUTOFF].hi - PARAMS[P_CUTOFF].lo) / 3, (PARAMS[P_CUTOFF].lo + PARAMS[P_CUTOFF].hi) / 2, PARAMS[P_CUTOFF].hi}) {
            p.p[P_CUTOFF] = (int16_t)cut; float pk; auto x = play(p, {60}, 1.5, &pk);
            int zc = 0; for (size_t i = 24001; i < x.size(); i++) zc += (x[i - 1] < 0) != (x[i] < 0);
            bool fin = true; for (float v : x) fin &= std::isfinite(v);
            std::printf("  self-oscillation, cutoff %d: rms %.1f dBFS, peak %.1f, ~%.0f Hz, finite %s\n", cut, db(rms(x, 24000)), db(pk), zc / 2.0 / ((x.size() - 24001) / SR), fin ? "yes" : "NO");
        }
    }
    std::printf("== LOUD CHORDS (everything up: four oscillators, noise, feedback, distortion, chorus, hall)\n");
    for (int v : {(int)VC_PARA4, (int)VC_POLY4, (int)VC_POLY8}) {
        Program p = base();
        p.p[P_MODE] = MD_POLY; p.p[P_VOICES] = (int16_t)v;
        p.p[P_O1_ON] = p.p[P_O2_ON] = p.p[P_O3_ON] = p.p[P_O4_ON] = 1;
        p.p[P_O1_VOL] = p.p[P_O2_VOL] = p.p[P_O3_VOL] = p.p[P_O4_VOL] = PARAMS[P_O1_VOL].hi;
        p.p[P_NOISE_ON] = 1; p.p[P_NOISE_VOL] = PARAMS[P_NOISE_VOL].hi; p.p[P_EXT_ON] = 1; p.p[P_EXT_VOL] = PARAMS[P_EXT_VOL].hi;
        p.p[P_CUTOFF] = PARAMS[P_CUTOFF].hi; p.p[P_EMPH] = PARAMS[P_EMPH].hi * 3 / 4;
        p.p[P_DIST_ON] = 1; p.p[P_CHO_ON] = 1; p.p[P_CHO1] = 1; p.p[P_CHO2] = 1; p.p[P_HALL_ON] = 1;
        std::vector<int> ch = {48, 52, 55, 59, 62, 64, 67, 71};
        if (v != VC_POLY8) ch.resize(4);
        float pk; auto x = play(p, ch, 2.0, &pk);
        Program q = base(); q.p[P_MODE] = MD_POLY; q.p[P_VOICES] = (int16_t)v; float pk1; auto y = play(q, ch, 2.0, &pk1);
        std::printf("  %-12s %zu notes: peak %.2f dBFS, rms %.1f dBFS   (the init patch: peak %.2f, rms %.1f)\n", PARAMS[P_VOICES].choice[v], ch.size(), db(pk), db(rms(x, 24000)), db(pk1), db(rms(y, 24000)));
    }
    std::printf("== COST (seconds of CPU per second of audio)\n");
    for (int v : {-1, (int)VC_PARA4, (int)VC_POLY8}) {
        Program p = base(); if (v >= 0) { p.p[P_MODE] = MD_POLY; p.p[P_VOICES] = (int16_t)v; p.p[P_CHO_ON] = 1; p.p[P_CHO1] = 1; p.p[P_HALL_ON] = 1; p.p[P_DIST_ON] = 1; }
        Engine e; e.prepare(SR); e.setProgram(p); e.host(false, 0, 120, false);
        if (v >= 0) for (int n : {48, 52, 55, 59, 62, 64, 67, 71}) e.noteOn(n, 0.8f);
        float L[256], R[256]; for (int i = 0; i < 400; i++) e.render(L, R, 256);
        auto t0 = std::chrono::steady_clock::now(); int N = (int)(10 * SR);
        for (int d = 0; d < N; d += 256) e.render(L, R, 256);
        double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        std::printf("  %-22s %.4f (%.2f %% of one core)\n", v < 0 ? "idle (nothing played)" : v == VC_PARA4 ? "PARA, 4 notes" : "POLY 8, 8 notes", s / 10, s * 10);
    }
}
