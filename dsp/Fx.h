/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz */
/* The DSP core of STABLO9000: nine stereo algorithms in the spirit of the Programma 900's (a regenerating delay, two
 * 16-stage phasers, two FDN reverbs - one with a frequency shifter in its loop -, a through-zero flanger, a granular
 * cloud, a buffer scanner and a self-modulating all-pass scan), each with three modes, four parameters, a FILTER on
 * the wet signal (left: lowpass, right: highpass) and MIX. Everything allocated in prepare(), nothing in process(). */
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace f5
{
namespace fx
{
constexpr float TAU = 6.28318530718f;

inline float clamp01(float x) { return x < 0.0f ? 0.0f : x > 1.0f ? 1.0f : x; }
inline float softClip(float x) { return x / (1.0f + std::fabs(x) * 0.6f); }
inline uint32_t rnd(uint32_t &s)
{
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    return s;
}
inline float rndf(uint32_t &s) { return (float)(rnd(s) >> 8) * (1.0f / 16777216.0f); }   /* 0..1 */

/* a delay line with a fractional read (linear) */
struct Line {
    std::vector<float> b;
    int w = 0, mask = 0;
    void alloc(int n)
    {
        int s = 1;
        while (s < n + 4)
            s <<= 1;
        b.assign((size_t)s, 0.0f);
        mask = s - 1;
        w = 0;
    }
    void clear() { std::fill(b.begin(), b.end(), 0.0f); }
    void push(float x)
    {
        b[(size_t)w] = x;
        w = (w + 1) & mask;
    }
    float at(float d) const   /* d samples back (>= 1) */
    {
        float p = (float)w - d;
        while (p < 0.0f)
            p += (float)(mask + 1);
        int i = (int)p;
        float f = p - (float)i;
        float a = b[(size_t)(i & mask)], c = b[(size_t)((i + 1) & mask)];
        return a + (c - a) * f;
    }
    int size() const { return mask + 1; }
};

/* a first-order all-pass (the phasers' stage) */
struct Ap1 {
    float z = 0.0f;
    float run(float x, float a)
    {
        float y = a * x + z;
        z = x - a * y;
        return y;
    }
};

/* a Schroeder all-pass on a delay line */
struct ApLine {
    Line l;
    float run(float x, float d, float g)
    {
        float v = l.at(d);
        float in = x + g * v;
        l.push(in);
        return v - g * in;
    }
};

/* an 8-line feedback delay network, Hadamard mixed (the reverbs) */
struct Fdn8 {
    Line line[8];
    float lp[8] = {}, len[8] = {};
    void alloc(int maxLen)
    {
        for (auto &l : line)
            l.alloc(maxLen);
    }
    void clear()
    {
        for (auto &l : line)
            l.clear();
        std::memset(lp, 0, sizeof lp);
    }
    /* in: the eight inputs; out: the eight line outputs (before the feedback), g the feedback, damp the loop lowpass */
    template <class Shift>
    void run(const float *in, float *out, float g, float damp, Shift &&shift)
    {
        float o[8];
        for (int i = 0; i < 8; i++) {
            float v = line[i].at(len[i]);
            lp[i] += (v - lp[i]) * damp;
            o[i] = lp[i];
            out[i] = v;
        }
        shift(o);
        /* Hadamard 8 (normalised) */
        float a[8];
        for (int i = 0; i < 8; i += 2) {
            a[i] = o[i] + o[i + 1];
            a[i + 1] = o[i] - o[i + 1];
        }
        for (int i = 0; i < 8; i += 4)
            for (int k = 0; k < 2; k++) {
                float x = a[i + k], y = a[i + k + 2];
                a[i + k] = x + y;
                a[i + k + 2] = x - y;
            }
        for (int k = 0; k < 4; k++) {
            float x = a[k], y = a[k + 4];
            a[k] = x + y;
            a[k + 4] = x - y;
        }
        const float n = 0.35355339f;
        for (int i = 0; i < 8; i++)
            line[i].push(softClip(in[i] + a[i] * n * g));
    }
};

/* a Hilbert pair (Olli Niemitalo's all-pass coefficients): I and Q, 90 degrees apart */
struct Hilbert {
    float xa[4][2] = {}, ya[4][2] = {}, xb[4][2] = {}, yb[4][2] = {}, dly = 0.0f;
    static float stage(float x, float a, float *xs, float *ys)
    {
        float y = a * (x + ys[1]) - xs[1];
        xs[1] = xs[0];
        xs[0] = x;
        ys[1] = ys[0];
        ys[0] = y;
        return y;
    }
    void run(float x, float &i, float &q)
    {
        static const float A[4] = {0.6923878f, 0.9360654322959f, 0.9882295226860f, 0.9987488452737f};
        static const float Bc[4] = {0.4021921162426f, 0.8561710882420f, 0.9722909545651f, 0.9952884791278f};
        float a = x, b = x;
        for (int k = 0; k < 4; k++) {
            a = stage(a, A[k] * A[k], xa[k], ya[k]);
            b = stage(b, Bc[k] * Bc[k], xb[k], yb[k]);
        }
        i = a;
        q = dly;
        dly = b;
    }
    void clear() { *this = Hilbert(); }
};

/* a state-variable filter (the wet FILTER) */
struct Svf {
    float ic1 = 0.0f, ic2 = 0.0f;
    float run(float x, float g, float k, int hp)
    {
        float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
        float v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        return hp ? x - k * v1 - v2 : v2;
    }
};

class Core
{
public:
    void prepare(float sampleRate)
    {
        sr = sampleRate;
        dl[0].alloc((int)(4.1f * sr));
        dl[1].alloc((int)(4.1f * sr));
        fdn.alloc((int)(0.5f * sr));
        for (auto &a : diff)
            a.l.alloc((int)(0.25f * sr));
        for (int c = 0; c < 2; c++) {
            gbuf[c].alloc((int)(4.5f * sr));
            fl[c].alloc((int)(0.05f * sr));
            for (auto &a : tq[c])
                a.l.alloc((int)(0.12f * sr));
        }
        reset();
    }
    void reset()
    {
        dl[0].clear();
        dl[1].clear();
        fdn.clear();
        for (auto &a : diff)
            a.l.clear();
        for (int c = 0; c < 2; c++) {
            gbuf[c].clear();
            fl[c].clear();
            for (auto &a : tq[c])
                a.l.clear();
            for (auto &s : ph[c])
                s = Ap1();
            hil[c].clear();
            svf[c] = Svf();
            dlLp[c] = fbLast[c] = flFb[c] = tqLast[c] = 0.0f;
        }
        std::memset(grain, 0, sizeof grain);
        lfo = lfo2 = shiftPh = scanPos = 0.0f;
        drift = driftT = 0.0f;
        spawnAcc = 0.0f;
        scanDir = 1.0f;
    }

    int algo = 0, mode = 0;
    float p[4] = {0.5f, 0.5f, 0.5f, 0.5f}, filter = 0.0f, mix = 0.3f;

    /* the wet signal of one stereo sample (the dry stays outside) */
    void run(float inL, float inR, float &outL, float &outR)
    {
        float wl = 0.0f, wr = 0.0f;
        switch (algo) {
        case 0: dorcrinx(inL, inR, wl, wr); break;
        case 1: tulips(inL, inR, wl, wr, false); break;
        case 2: loraxagon(inL, inR, wl, wr, false); break;
        case 3: loraxagon(inL, inR, wl, wr, true); break;
        case 4: gorbachev(inL, inR, wl, wr); break;
        case 5: vector(inL, inR, wl, wr); break;
        case 6: pentagon(inL, inR, wl, wr); break;
        case 7: ut88(inL, inR, wl, wr); break;
        default: twinq(inL, inR, wl, wr); break;
        }
        /* FILTER: left of the centre a lowpass closing to ~200 Hz, right a highpass opening to ~4 kHz */
        if (std::fabs(filter) > 0.02f) {
            int hp = filter > 0.0f;
            float f = hp ? 20.0f * std::pow(200.0f, filter) : 20000.0f * std::pow(0.01f, -filter);
            float g = std::tan(3.14159265f * std::min(f, 0.45f * sr) / sr);
            wl = svf[0].run(wl, g, 1.2f, hp);
            wr = svf[1].run(wr, g, 1.2f, hp);
        }
        outL = wl;
        outR = wr;
    }

private:
    float sr = 48000.0f;
    uint32_t seed = 0x9e3779b9u;
    float lfo = 0.0f, lfo2 = 0.0f, drift = 0.0f, driftT = 0.0f;

    /* 1 dorcrinx time: a regenerating stereo delay (up to 4 s) - CLEAN, FLANGE (the time swept), SMEAR (the time
     * wandering: the repeats bend in pitch) */
    Line dl[2];
    float dlLp[2] = {}, fbLast[2] = {};
    void dorcrinx(float l, float r, float &ol, float &or_)
    {
        float tl = (0.01f + p[0] * p[0] * 3.99f) * sr, tr = (0.01f + p[1] * p[1] * 3.99f) * sr;
        float fb = p[2] * 1.02f, cx = p[3];
        lfo += 0.31f / sr;
        if (lfo > 1.0f)
            lfo -= 1.0f;
        float mL = 0.0f, mR = 0.0f;
        if (mode == 1) {
            float s = std::sin(TAU * lfo);
            mL = s * cx * 0.006f * sr;
            mR = -s * cx * 0.006f * sr;
        } else if (mode == 2) {
            if ((driftT -= 1.0f) <= 0.0f) {
                driftT = 0.05f * sr;
                drift = rndf(seed) * 2.0f - 1.0f;
            }
            lfo2 += (drift - lfo2) * (2.0f / sr);
            mL = lfo2 * cx * 0.25f * tl;
            mR = -lfo2 * cx * 0.25f * tr;
        }
        float yl = dl[0].at(std::max(2.0f, tl + mL)), yr = dl[1].at(std::max(2.0f, tr + mR));
        float damp = mode == 0 ? 0.35f + 0.6f * (1.0f - cx) : 0.6f;
        dlLp[0] += (yl - dlLp[0]) * damp;
        dlLp[1] += (yr - dlLp[1]) * damp;
        /* a little cross feed: the repeats wander across */
        dl[0].push(softClip(l + (dlLp[0] * 0.85f + dlLp[1] * 0.15f) * fb));
        dl[1].push(softClip(r + (dlLp[1] * 0.85f + dlLp[0] * 0.15f) * fb));
        ol = yl;
        or_ = yr;
    }

    /* 2 silver tulips: a 16-stage phaser (5 gorbachev gas: the same with a nested all-pass reverb after it) */
    Ap1 ph[2][16];
    void tulips(float l, float r, float &ol, float &or_, bool gas)
    {
        float rate = 0.02f * std::pow(400.0f, gas ? p[0] : p[0]);
        lfo += rate / sr;
        if (lfo > 1.0f)
            lfo -= 1.0f;
        float depth = gas ? 0.7f : p[3];
        float spread = gas ? p[1] * 0.6f : p[1];
        float res = p[2] * 0.85f;
        float pol = mode == 1 ? -1.0f : 1.0f;
        for (int c = 0; c < 2; c++) {
            float s = 0.5f + 0.5f * std::sin(TAU * (lfo + c * 0.25f));
            float fc = 120.0f * std::pow(50.0f, 0.15f + depth * 0.85f * s);
            float x = (c ? r : l) + fbLast[c] * res * pol;
            float y = x;
            for (int i = 0; i < 16; i++) {
                float f = fc * (1.0f + spread * ((float)i / 15.0f - 0.5f) * 1.6f);
                float t = std::tan(3.14159265f * std::min(f, 0.45f * sr) / sr);
                y = ph[c][i].run(y, (t - 1.0f) / (t + 1.0f));
            }
            fbLast[c] = softClip(y);
            float in = c ? r : l;
            float w = mode == 2 ? (y - in) * 0.7f : (in + y) * 0.5f;
            (c ? or_ : ol) = w;
        }
    }

    /* 3 loraxagon space / 4 perelman pearls: the FDN reverb (perelman with a frequency shifter in the loop) */
    Fdn8 fdn;
    ApLine diff[8];
    Hilbert hil[2];
    float shiftPh = 0.0f;
    void loraxagon(float l, float r, float &ol, float &or_, bool pearls)
    {
        static const float base[8] = {29.7f, 37.1f, 41.1f, 43.7f, 31.3f, 35.9f, 39.7f, 47.3f};   /* ms */
        float sizeL = pearls ? p[1] : p[0], sizeR = pearls ? p[1] : p[1];
        float big = (!pearls && mode == 1) ? 1.8f : 1.0f;
        for (int i = 0; i < 8; i++) {
            float s = i < 4 ? sizeL : sizeR;
            fdn.len[i] = std::min(base[i] * (0.35f + 2.2f * s) * big * 0.001f * sr, (float)fdn.line[i].size() - 4.0f);
        }
        float decay = pearls ? p[0] : p[2];
        float g = 0.55f + 0.43f * std::sqrt(decay);
        float damp = pearls ? 0.55f : 0.08f + 0.9f * (1.0f - p[3]);
        /* the input: in "reverse" through a backwards-read buffer (the tails swell in) */
        if (!pearls && mode == 2) {
            float T = 0.45f * sr;
            scanPos += 1.0f;
            if (scanPos >= T)
                scanPos -= T;
            gbuf[0].push(l);
            gbuf[1].push(r);
            float back = 2.0f * scanPos + 2.0f;            /* reading backwards across the chunk */
            float w = std::sin(3.14159265f * scanPos / T);
            l = gbuf[0].at(back) * w;
            r = gbuf[1].at(back) * w;
        }
        float in[8], out[8];
        float dl0 = diffuse(l, 0), dr0 = diffuse(r, 2);
        for (int i = 0; i < 8; i++)
            in[i] = (i & 1 ? dr0 : dl0) * 0.5f;
        float shiftHz = 0.0f;
        if (pearls) {
            shiftHz = (p[2] - 0.5f) * 2.0f;
            shiftHz = shiftHz * std::fabs(shiftHz) * 60.0f;   /* +-60 Hz, fine around the centre */
            shiftPh += shiftHz / sr;
            shiftPh -= std::floor(shiftPh);
        }
        float smix = p[3];
        int md = mode;
        fdn.run(in, out, g, damp, [&](float *o) {
            if (!pearls)
                return;
            float c = std::cos(TAU * shiftPh), s = std::sin(TAU * shiftPh);
            for (int k = 0; k < 2; k++) {
                float iq, qq;
                hil[k].run(o[k], iq, qq);
                float dir = md == 0 ? 1.0f : md == 1 ? -1.0f : (k ? -1.0f : 1.0f);
                float sh = iq * c - dir * qq * s;
                o[k] = o[k] + (sh - o[k]) * smix;
            }
        });
        float L = out[0] + out[2] - out[4] * 0.3f + out[6];
        float R = out[1] + out[3] - out[5] * 0.3f + out[7];
        if (!pearls && mode == 0) {   /* wide */
            float m = (L + R) * 0.5f, s = (L - R) * 0.5f;
            L = m + s * 1.6f;
            R = m - s * 1.6f;
        }
        ol = L * 0.45f;
        or_ = R * 0.45f;
    }
    float diffuse(float x, int k)
    {
        static const float d[4] = {4.7f, 3.6f, 12.7f, 9.3f};
        x = diff[k].run(x, d[k] * 0.001f * sr, 0.6f);
        return diff[k + 1].run(x, d[k + 1] * 0.001f * sr, 0.6f);
    }

    /* 5 gorbachev gas: the phaser, then seven nested all-pass stages as a small reverb (MODE: their sizes) */
    void gorbachev(float l, float r, float &ol, float &or_)
    {
        float pl, pr;
        tulips(l, r, pl, pr, true);
        static const float sz[3] = {0.5f, 1.0f, 1.8f};
        static const float d[7] = {7.3f, 11.9f, 17.3f, 23.9f, 31.1f, 41.3f, 53.9f};
        float g = 0.5f + 0.25f * p[1];
        float m = (pl + pr) * 0.5f, s = (pl - pr) * 0.5f;
        float x = m;
        for (int i = 0; i < 7 && i + 1 < 8; i++)
            x = diff[4 + (i % 4)].run(x, std::min(d[i] * sz[mode] * 0.001f * sr, 0.24f * sr), g);
        float rv = p[3];
        ol = (m + s) * (1.0f - rv) + x * rv * 0.9f;
        or_ = (m - s) * (1.0f - rv) - x * rv * 0.9f;
    }

    /* 6 vector 06-c: a through-zero flanger (two taps: the swept one against a fixed one) */
    Line fl[2];
    float flFb[2] = {};
    void vector(float l, float r, float &ol, float &or_)
    {
        float rate = 0.02f * std::pow(250.0f, p[0]);
        lfo += rate / sr;
        if (lfo > 1.0f)
            lfo -= 1.0f;
        if ((driftT -= 1.0f) <= 0.0f) {
            driftT = 0.2f * sr;
            drift = rndf(seed) * 2.0f - 1.0f;
        }
        lfo2 += (drift - lfo2) * (1.0f / sr);
        float ref = 0.005f * sr;
        for (int c = 0; c < 2; c++) {
            float ph = lfo + (float)c * 0.25f * p[3] + lfo2 * p[3] * 0.1f;
            float tri = 1.0f - 4.0f * std::fabs(ph - std::floor(ph) - 0.5f);   /* -1..1 */
            float d = ref + tri * p[1] * 0.0048f * sr;
            float in = c ? r : l;
            float tap = fl[c].at(std::max(1.0f, d)), fix = fl[c].at(ref);
            fl[c].push(softClip(in + flFb[c] * p[2] * (mode == 1 ? -0.9f : 0.9f)));
            flFb[c] = tap;
            float y = mode == 2 ? (tap - fix) : mode == 1 ? (fix - tap) * 0.5f + fix * 0.5f : (fix + tap) * 0.5f;
            (c ? or_ : ol) = y;
        }
    }

    /* 7 pentagon2100: a granular cloud from the last 4 s; 8 ut-88 fortran reads the same buffer */
    Line gbuf[2];
    struct Grain {
        float pos, inc, len, t, panL, panR;
        bool on;
    };
    Grain grain[32];
    float spawnAcc = 0.0f, scanPos = 0.0f, scanDir = 1.0f;
    void pentagon(float l, float r, float &ol, float &or_)
    {
        gbuf[0].push(l);
        gbuf[1].push(r);
        float density = 2.0f * std::pow(30.0f, p[0]);                 /* 2 .. 60 grains a second */
        float len = (0.02f + 0.48f * p[1] * p[1]) * sr;
        float semis = (p[2] - 0.5f) * 24.0f;
        float back = (0.05f + 3.6f * p[3]) * sr;
        spawnAcc += density / sr;
        if (spawnAcc >= 1.0f) {
            spawnAcc -= 1.0f;
            for (auto &g : grain)
                if (!g.on) {
                    float st = semis;
                    float dir = mode == 1 ? -1.0f : 1.0f;
                    if (mode == 2) {
                        st += (rndf(seed) - 0.5f) * 2.0f * 7.0f * (rndf(seed) < 0.5f ? 0.0f : 1.0f);
                        dir = rndf(seed) < 0.5f ? -1.0f : 1.0f;
                    }
                    g.inc = dir * std::pow(2.0f, st / 12.0f);
                    g.len = len;
                    g.t = 0.0f;
                    /* the read head starts far enough back to never pass the writer */
                    float spray = rndf(seed) * 0.1f * sr;
                    g.pos = back + spray + (g.inc > 1.0f ? (g.inc - 1.0f) * len : 0.0f) + 4.0f;
                    float pan = rndf(seed);
                    g.panL = std::sqrt(1.0f - pan);
                    g.panR = std::sqrt(pan);
                    g.on = true;
                    break;
                }
        }
        float sl = 0.0f, sr_ = 0.0f;
        int n = 0;
        for (auto &g : grain) {
            if (!g.on)
                continue;
            float w = std::sin(3.14159265f * g.t / g.len);
            w *= w;
            float d = std::max(2.0f, std::min(g.pos, (float)gbuf[0].size() - 8.0f));
            float m = (gbuf[0].at(d) + gbuf[1].at(d)) * 0.5f * w;
            sl += m * g.panL;
            sr_ += m * g.panR;
            g.pos += 1.0f - g.inc;            /* the writer moves on by one, the grain by inc */
            g.t += 1.0f;
            if (g.t >= g.len)
                g.on = false;
            n++;
        }
        float norm = 1.0f / std::sqrt(1.0f + density * (len / sr) * 0.5f);
        ol = sl * norm * 1.4f;
        or_ = sr_ * norm * 1.4f;
    }

    void ut88(float l, float r, float &ol, float &or_)
    {
        gbuf[0].push(l);
        gbuf[1].push(r);
        float win = (0.05f + 1.95f * p[1]) * sr;
        float rate = 0.05f * std::pow(80.0f, p[0]);
        float step = rate * win / sr;            /* across the window rate times a second */
        if (mode == 0) {
            scanPos += step;
            if (scanPos > win)
                scanPos -= win;
        } else if (mode == 1) {
            scanPos += step * scanDir;
            if (scanPos > win) {
                scanPos = win;
                scanDir = -1.0f;
            } else if (scanPos < 0.0f) {
                scanPos = 0.0f;
                scanDir = 1.0f;
            }
        } else {
            scanPos += step;
            if (scanPos > win || rndf(seed) < rate * 0.5f / sr)
                scanPos = rndf(seed) * win;
        }
        float d = 8.0f + win - scanPos;
        float w = 0.5f - 0.5f * std::cos(TAU * scanPos / std::max(win, 1.0f));
        float a = gbuf[0].at(d) * (0.3f + 0.7f * w), b = gbuf[1].at(d + 31.0f) * (0.3f + 0.7f * w);
        static const float base[8] = {23.1f, 29.3f, 31.7f, 37.9f, 41.3f, 43.1f, 47.9f, 53.3f};
        for (int i = 0; i < 8; i++)
            fdn.len[i] = base[i] * 0.001f * sr * 1.4f;
        float in[8], out[8];
        for (int i = 0; i < 8; i++)
            in[i] = (i & 1 ? b : a) * 0.5f;
        fdn.run(in, out, 0.5f + 0.48f * p[2], 0.45f, [](float *) {});
        float fm = p[3];
        ol = a * (1.0f - fm) + (out[0] + out[2] + out[4]) * 0.4f * fm;
        or_ = b * (1.0f - fm) + (out[1] + out[3] + out[5]) * 0.4f * fm;
    }

    /* 9 twin q conjecture: four all-passes whose delays are swept by an LFO and by their own output */
    ApLine tq[2][4];
    float tqLast[2] = {};
    void twinq(float l, float r, float &ol, float &or_)
    {
        float rate = 0.03f * std::pow(150.0f, p[3]);
        lfo += rate / sr;
        if (lfo > 1.0f)
            lfo -= 1.0f;
        float base = (1.0f + 29.0f * p[0] * p[0]) * 0.001f * sr;
        float self = mode == 0 ? 0.3f : mode == 1 ? 0.8f : 1.6f;
        static const float k[4] = {1.0f, 1.37f, 1.81f, 2.29f};
        for (int c = 0; c < 2; c++) {
            float in = (c ? r : l) + tqLast[c] * p[2] * 0.85f;
            float m = 0.5f * std::sin(TAU * (lfo + c * 0.31f)) + 0.5f * std::tanh(tqLast[c] * 3.0f * self);
            float y = in;
            for (int i = 0; i < 4; i++) {
                float d = base * k[i] * (1.0f + p[1] * 0.8f * m);
                y = tq[c][i].run(y, std::max(2.0f, std::min(d, 0.11f * sr)), 0.55f);
            }
            tqLast[c] = softClip(y);
            (c ? or_ : ol) = y * 0.8f;
        }
    }
    Svf svf[2];
};
} // namespace fx
} // namespace f5
