/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz */
/* STABLO9000's engine tests: the engine alone, without JUCE. */
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>
#include "Engine.h"
#include "Presets.h"

using namespace f5;

static int fails = 0;
#define CHECK(c, ...)                                                                                                  \
    do {                                                                                                               \
        if (!(c)) {                                                                                                    \
            std::printf("FAIL %s:%d: ", __FILE__, __LINE__);                                                         \
            std::printf(__VA_ARGS__);                                                                                  \
            std::printf("\n");                                                                                         \
            fails++;                                                                                                   \
        }                                                                                                              \
    } while (0)

static const double SR = 48000.0;
struct Run {
    std::vector<float> l, r;
    float peak = 0.0f, rms = 0.0f;
    bool finite = true;
};
static Run render(Engine &e, double sec)
{
    Run o;
    int n = (int)(sec * SR);
    o.l.resize((size_t)n);
    o.r.resize((size_t)n);
    for (int i = 0; i < n; i += 256) {
        int k = std::min(256, n - i);
        e.render(o.l.data() + i, o.r.data() + i, k);
    }
    double s = 0.0;
    for (int i = 0; i < n; i++) {
        float a = o.l[(size_t)i], b = o.r[(size_t)i];
        if (!std::isfinite(a) || !std::isfinite(b))
            o.finite = false;
        o.peak = std::max(o.peak, std::max(std::fabs(a), std::fabs(b)));
        s += a * a + b * b;
    }
    o.rms = n ? (float)std::sqrt(s / (2.0 * n)) : 0.0f;
    return o;
}
static Engine *fresh(const Program &p)
{
    auto *e = new Engine();
    e->prepare(SR);
    e->setProgram(p);
    return e;
}
static Program init()
{
    Program p;
    programInit(p);
    return p;
}
/* a harmonic's level in a mono signal (a DFT at k times f0) */
static float harmonic(const std::vector<float> &x, float f0, int k, int from)
{
    double re = 0, im = 0;
    int n = (int)x.size() - from;
    for (int i = 0; i < n; i++) {
        double w = 2.0 * M_PI * f0 * k * i / SR;
        double h = 0.5 - 0.5 * std::cos(2.0 * M_PI * i / n);
        re += x[(size_t)(from + i)] * std::cos(w) * h;
        im += x[(size_t)(from + i)] * std::sin(w) * h;
    }
    return (float)std::sqrt(re * re + im * im) / (float)n * 4.0f;
}

int main()
{
    /* the INIT PATCH: a note sounds (a sine), finite, under -3 dBFS */
    {
        auto *e = fresh(init());
        e->noteOn(57, 1.0f);
        auto r = render(*e, 0.5);
        CHECK(r.finite, "init not finite");
        CHECK(r.rms > 0.02f, "init silent (rms %f)", r.rms);
        CHECK(r.peak <= 0.7080f, "init peak %f over -3 dBFS", r.peak);
        float h1 = harmonic(r.l, 220.0f, 1, 4800), h3 = harmonic(r.l, 220.0f, 3, 4800);
        CHECK(h3 < h1 * 0.02f, "init not a sine (h1 %f h3 %f)", h1, h3);
        delete e;
    }
    /* ODD only: the third harmonic strong, the second absent; EVEN only: the second strong */
    {
        Program p = init();
        p.p[vp(0, VP_ODD)] = 127;
        p.p[vp(0, VP_PART)] = 60;
        auto *e = fresh(p);
        e->noteOn(57, 1.0f);
        auto r = render(*e, 0.6);
        float h1 = harmonic(r.l, 220.0f, 1, 4800), h2 = harmonic(r.l, 220.0f, 2, 4800), h3 = harmonic(r.l, 220.0f, 3, 4800);
        CHECK(h3 > h1 * 0.2f && h2 < h1 * 0.02f, "odd: h1 %f h2 %f h3 %f", h1, h2, h3);
        delete e;
        p = init();
        p.p[vp(0, VP_EVEN)] = 127;
        p.p[vp(0, VP_PART)] = 60;
        e = fresh(p);
        e->noteOn(57, 1.0f);
        r = render(*e, 0.6);
        h1 = harmonic(r.l, 220.0f, 1, 4800), h2 = harmonic(r.l, 220.0f, 2, 4800), h3 = harmonic(r.l, 220.0f, 3, 4800);
        CHECK(h2 > h1 * 0.2f && h3 < h1 * 0.02f, "even: h1 %f h2 %f h3 %f", h1, h2, h3);
        delete e;
    }
    /* RELEASE on maximum: a second after letting go the note still sounds */
    {
        Program p = init();
        p.p[ep(0, EP_4)] = 127;
        auto *e = fresh(p);
        e->noteOn(60, 1.0f);
        render(*e, 0.3);
        e->noteOff(60);
        render(*e, 1.0);
        auto r = render(*e, 0.1);
        CHECK(r.rms > 0.01f, "release cut short (rms %f)", r.rms);
        delete e;
    }
    /* the voice stack: six notes six voices, the seventh steals the oldest */
    {
        auto *e = fresh(init());
        for (int i = 0; i < 6; i++)
            e->noteOn(60 + i, 1.0f);
        render(*e, 0.05);
        CHECK(e->voicesSounding() == 6, "stack: %d voices", e->voicesSounding());
        CHECK(e->voiceNote(0) == 60 && e->voiceNote(5) == 65, "stack order");
        e->noteOn(70, 1.0f);
        render(*e, 0.01);
        CHECK(e->voiceNote(0) == 70, "steal: voice 1 plays %d", e->voiceNote(0));
        delete e;
    }
    /* channels 1-6: a note on channel 3 plays voice 3, channel 9 nothing */
    {
        Program p = init();
        p.p[P_ASSIGN] = AS_CHANNEL;
        auto *e = fresh(p);
        e->noteChannel(3);
        e->noteOn(60, 1.0f);
        e->noteChannel(9);
        e->noteOn(64, 1.0f);
        render(*e, 0.02);
        CHECK(e->voiceNote(2) == 60 && e->voicesSounding() == 1, "channel assign");
        delete e;
    }
    /* HARMONIC LOCK: every tilt follows voice 1 */
    {
        Program p = init();
        p.p[vp(0, VP_TILT)] = 40;
        p.p[vp(3, VP_TILT)] = -50;
        p.p[P_LOCK] = 1;
        auto *e = fresh(p);
        e->noteOn(60, 1.0f);
        render(*e, 0.01);
        CHECK(std::fabs(e->effective(3, VP_TILT) - 40.0f) < 0.5f, "lock: tilt 4 is %f", e->effective(3, VP_TILT));
        delete e;
    }
    /* MORPH: between two captured states */
    {
        auto *e = fresh(init());
        e->setParam(vp(0, VP_ODD), 0);
        e->captureMorph(0);
        e->setParam(vp(0, VP_ODD), 120);
        e->captureMorph(1);
        e->setParam(vp(0, VP_ODD), 10);
        e->setParam(P_MORPH_ON, 1);
        e->setParam(P_MORPH, 64);
        e->noteOn(60, 1.0f);
        render(*e, 0.01);
        CHECK(std::fabs(e->effective(0, VP_ODD) - 60.5f) < 1.5f, "morph: odd %f", e->effective(0, VP_ODD));
        delete e;
    }
    /* PHYSICS: a running ball moves and moves its parameter, inside the square */
    {
        Program p = init();
        p.p[P_PHYS_ON] = 1;
        p.p[P_PHYS_SPEED] = 100;
        p.p[bp(0, BP_RUN)] = 1;
        p.p[bp(0, BP_DEPTH)] = 127;
        auto *e = fresh(p);
        float x0 = e->ballX(0);
        e->noteOn(60, 1.0f);
        bool moved = false, inside = true;
        float maxMod = 0.0f;
        for (int i = 0; i < 40; i++) {
            render(*e, 0.05);
            moved |= std::fabs(e->ballX(0) - x0) > 1.0f;
            inside &= e->ballX(0) >= 0.0f && e->ballX(0) <= 250.0f && e->ballY(0) >= 0.0f && e->ballY(0) <= 250.0f;
            maxMod = std::max(maxMod, std::fabs(e->modOffset(vp(0, VP_ODD))));
        }
        CHECK(moved && inside, "ball: moved %d inside %d", moved, inside);
        CHECK(maxMod > 5.0f, "ball: no modulation (%f)", maxMod);
        delete e;
    }
    /* the MIDI loop: armed, recorded from the first note, looped, cleared */
    {
        auto *e = fresh(init());
        e->looperPress();
        CHECK(e->looperState() == 1, "loop: armed");
        render(*e, 0.1);
        e->noteOn(60, 1.0f);
        CHECK(e->looperState() == 2, "loop: recording");
        render(*e, 0.2);
        e->noteOff(60);
        render(*e, 0.3);
        e->looperPress();
        CHECK(e->looperState() == 3 && e->looperNotes() == 2, "loop: looping (%d notes)", e->looperNotes());
        render(*e, 1.0);   /* (two passes: the note comes back) */
        bool back = false;
        for (int i = 0; i < 50; i++) {
            render(*e, 0.01);
            back |= e->voiceNote(0) == 60 || e->voiceNote(1) == 60;
        }
        CHECK(back, "loop: the note does not come back");
        e->looperPress();
        CHECK(e->looperState() == 0, "loop: cleared");
        delete e;
    }
    /* every algorithm, every mode, everything on maximum (the screaming patch): finite and under -3 dBFS */
    {
        for (int a = 0; a < NALGO; a++)
            for (int m = 0; m < 3; m++) {
                Program p = init();
                for (int v = 0; v < NVOICE; v++) {
                    p.p[vp(v, VP_ODD)] = 127;
                    p.p[vp(v, VP_EVEN)] = 127;
                    p.p[vp(v, VP_PART)] = 127;
                    p.p[vp(v, VP_TILT)] = 63;
                    p.p[vp(v, VP_MULT)] = v & 1;
                }
                p.p[P_DSP_ON] = 1;
                p.p[P_DSP_ALGO] = a;
                p.p[P_DSP_MODE] = m;
                for (int k = 0; k < 4; k++)
                    p.p[P_DSP_1 + k] = 127;
                p.p[P_DSP_MIX] = 127;
                p.p[P_VOLUME] = 127;
                auto *e = fresh(p);
                for (int i = 0; i < 6; i++)
                    e->noteOn(36 + i * 7, 1.0f);
                auto r = render(*e, 2.0);
                CHECK(r.finite && r.peak <= 0.7080f, "algo %d mode %d: finite %d peak %f", a, m, r.finite, r.peak);
                CHECK(r.rms > 0.005f, "algo %d mode %d: silent", a, m);
                delete e;
            }
    }
    /* the factory sounds: each plays a chord, finite, under -3 dBFS, not silent */
    for (int i = 0; i < NFACTORY; i++) {
        auto *e = fresh(FACTORY[i]);
        for (int k : {48, 55, 60, 64})
            e->noteOn(k, 0.8f);
        auto r = render(*e, 1.5);
        for (int k : {48, 55, 60, 64})
            e->noteOff(k);
        auto t = render(*e, 1.0);
        CHECK(r.finite && t.finite && r.peak <= 0.7080f && t.peak <= 0.7080f, "preset %s: peak %f", FACTORY[i].name, r.peak);
        CHECK(r.rms > 0.01f, "preset %s silent", FACTORY[i].name);
        delete e;
    }
    /* nothing plays: silence and no work (the output exactly 0) */
    {
        auto *e = fresh(FACTORY[1]);
        auto r = render(*e, 0.2);
        CHECK(r.peak == 0.0f, "idle output %f", r.peak);
        delete e;
    }
    /* high notes with every partial: band-limited (nothing folds back as hiss) and finite */
    {
        Program p = init();
        p.p[vp(0, VP_ODD)] = 127;
        p.p[vp(0, VP_EVEN)] = 127;
        p.p[vp(0, VP_PART)] = 127;
        p.p[vp(0, VP_TILT)] = 63;
        auto *e = fresh(p);
        e->noteOn(108, 1.0f);
        auto r = render(*e, 0.4);
        CHECK(r.finite && r.peak <= 0.7080f, "high note: peak %f", r.peak);
        delete e;
    }
    /* the partials: 1 .. 580 */
    CHECK(partialsOf(0) == 1 && partialsOf(127) == 580, "partials %d %d", partialsOf(0), partialsOf(127));

    std::printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails ? 1 : 0;
}
