/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz */
/* The engine of STABLO9000: six harmonic voices. Each voice is one wave built from its spectrum (the fundamental, the
 * odd and the even harmonics, up to 580 partials, tilted) by an inverse FFT whenever the spectrum changes, and
 * crossfaded into the new one; MULTIPLICATION multiplies the odd wave with the even (four-quadrant, the voice's self
 * modulation). Two envelopes (voices 1-3 and 4-6), the three LOCATIONS, the spectral MORPH, HARMONIC LOCK, the voice
 * assign modes, the MIDI loop (3000 notes), PHYSICS (five balls moving parameters) and the DSP core (dsp/Fx.h). */
#pragma once
#include <atomic>
#include <cstdint>
#include <vector>
#include "Fx.h"
#include "Params.h"

namespace f5
{
constexpr int NOSC = NVOICE, CH = 32;
constexpr int TBL = 2048, TBLMASK = TBL - 1;
constexpr int LOOP_MAX = 3000;

/* the program as it sounds: a knob on its way (swtd::Glide) is between two steps. (Program's own p: whole numbers) */
struct Live : Program {
    float p[NPARAM];
    Live &operator=(const Program &o)
    {
        static_cast<Program &>(*this) = o;
        for (int i = 0; i < NPARAM; i++)
            p[i] = o.p[i];
        return *this;
    }
    void set(int i, float v)
    {
        p[i] = v;
        Program::p[i] = (int16_t)(v < 0.0f ? v - 0.5f : v + 0.5f);
    }
};

class Engine
{
public:
    Engine();
    void prepare(double sampleRate);
    void setProgram(const Program &p);
    const Program &program() const { return prog; }
    void setParam(int p, float v);
    void setQuality(int) {}
    void startWarmUp() {}
    void stopWarmUp() {}
    float warmUp() const { return 0.0f; }
    void setTune(int coarse, int fineCents) { tuneSemis = (float)coarse + (float)fineCents * 0.01f; }

    void noteOn(int note, float vel);
    void noteOff(int note);
    void setMpe(bool on) { mpe = on; }
    void noteChannel(int ch) { noteCh = ch >= 0 && ch <= 16 ? ch : 0; }
    void mpeBend(int ch, float v);
    void mpePressure(int ch, float v);
    void mpeSlide(int ch, float v);
    void sustain(bool on);
    void bend(float v) { bendV = v; }
    void modWheel(float v) { wheel = v; }
    void pressure(float v) { press = v; }
    void breath(float) {}
    void foot(float) {}
    void expression(float v) { expr = v; }
    void allOff();
    void panic();
    void host(bool playing, double ppq, double bpm, bool sync);
    void render(float *L, float *R, int n);

    /* the morph's two states (the voices' six sliders now) and the program's copy of them */
    void captureMorph(int which);
    /* the MIDI loop: one press arms (recording starts with the first note), the next loops, the third clears */
    void looperPress();
    int looperState() const { return loopState; }          /* 0 off, 1 armed, 2 recording, 3 looping */
    int looperNotes() const { return loopN; }

    /* HARMONIC DRAW: a voice's partial h (0 = the fundamental) to a level (0..255); the mode (0 off, 1 on: the drawing
     * starts from what the sliders make, 2: the drawing again from the sliders) */
    void drawSet(int v, int h, int level);
    void drawMode(int v, int op);
    /* GESTURE: a lane's command (G_*) and its state for the panel */
    enum GestOp { G_REC, G_PLAY, G_CLEAR, G_LEN, G_DEPTH, G_DEST };
    void gesture(int lane, int op, int val);
    int gestureState(int l) const;                         /* 0 empty, 1 armed, 2 recording, 3 playing, 4 stopped */
    float gesturePhase(int l) const { return l >= 0 && l < NGEST ? gPhase[l] : 0.0f; }
    /* BOUNCE: the hits a ball made (a counter, for the panel's flash) */
    int ballHits(int b) const { return b >= 0 && b < NBALL ? ball[b].hits : 0; }

    /* the template's sequencer calls (STABLO9000 has none) */
    void seqPlay(bool) {}
    void seqRecord(bool) {}
    void seqRest() {}
    void seqTie() {}
    void seqBack() {}
    void seqAccent() {}
    void seqToggleStep(int) {}
    void seqSetNote(int, int, int) {}
    void seqToggleAccentAt(int) {}
    void seqSetLength(int) {}
    int seqRecStep() const { return 0; }
    bool seqRecording() const { return false; }
    bool seqPlaying() const { return false; }
    int seqTransposition() const { return 0; }
    int seqStep() const { return -1; }
    void hold(bool) {}
    bool holding() const { return false; }
    bool clockBeat() const { return beat; }
    float bpmNow() const { return bpm; }
    float lfoValue(int) const { return 0.0f; }
    bool overload() const { return false; }

    /* what the panel shows */
    float voiceLevel(int i) const { return i >= 0 && i < NOSC ? V[i].env * V[i].amp : 0.0f; }
    int voiceNote(int i) const { return i >= 0 && i < NOSC && V[i].gate ? V[i].note : -1; }
    float ballX(int b) const { return b >= 0 && b < NBALL ? ball[b].x : 0.0f; }
    float ballY(int b) const { return b >= 0 && b < NBALL ? ball[b].y : 0.0f; }
    float modOffset(int p) const { return p >= 0 && p < NPARAM ? mod[p] : 0.0f; }
    float effective(int v, int k) const { return v >= 0 && v < NVOICE && k >= 0 && k < 6 ? eff[v][k] : 0.0f; }
    void spectrum(int v, float *amp, int n) const;     /* a voice's partial levels now (for the panel) */
    float meter() const { return meterLvl; }
    int voicesSounding() const;

private:
    struct Voice {
        int note = -1, ch = 0, age = 0;
        bool gate = false, sustained = false;
        float vel = 1.0f, pitch = 60.0f, target = 60.0f;
        double ph = 0.0;
        float env = 0.0f, amp = 0.0f;
        int stage = 0;                 /* 0 idle, 1 attack, 2 decay, 3 sustain, 4 release */
        float cyc = 0.0f, cycT = 0.0f;  /* the cycle envelope's phase and time since the gate */
        float bendC = 0.0f, pressC = 0.0f, slideC = 0.0f;
        std::vector<float> wave[2];    /* the playing and the next table */
        int cur = 0;
        float xf = 1.0f;               /* crossfade into the next (1: done) */
        uint32_t key = 0xffffffffu;
        int sinceBuild = 1 << 20;
        float spark = 0.0f;            /* BOUNCE's SPARK: one partial flashing in, falling */
        int sparkH = 0;
    };
    Voice V[NOSC];
    Live prog;
    float sr = 48000.0f;
    float pv[NPARAM] = {};

    /* the parameters as heard (after morph, lock and the balls) */
    float eff[NVOICE][6] = {};
    float mod[NPARAM] = {};
    float tuneSemis = 0.0f, bendV = 0.0f, wheel = 0.0f, press = 0.0f, expr = 1.0f;
    bool mpe = false, sus = false;
    int noteCh = 0, robin = 0, ageCount = 0;
    float bpm = 120.0f;
    bool beat = false;

    /* the FFT for the tables */
    std::vector<float> fre, fim, cosT, sinT;
    std::vector<int> rev;
    void buildTable(Voice &v, int idx, std::vector<float> &out);
    void fillWave(const float *amp, int n, float *out);
    uint32_t spectrumKey(int idx, const Voice &v) const;
    int partialLimit(const Voice &v) const;

    /* PHYSICS */
    struct Ball {
        float x = 125.0f, y = 125.0f, bx = 125.0f, by = 125.0f, vx = 0.0f, vy = 0.0f, t = 0.0f;
        long long cx = 0, cy = 0;      /* SYNC: the walls crossed so far */
        bool synced = false;
        int hits = 0;
    };
    Ball ball[NBALL];
    void physics(float dt);
    void motion(float dt);             /* the balls, the gestures, BOUNCE's decays: also when nothing plays */

    /* the beat clock (the host's when it plays, else free at the tempo) */
    double clock = 0.0;
    bool hostPlaying = false;

    /* BOUNCE */
    uint32_t rnd = 0x9e3779b9u;
    float rand01() { rnd = rnd * 1664525u + 1013904223u; return (float)(rnd >> 8) * (1.0f / 16777216.0f); }
    void bounce(int b);
    bool morphJumped = false;
    float morphJump = 0.0f;
    int hitsThisTick = 0;

    /* GESTURE */
    int gRun[NGEST] = {};              /* 0 idle, 1 armed, 2 recording */
    double gRecBeats[NGEST] = {}, gStartClock[NGEST] = {};
    int gLast[NGEST] = {};
    float gPhase[NGEST] = {};
    void gestures(float dt);
    void gestureFinish(int l);

    /* the MIDI loop */
    struct LoopEv {
        uint32_t t;
        uint8_t note, vel;
        bool on;
    };
    LoopEv loopEv[LOOP_MAX * 2];
    int loopN = 0, loopState = 0, loopNext = 0;
    uint32_t loopT = 0, loopLen = 0;
    bool loopHeld[128] = {};
    void loopRecord(int note, int vel, bool on);
    void loopRun(int n);

    void startVoice(int idx, int note, float vel, int ch);
    void releaseVoice(Voice &v);
    void control();
    void chunk(float *L, float *R, int n);

    fx::Core core;
    int algoNow = -1;
    float fxFade = 1.0f, mixS = 0.0f;
    float dcxL = 0, dcxR = 0, dcL = 0, dcR = 0, dcK = 0.999f, hfL = 0, hfE = 0, hfK = 0.1f;
    float limG = 1.0f, limA = 0.01f, limK = 0.0001f, meterLvl = 0.0f, volS = 0.7f;
    int ctrlCount = 0;
};

} // namespace f5
