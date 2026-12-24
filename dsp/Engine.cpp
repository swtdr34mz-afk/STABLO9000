/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz */
#include "Engine.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace f5
{
static constexpr float PI = 3.14159265358979f;
static inline float clampf(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }
static inline float hzOf(float midi) { return 440.0f * std::exp2((midi - 69.0f) * (1.0f / 12.0f)); }
/* a time slider (0..127) in seconds: 1 ms .. 10 s, most of the travel where it matters */
static inline float secOf(float v) { return 0.001f * std::pow(10000.0f, clampf(v, 0.0f, 127.0f) / 127.0f); }
static inline float coefOf(float sec, float sr) { return 1.0f - std::exp(-1.0f / std::max(1.0f, sec * sr)); }
/* each voice's location: voices 2 and 5 on A, 1 and 3 on B, 4 and 6 on C (the manual) */
static const int LOC_OF[NVOICE] = {1, 0, 1, 2, 0, 2};
static void levels(float odd, float even, int m, float tilt, float *amp, int n, bool mult, bool oddWave);

Engine::Engine()
{
    { Program p; programInit(p); prog = p; };
    for (int i = 0; i < NPARAM; i++)
        pv[i] = prog.p[i];
    fre.assign(TBL, 0.0f);
    fim.assign(TBL, 0.0f);
    cosT.resize(TBL / 2);
    sinT.resize(TBL / 2);
    rev.resize(TBL);
    for (int i = 0; i < TBL / 2; i++) {
        cosT[(size_t)i] = (float)std::cos(6.283185307179586 * i / TBL);
        sinT[(size_t)i] = (float)std::sin(6.283185307179586 * i / TBL);
    }
    int bits = 0;
    while ((1 << bits) < TBL)
        bits++;
    for (int i = 0; i < TBL; i++) {
        int r = 0;
        for (int b = 0; b < bits; b++)
            if (i & (1 << b))
                r |= 1 << (bits - 1 - b);
        rev[(size_t)i] = r;
    }
    for (auto &v : V) {
        v.wave[0].assign(TBL, 0.0f);
        v.wave[1].assign(TBL, 0.0f);
    }
    for (int b = 0; b < NBALL; b++) {
        float a = 0.4f + 1.37f * (float)b;
        ball[b].x = 40.0f + 40.0f * (float)b;
        ball[b].y = 125.0f + 50.0f * std::sin(a * 2.0f);
        ball[b].vx = std::cos(a);
        ball[b].vy = std::sin(a);
        ball[b].bx = ball[b].x;
        ball[b].by = ball[b].y;
    }
}

void Engine::prepare(double sampleRate)
{
    sr = (float)sampleRate;
    dcK = 1.0f - 2.0f * PI * 10.0f / sr;
    hfK = 1.0f - std::exp(-2.0f * PI * 5000.0f / sr);
    limK = 1.0f - std::exp(-1.0f / (0.15f * sr));
    limA = 1.0f - std::exp(-1.0f / (0.0008f * sr));
    core.prepare(sr);
    algoNow = -1;
    panic();
}

void Engine::setProgram(const Program &p)
{
    prog = p;
    for (int i = 0; i < NPARAM; i++)
        pv[i] = p.p[i];
    for (int l = 0; l < NGEST; l++)
        gRun[l] = 0;
    morphJumped = false;
}

void Engine::setParam(int p, float v)
{
    if (p < 0 || p >= NPARAM)
        return;
    /* GESTURE: an armed lane starts with the first move of its knob (or of any, when it has none) */
    if (v != pv[p]) {
        int d = destOf(p);
        if (d >= 0)
            for (int l = 0; l < NGEST; l++)
                if (gRun[l] == 1 && (prog.seq.gDest[l] == 0 || prog.seq.gDest[l] == d + 1)) {
                    prog.seq.gDest[l] = (uint8_t)(d + 1);
                    prog.seq.gHave[l] = prog.seq.gPlay[l] = 0;
                    gRun[l] = 2;
                    gRecBeats[l] = 0.0;
                    gStartClock[l] = clock;
                    gLast[l] = -1;
                    break;
                }
    }
    pv[p] = v;
    prog.set(p, v);
}

void Engine::captureMorph(int which)
{
    if (which < 0 || which > 1)
        return;
    for (int v = 0; v < NVOICE; v++)
        for (int k = 0; k < 6; k++)
            prog.seq.morph[which][v][k] = (int16_t)pv[vp(v, k)];
    prog.seq.have[which] = 1;
}

/* ------------------------------------------------------------------ HARMONIC DRAW --- */
void Engine::drawSet(int v, int h, int level)
{
    if (v < 0 || v >= NVOICE || h < 0 || h >= NDRAW)
        return;
    prog.seq.draw[v][h] = (uint8_t)std::clamp(level, 0, 255);
}

void Engine::drawMode(int v, int op)
{
    if (v < 0 || v >= NVOICE)
        return;
    if (op == 0) {
        prog.seq.drawOn[v] = 0;
        return;
    }
    bool blank = true;
    for (int h = 0; h < NDRAW; h++)
        blank = blank && prog.seq.draw[v][h] == 0;
    if (op == 2 || blank) {
        /* start from what the sliders make (the level drawn is the square root: the bars move evenly in loudness) */
        float a[NDRAW + 1];
        levels(eff[v][VP_ODD] / 127.0f, eff[v][VP_EVEN] / 127.0f, std::min(partialsOf((int)std::lround(eff[v][VP_PART])), NDRAW), eff[v][VP_TILT],
               a, NDRAW + 1, false, true);
        for (int h = 0; h < NDRAW; h++)
            prog.seq.draw[v][h] = (uint8_t)std::lround(255.0f * std::sqrt(clampf(a[h + 1], 0.0f, 1.0f)));
    }
    prog.seq.drawOn[v] = 1;
}

/* the drawn partials over the sliders' (the fundamental and the first 47 harmonics) */
static void applyDraw(const uint8_t *d, int lim, float *amp, int n, bool mult, bool oddWave)
{
    for (int k = 1; k <= NDRAW && k <= lim && k < n; k++) {
        bool isOdd = k & 1;
        float a = (float)d[k - 1] / 255.0f;
        amp[k] = (k > 1 && mult && isOdd != oddWave) ? 0.0f : a * a;
    }
}

/* ------------------------------------------------------------------ GESTURE --- */
void Engine::gesture(int l, int op, int val)
{
    if (l < 0 || l >= NGEST)
        return;
    SeqData &q = prog.seq;
    switch (op) {
    case G_REC:
        if (gRun[l] == 0)
            gRun[l] = 1;
        else if (gRun[l] == 1)
            gRun[l] = 0;
        else
            gestureFinish(l);
        break;
    case G_PLAY:
        if (q.gHave[l] && gRun[l] == 0)
            q.gPlay[l] = q.gPlay[l] ? 0 : 1;
        break;
    case G_CLEAR:
        gRun[l] = 0;
        q.gHave[l] = q.gPlay[l] = 0;
        q.gDest[l] = 0;
        std::memset(q.gCurve[l], 0, sizeof q.gCurve[l]);
        break;
    case G_LEN:
        if (gRun[l] != 2 && val >= 0 && val < NGLEN)
            q.gLen[l] = (uint8_t)val;
        break;
    case G_DEPTH:
        q.gAtten[l] = (uint8_t)(127 - std::clamp(val, 0, 127));
        break;
    case G_DEST:
        if (gRun[l] != 2 && val >= 0 && val <= NDEST)
            q.gDest[l] = (uint8_t)val;
        break;
    default: break;
    }
}

int Engine::gestureState(int l) const
{
    if (l < 0 || l >= NGEST)
        return 0;
    if (gRun[l])
        return gRun[l];
    if (!prog.seq.gHave[l])
        return 0;
    return prog.seq.gPlay[l] ? 3 : 4;
}

void Engine::gestureFinish(int l)
{
    SeqData &q = prog.seq;
    int p = destParam(q.gDest[l] - 1);
    if (p >= 0 && gLast[l] >= 0) {
        int16_t last = q.gCurve[l][gLast[l]];
        for (int i = gLast[l] + 1; i < GPTS; i++)
            q.gCurve[l][i] = last;
        float len = GEST_BEATS[q.gLen[l] % NGLEN];
        double f = gStartClock[l] / len;
        q.gOfs[l] = (uint8_t)((int)std::floor((f - std::floor(f)) * 256.0) & 255);
        q.gHave[l] = q.gPlay[l] = 1;
    }
    gRun[l] = 0;
}

void Engine::gestures(float dt)
{
    SeqData &q = prog.seq;
    for (int l = 0; l < NGEST; l++) {
        int p = destParam(q.gDest[l] - 1);
        float len = GEST_BEATS[q.gLen[l] % NGLEN];
        if (gRun[l] == 2) {
            gRecBeats[l] += (double)dt * bpm / 60.0;
            if (p < 0) {
                gRun[l] = 0;
                continue;
            }
            int idx = std::min(GPTS - 1, (int)(gRecBeats[l] / len * GPTS));
            float lo = (float)PARAMS[p].lo, span = (float)(PARAMS[p].hi - PARAMS[p].lo);
            auto val = (int16_t)std::lround(clampf(((float)pv[p] - lo) / std::max(span, 1.0f), 0.0f, 1.0f) * 32767.0f);
            for (int i = gLast[l] + 1; i <= idx; i++)
                q.gCurve[l][i] = val;
            gLast[l] = std::max(gLast[l], idx);
            gPhase[l] = (float)std::min(1.0, gRecBeats[l] / len);
            if (gRecBeats[l] >= len)
                gestureFinish(l);
            continue;
        }
        if (!q.gHave[l] || !q.gPlay[l] || p < 0) {
            gPhase[l] = 0.0f;
            continue;
        }
        double f = clock / len - (double)q.gOfs[l] / 256.0;
        float ph = (float)(f - std::floor(f));
        gPhase[l] = ph;
        float fi = ph * (float)GPTS;
        int i0 = (int)fi % GPTS, i1 = (i0 + 1) % GPTS;
        float t = fi - std::floor(fi);
        float x = ((float)q.gCurve[l][i0] + ((float)q.gCurve[l][i1] - (float)q.gCurve[l][i0]) * t) / 32767.0f;
        float val = (float)PARAMS[p].lo + x * (float)(PARAMS[p].hi - PARAMS[p].lo);
        float depth = (float)(127 - q.gAtten[l]) / 127.0f;
        mod[p] += (val - (float)pv[p]) * depth;
    }
}

/* ------------------------------------------------------------------ the tables --- */
/* out[n] = sum amp[k] sin(2 pi k n / TBL): an inverse FFT, its imaginary part */
void Engine::fillWave(const float *amp, int n, float *out)
{
    std::fill(fre.begin(), fre.end(), 0.0f);
    std::fill(fim.begin(), fim.end(), 0.0f);
    for (int k = 1; k < n && k < TBL / 2; k++)
        fre[(size_t)rev[(size_t)k]] = amp[k];
    for (int len = 2; len <= TBL; len <<= 1) {
        int half = len >> 1, step = TBL / len;
        for (int i = 0; i < TBL; i += len)
            for (int j = 0; j < half; j++) {
                float wr = cosT[(size_t)(j * step)], wi = sinT[(size_t)(j * step)];   /* e^{+i...}: the inverse */
                size_t a = (size_t)(i + j), b = (size_t)(i + j + half);
                float tr = fre[b] * wr - fim[b] * wi, ti = fre[b] * wi + fim[b] * wr;
                fre[b] = fre[a] - tr;
                fim[b] = fim[a] - ti;
                fre[a] += tr;
                fim[a] += ti;
            }
    }
    for (int i = 0; i < TBL; i++)
        out[i] = fim[(size_t)i];
}

int Engine::partialLimit(const Voice &v) const
{
    float f = hzOf(v.pitch);
    int nyq = (int)(0.45f * sr / std::max(f, 1.0f));
    return std::max(1, std::min(nyq, TBL / 2 - 1));
}

uint32_t Engine::spectrumKey(int idx, const Voice &v) const
{
    uint32_t h = 2166136261u;
    auto mix = [&](int x) { h = (h ^ (uint32_t)x) * 16777619u; };
    mix((int)std::lround(eff[idx][VP_ODD] * 2.0f));
    mix((int)std::lround(eff[idx][VP_EVEN] * 2.0f));
    mix(std::min(partialsOf((int)eff[idx][VP_PART]), partialLimit(v)));
    mix((int)std::lround(eff[idx][VP_TILT] * 2.0f));
    mix(pv[vp(idx, VP_MULT)]);
    mix((int)std::lround(v.pressC * 32.0f));
    mix((int)std::lround(v.slideC * 32.0f));
    if (prog.seq.drawOn[idx]) {
        mix(1000);
        for (int k = 0; k < NDRAW; k++)
            mix(prog.seq.draw[idx][k]);
    }
    if (v.spark > 0.02f) {
        mix(v.sparkH);
        mix((int)std::lround(v.spark * 24.0f));
    }
    return h;
}

/* the partial levels of a voice: the fundamental, then the odd and the even harmonics under the tilt */
static void levels(float odd, float even, int m, float tilt, float *amp, int n, bool mult, bool oddWave)
{
    float e = 1.0f - tilt / 64.0f;                  /* the tilt: 1/k^0 (flat) .. 1/k (a saw's) .. 1/k^2 (soft) */
    float oa = std::pow(clampf(odd, 0.0f, 1.0f), 1.3f), ea = std::pow(clampf(even, 0.0f, 1.0f), 1.3f);
    for (int k = 0; k < n; k++)
        amp[k] = 0.0f;
    if (n > 1)
        amp[1] = 1.0f;
    for (int k = 2; k <= m && k < n; k++) {
        bool isOdd = k & 1;
        if (mult && isOdd != oddWave)
            continue;
        amp[k] = (isOdd ? oa : ea) * std::pow((float)k, -e);
    }
}

void Engine::buildTable(Voice &v, int idx, std::vector<float> &out)
{
    float amp[TBL / 2];
    int m = std::min(partialsOf((int)std::lround(eff[idx][VP_PART])), partialLimit(v));
    float odd = eff[idx][VP_ODD] / 127.0f + v.pressC * 0.5f, even = eff[idx][VP_EVEN] / 127.0f + v.slideC * 0.5f;
    float tilt = eff[idx][VP_TILT];
    bool mult = pv[vp(idx, VP_MULT)] != 0;
    const bool drawn = prog.seq.drawOn[idx] != 0;
    const int lim = partialLimit(v);
    if (drawn)
        m = std::max(m, std::min(NDRAW, lim));
    const bool spark = v.spark > 0.02f && v.sparkH <= lim;
    auto shape = [&](bool oddWave) {
        levels(odd, even, m, tilt, amp, TBL / 2, mult, oddWave);
        if (drawn)
            applyDraw(prog.seq.draw[idx], lim, amp, TBL / 2, mult, oddWave);
        if (spark && (!mult || (bool)(v.sparkH & 1) == oddWave)) {
            amp[v.sparkH] += 0.8f * v.spark;
            m = std::max(m, v.sparkH);
        }
    };
    float *o = out.data();
    if (!mult) {
        shape(true);
        fillWave(amp, m + 1, o);
    } else {
        /* four-quadrant: the odd wave (fundamental + odd) times the even wave (fundamental + even) */
        static thread_local std::vector<float> w2;
        w2.resize(TBL);
        shape(true);
        fillWave(amp, m + 1, o);
        shape(false);
        fillWave(amp, m + 1, w2.data());
        for (int i = 0; i < TBL; i++)
            o[i] *= w2[(size_t)i];
        /* the product's DC out */
        float dc = 0.0f;
        for (int i = 0; i < TBL; i++)
            dc += o[i];
        dc /= (float)TBL;
        for (int i = 0; i < TBL; i++)
            o[i] -= dc;
    }
    /* the level: an even loudness (RMS), the peak never over 1 */
    float s = 0.0f, pk = 0.0f;
    for (int i = 0; i < TBL; i++) {
        s += o[i] * o[i];
        pk = std::max(pk, std::fabs(o[i]));
    }
    float rms = std::sqrt(s / (float)TBL);
    float g = rms > 1e-9f ? 0.5f / rms : 0.0f;
    if (pk * g > 1.0f)
        g = 1.0f / pk;
    for (int i = 0; i < TBL; i++)
        o[i] *= g;
}

void Engine::spectrum(int idx, float *amp, int n) const
{
    if (idx < 0 || idx >= NVOICE || n < 2)
        return;
    int m = std::min(partialsOf((int)std::lround(eff[idx][VP_PART])), n - 1);
    std::vector<float> a((size_t)n);
    levels(eff[idx][VP_ODD] / 127.0f, eff[idx][VP_EVEN] / 127.0f, m, eff[idx][VP_TILT], a.data(), n, false, true);
    if (prog.seq.drawOn[idx])
        applyDraw(prog.seq.draw[idx], n - 1, a.data(), n, false, true);
    for (int k = 0; k < n; k++)
        amp[k] = a[(size_t)k];
}

/* ------------------------------------------------------------------ the notes --- */
void Engine::startVoice(int idx, int note, float vel, int ch)
{
    Voice &v = V[idx];
    bool wasIdle = v.stage == 0;
    v.note = note;
    v.ch = ch;
    v.vel = vel;
    v.gate = true;
    v.sustained = false;
    v.age = ++ageCount;
    v.stage = 1;
    v.cycT = 0.0f;
    v.bendC = v.pressC = v.slideC = 0.0f;
    float t = (float)note + (float)pv[vp(idx, VP_OCT)] * 12.0f + (float)pv[vp(idx, VP_TUNE)] * 0.01f;
    v.target = t;
    if (wasIdle || pv[P_GLIDE] == 0)
        v.pitch = t;
    if (wasIdle)
        v.ph = 0.0;
    v.sinceBuild = 1 << 20;   /* (a new note: its table at once) */
}

void Engine::releaseVoice(Voice &v)
{
    v.gate = false;
    if (sus) {
        v.sustained = true;
        return;
    }
    if (v.stage)
        v.stage = 4;
}

void Engine::noteOn(int note, float vel)
{
    if (note < 0 || note > 127)
        return;
    if (vel <= 0.0f) {
        noteOff(note);
        return;
    }
    if (loopState == 1) {
        loopState = 2;
        loopT = 0;
        loopN = 0;
    }
    if (loopState == 2)
        loopRecord(note, (int)std::lround(vel * 127.0f), true);
    int ch = noteCh;
    int idx = -1;
    switch ((int)pv[P_ASSIGN]) {
    case AS_CHANNEL:
        if (ch < 1 || ch > NVOICE)
            return;
        idx = ch - 1;
        break;
    case AS_ROBIN:
        idx = robin;
        robin = (robin + 1) % NVOICE;
        break;
    default: {
        /* the stack: the lowest free voice, else the oldest */
        for (int i = 0; i < NVOICE && idx < 0; i++)
            if (V[i].stage == 0)
                idx = i;
        for (int i = 0; i < NVOICE && idx < 0; i++)
            if (!V[i].gate && !V[i].sustained && V[i].stage == 4)
                idx = i;
        if (idx < 0) {
            int oldest = 0;
            for (int i = 1; i < NVOICE; i++)
                if (V[i].age < V[oldest].age)
                    oldest = i;
            idx = oldest;
        }
    }
    }
    startVoice(idx, note, vel, ch);
}

void Engine::noteOff(int note)
{
    if (loopState == 2)
        loopRecord(note, 0, false);
    for (auto &v : V)
        if (v.gate && v.note == note && (pv[P_ASSIGN] != AS_CHANNEL || v.ch == noteCh || noteCh == 0))
            releaseVoice(v);
}

void Engine::sustain(bool on)
{
    sus = on;
    if (!on)
        for (auto &v : V)
            if (v.sustained) {
                v.sustained = false;
                if (v.stage)
                    v.stage = 4;
            }
}

void Engine::mpeBend(int ch, float v)
{
    for (auto &x : V)
        if (x.gate && x.ch == ch)
            x.bendC = v * 48.0f;
}
void Engine::mpePressure(int ch, float v)
{
    for (auto &x : V)
        if (x.gate && x.ch == ch)
            x.pressC = clampf(v, 0.0f, 1.0f);
}
void Engine::mpeSlide(int ch, float v)
{
    for (auto &x : V)
        if (x.gate && x.ch == ch)
            x.slideC = clampf(v, 0.0f, 1.0f);
}

void Engine::allOff()
{
    for (auto &v : V)
        if (v.gate || v.sustained) {
            v.gate = v.sustained = false;
            if (v.stage)
                v.stage = 4;
        }
}

void Engine::panic()
{
    for (auto &v : V) {
        v.gate = v.sustained = false;
        v.stage = 0;
        v.env = 0.0f;
        v.note = -1;
        v.key = 0xffffffffu;
        v.xf = 1.0f;
    }
    sus = false;
    if (loopState == 3)
        loopState = 0;
    std::memset(loopHeld, 0, sizeof loopHeld);
    core.reset();
    dcxL = dcxR = dcL = dcR = hfL = hfE = 0.0f;
    limG = 1.0f;
}

void Engine::host(bool playing, double ppq, double b, bool)
{
    if (b > 20.0 && b < 999.0)
        bpm = (float)b;
    hostPlaying = playing;
    if (playing)
        clock = ppq;   /* (the gestures and SYNC follow the host's bar) */
}

int Engine::voicesSounding() const
{
    int n = 0;
    for (auto &v : V)
        n += v.stage != 0;
    return n;
}

/* ------------------------------------------------------------------ the MIDI loop --- */
void Engine::loopRecord(int note, int vel, bool on)
{
    if (loopN >= LOOP_MAX * 2)
        return;
    loopEv[loopN++] = {loopT, (uint8_t)note, (uint8_t)vel, on};
}

void Engine::looperPress()
{
    switch (loopState) {
    case 0:
        loopState = 1;
        loopN = 0;
        break;
    case 1:
        loopState = 0;   /* nothing came: disarmed */
        break;
    case 2:
        if (loopN == 0 || loopT < 64) {
            loopState = 0;
            break;
        }
        /* the notes still held end with the loop */
        {
            bool down[128] = {};
            for (int i = 0; i < loopN; i++)
                down[loopEv[i].note] = loopEv[i].on;
            for (int k = 0; k < 128; k++)
                if (down[k] && loopN < LOOP_MAX * 2)
                    loopEv[loopN++] = {loopT - 1, (uint8_t)k, 0, false};
        }
        loopLen = loopT;
        loopT = 0;
        loopNext = 0;
        loopState = 3;
        break;
    default:
        for (int k = 0; k < 128; k++)
            if (loopHeld[k]) {
                loopHeld[k] = false;
                for (auto &v : V)
                    if (v.gate && v.note == k)
                        releaseVoice(v);
            }
        loopState = 0;
        loopN = 0;
    }
}

void Engine::loopRun(int n)
{
    if (loopState == 2) {
        loopT += (uint32_t)n;
        return;
    }
    if (loopState != 3 || loopLen == 0)
        return;
    uint32_t end = loopT + (uint32_t)n;
    while (true) {
        while (loopNext < loopN && loopEv[loopNext].t < std::min(end, loopLen)) {
            const LoopEv &e = loopEv[loopNext++];
            int st = loopState;
            loopState = 0;   /* (not recorded again) */
            if (e.on) {
                noteOn(e.note, (float)e.vel / 127.0f);
                loopHeld[e.note] = true;
            } else {
                for (auto &v : V)
                    if (v.gate && v.note == e.note)
                        releaseVoice(v);
                loopHeld[e.note] = false;
            }
            loopState = st;
        }
        if (end < loopLen)
            break;
        end -= loopLen;
        loopNext = 0;
        if (end == 0)
            break;
    }
    loopT = end;
}

/* ------------------------------------------------------------------ PHYSICS --- */
static float waveOf(int w, float ph)
{
    ph -= std::floor(ph);
    switch (w) {
    case BW_SQUARE: return ph < 0.5f ? 1.0f : -1.0f;
    case BW_TRI: return 1.0f - 4.0f * std::fabs(ph - 0.5f);
    default: return std::sin(2.0f * PI * ph);
    }
}

void Engine::physics(float dt)
{
    if (!pv[P_PHYS_ON])
        return;
    float speed = 6.0f + 300.0f * std::pow((float)pv[P_PHYS_SPEED] / 127.0f, 1.5f);   /* units a second */
    const bool sync = pv[P_PHYS_SYNC] != 0, bnc = pv[P_BOUNCE] != 0;
    /* SYNC: the balls run on the beat; SPEED picks the time a crossing takes (4 bars .. 1/16) */
    static const float DIV[7] = {16.0f, 8.0f, 4.0f, 2.0f, 1.0f, 0.5f, 0.25f};
    static const float OFX[NBALL] = {0.0f, 0.5f, 0.25f, 0.75f, 0.125f}, OFY[NBALL] = {0.25f, 0.0f, 0.75f, 0.5f, 0.625f};
    static const float YR[NBALL] = {2.0f, 1.0f, 2.0f, 4.0f, 1.0f};
    const float div = DIV[std::min(6, (int)(pv[P_PHYS_SPEED] * 7 / 128))];
    if (sync)
        speed = 250.0f / std::max(0.01f, div * 60.0f / bpm);   /* (the wave offsets keep their pace) */
    for (int b = 0; b < NBALL; b++) {
        if (!pv[bp(b, BP_RUN)])
            continue;
        Ball &B = ball[b];
        B.t += dt;
        bool hit = false;
        if (sync) {
            /* a triangle in each axis, its corners on the beat grid */
            double px = clock / div + OFX[b], py = clock / (div * YR[b]) + OFY[b];
            long long cx = (long long)std::floor(px), cy = (long long)std::floor(py);
            if (B.synced && (cx != B.cx || cy != B.cy))
                hit = true;
            B.cx = cx;
            B.cy = cy;
            B.synced = true;
            float fx = (float)(px - (double)cx), fy = (float)(py - (double)cy);
            B.bx = 250.0f * ((cx & 1) ? 1.0f - fx : fx);
            B.by = 250.0f * ((cy & 1) ? 1.0f - fy : fy);
        } else {
            B.synced = false;
            /* the base motion: bouncing in the square (its own position without the wave offsets) */
            if (pv[bp(b, BP_MAG)]) {
                /* the magnet: a pull toward its point, weaker as the ball comes near */
                float mx = (float)pv[bp(b, BP_MX)] / 127.0f * 250.0f, my = (float)pv[bp(b, BP_MY)] / 127.0f * 250.0f;
                float k = (float)pv[bp(b, BP_MSTR)] / 127.0f * 0.06f;
                B.vx += (mx - B.bx) * k * dt * 10.0f;
                B.vy += (my - B.by) * k * dt * 10.0f;
                float n = std::sqrt(B.vx * B.vx + B.vy * B.vy);
                if (n > 2.5f) {
                    B.vx *= 2.5f / n;
                    B.vy *= 2.5f / n;
                }
            }
            B.bx += B.vx * speed * dt;
            B.by += B.vy * speed * dt;
            if (B.bx < 0.0f) { B.bx = -B.bx; B.vx = std::fabs(B.vx); hit = true; }
            if (B.bx > 250.0f) { B.bx = 500.0f - B.bx; B.vx = -std::fabs(B.vx); hit = true; }
            if (B.by < 0.0f) { B.by = -B.by; B.vy = std::fabs(B.vy); hit = true; }
            if (B.by > 250.0f) { B.by = 500.0f - B.by; B.vy = -std::fabs(B.vy); hit = true; }
            B.bx = clampf(B.bx, 0.0f, 250.0f);
            B.by = clampf(B.by, 0.0f, 250.0f);
        }
        if (hit && bnc)
            bounce(b);
        /* the wave offsets on top */
        float ax = (float)pv[bp(b, BP_XA)] / 127.0f * 4.0f, fxq = (float)pv[bp(b, BP_XF)] / 127.0f * 4.0f;
        float ay = (float)pv[bp(b, BP_YA)] / 127.0f * 4.0f, fyq = (float)pv[bp(b, BP_YF)] / 127.0f * 4.0f;
        float ox = ax * 14.0f * waveOf(pv[bp(b, BP_XW)], fxq * B.t * (speed / 60.0f) + (float)pv[bp(b, BP_XP)] / 127.0f);
        float oy = ay * 14.0f * waveOf(pv[bp(b, BP_YW)], fyq * B.t * (speed / 60.0f) + (float)pv[bp(b, BP_YP)] / 127.0f);
        B.x = clampf(B.bx + ox, 0.0f, 250.0f);
        B.y = clampf(B.by + oy, 0.0f, 250.0f);
        if (B.t > 3600.0f)
            B.t -= 3600.0f;
        /* the parameter: moved by where the ball is (left-top .. right-bottom: -1 .. +1) */
        int p = destParam(pv[bp(b, BP_DEST)]);
        if (p >= 0) {
            float n = (B.x + B.y) / 250.0f - 1.0f;
            float range = (float)(PARAMS[p].hi - PARAMS[p].lo);
            mod[p] += n * (float)pv[bp(b, BP_DEPTH)] / 127.0f * range * 0.5f;
        }
    }
    /* BOUNCE (free running): the balls also hit each other, equal masses, elastic */
    if (bnc && !sync)
        for (int a = 0; a < NBALL; a++)
            for (int c = a + 1; c < NBALL; c++) {
                if (!pv[bp(a, BP_RUN)] || !pv[bp(c, BP_RUN)])
                    continue;
                Ball &A = ball[a], &C = ball[c];
                float dx = C.bx - A.bx, dy = C.by - A.by, d2 = dx * dx + dy * dy;
                if (d2 > 14.0f * 14.0f || d2 < 1e-6f)
                    continue;
                float d = std::sqrt(d2), nx = dx / d, ny = dy / d;
                float rel = (A.vx - C.vx) * nx + (A.vy - C.vy) * ny;
                if (rel <= 0.0f)
                    continue;   /* (already parting) */
                A.vx -= rel * nx;
                A.vy -= rel * ny;
                C.vx += rel * nx;
                C.vy += rel * ny;
                bounce(a);
                bounce(c);
            }
}

/* a ball hit something: the envelopes start again, the morph jumps, or one partial flashes */
void Engine::bounce(int b)
{
    ball[b].hits++;
    if (hitsThisTick++ > 0)
        return;   /* (one event a tick, however many hit) */
    const int act = pv[P_BOUNCE_ACT];
    if (act == BA_ENV || act == BA_ALL)
        for (auto &v : V)
            if (v.gate && v.stage) {
                v.stage = 1;
                v.cycT = 0.0f;
            }
    if (act == BA_MORPH || act == BA_ALL) {
        morphJump = rand01() * 127.0f;
        morphJumped = true;
    }
    if (act == BA_SPARK || act == BA_ALL) {
        int on[NOSC], n = 0;
        for (int i = 0; i < NOSC; i++)
            if (V[i].stage)
                on[n++] = i;
        if (n) {
            Voice &v = V[on[(int)(rand01() * (float)n) % n]];
            v.sparkH = 2 + (int)(rand01() * 30.0f);
            v.spark = 1.0f;
        }
    }
}

void Engine::motion(float dt)
{
    std::memset(mod, 0, sizeof mod);
    hitsThisTick = 0;
    clock += (double)dt * bpm / 60.0;   /* (set again to the host's bar at every block while it plays) */
    physics(dt);
    if (!pv[P_BOUNCE])
        morphJumped = false;
    if (morphJumped)
        mod[P_MORPH] += morphJump - (float)pv[P_MORPH];
    float fall = std::exp(-dt / 0.25f);
    for (auto &v : V)
        v.spark = v.spark > 0.02f ? v.spark * fall : 0.0f;
    gestures(dt);
}

/* ------------------------------------------------------------------ control rate --- */
void Engine::control()
{
    motion((float)CH / sr);
    /* the morph: between the two captured states, the wheel on top */
    bool morph = pv[P_MORPH_ON] && prog.seq.have[0] && prog.seq.have[1];
    float m = clampf(((float)pv[P_MORPH] + mod[P_MORPH]) / 127.0f + wheel, 0.0f, 1.0f);
    for (int v = 0; v < NVOICE; v++)
        for (int k = 0; k < 6; k++) {
            int p = vp(v, k);
            float base = (float)pv[p];
            if (morph && k < 4)
                base = (float)prog.seq.morph[0][v][k] + ((float)prog.seq.morph[1][v][k] - (float)prog.seq.morph[0][v][k]) * m;
            eff[v][k] = clampf(base + mod[p], (float)PARAMS[p].lo, (float)PARAMS[p].hi);
        }
    /* HARMONIC LOCK: every voice's tilt follows voice 1's; channel pressure brightens */
    for (int v = 0; v < NVOICE; v++) {
        if (pv[P_LOCK])
            eff[v][VP_TILT] = eff[0][VP_TILT];
        eff[v][VP_TILT] = clampf(eff[v][VP_TILT] + press * 40.0f, -64.0f, 63.0f);
    }

    float glideC = pv[P_GLIDE] ? coefOf(secOf((float)pv[P_GLIDE] * 0.8f), sr / (float)CH) : 1.0f;
    for (int i = 0; i < NOSC; i++) {
        Voice &v = V[i];
        if (v.stage == 0)
            continue;
        float t = (float)v.note + eff[i][VP_OCT] * 12.0f + eff[i][VP_TUNE] * 0.01f;
        v.target = t;
        v.pitch += (v.target - v.pitch) * glideC;
        v.sinceBuild += CH;
        uint32_t key = spectrumKey(i, v);
        if (key != v.key && v.sinceBuild >= 256 && v.xf >= 1.0f) {
            int nx = v.cur ^ 1;
            buildTable(v, i, v.wave[nx]);
            v.key = key;
            if (v.sinceBuild >= (1 << 19)) {   /* a new note: no fade */
                v.cur = nx;
                v.xf = 1.0f;
            } else
                v.xf = 0.0f;
            v.sinceBuild = 0;
        }
    }
    /* the DSP: a short fade when the algorithm changes (its buffers cleared in the silence) */
    if (pv[P_DSP_ALGO] != algoNow) {
        if (algoNow < 0 || fxFade <= 0.0f) {
            core.reset();
            core.algo = algoNow = pv[P_DSP_ALGO];
        }
    }
    core.mode = pv[P_DSP_MODE];
    for (int k = 0; k < 4; k++)
        core.p[k] = clampf(((float)pv[P_DSP_1 + k] + mod[P_DSP_1 + k]) / 127.0f, 0.0f, 1.0f);
    core.filter = clampf(((float)pv[P_DSP_FILTER] + mod[P_DSP_FILTER]) / 64.0f, -1.0f, 1.0f);
    core.mix = clampf(((float)pv[P_DSP_MIX] + mod[P_DSP_MIX]) / 127.0f, 0.0f, 1.0f);
}

void Engine::chunk(float *L, float *R, int n)
{
    control();
    float pan[3][2];
    for (int l = 0; l < 3; l++) {
        float x = (float)pv[P_LOC_A + l] / 127.0f;
        pan[l][0] = std::cos(x * PI * 0.5f) * 1.414f;
        pan[l][1] = std::sin(x * PI * 0.5f) * 1.414f;
    }
    float bendS = bendV * (float)pv[P_PB_RANGE] + tuneSemis;
    float velAmt = (float)pv[P_VEL] / 127.0f;
    float xfStep = 1.0f / 256.0f;
    float vl[CH] = {}, vr[CH] = {};
    for (int i = 0; i < NOSC; i++) {
        Voice &v = V[i];
        if (v.stage == 0)
            continue;
        const int g = i / 3;
        const int mode = pv[ep(g, EP_MODE)];
        float e1 = (float)pv[ep(g, EP_1)], e2 = (float)pv[ep(g, EP_2)], e3 = (float)pv[ep(g, EP_3)], e4 = (float)pv[ep(g, EP_4)];
        float cA, cD, cR, sLvl;
        if (mode == EM_ONESHOT) {
            cA = coefOf(secOf(e1) * 0.6f, sr);
            cD = coefOf(secOf(e2) * 0.5f, sr);
            sLvl = e3 / 127.0f;
            cR = coefOf(secOf(e4) * 0.5f, sr);
        } else {
            cA = coefOf(0.005f, sr);
            cD = 0.0f;
            sLvl = 1.0f;
            cR = coefOf(0.3f, sr);
        }
        float rate = 0.03f * std::pow(600.0f, e1 / 127.0f);    /* CYCLE: 0.03 .. 18 Hz */
        float spread = e2 / 127.0f, fade = secOf(e3) * 0.8f, depth = e4 / 127.0f;
        float f = hzOf(v.pitch + bendS + v.bendC);
        double inc = (double)f / (double)sr;
        float amp = (1.0f - velAmt + velAmt * v.vel) * expr;
        v.amp = amp;
        const float *w0 = v.wave[v.cur].data(), *w1 = v.wave[v.cur ^ 1].data();
        int lo = LOC_OF[i];
        for (int s = 0; s < n; s++) {
            /* the envelope */
            switch (v.stage) {
            case 1:
                v.env += (1.25f - v.env) * cA;
                if (v.env >= 1.0f) {
                    v.env = 1.0f;
                    v.stage = mode == EM_ONESHOT ? 2 : 3;
                }
                break;
            case 2:
                v.env += (sLvl - v.env) * cD;
                if (std::fabs(v.env - sLvl) < 1e-4f)
                    v.stage = 3;
                break;
            case 3:
                v.env = sLvl;
                break;
            case 4:
                v.env -= v.env * cR;
                if (v.env < 1e-5f) {
                    v.env = 0.0f;
                    v.stage = 0;
                }
                break;
            default: break;
            }
            float a = v.env;
            if (mode == EM_CYCLE) {
                v.cycT += 1.0f / sr;
                float fin = clampf(v.cycT / std::max(fade, 0.001f), 0.0f, 1.0f);
                float c = 0.5f - 0.5f * std::cos(2.0f * PI * (rate * v.cycT + spread * (float)i / 6.0f));
                a *= 1.0f - depth * fin * c;
            }
            /* the wave */
            float pos = (float)(v.ph * TBL);
            int k = (int)pos;
            float fr = pos - (float)k;
            int k0 = k & TBLMASK, k1 = (k + 1) & TBLMASK;
            float y = w0[k0] + (w0[k1] - w0[k0]) * fr;
            if (v.xf < 1.0f) {
                float y1 = w1[k0] + (w1[k1] - w1[k0]) * fr;
                y += (y1 - y) * v.xf;
                v.xf += xfStep;
                if (v.xf >= 1.0f) {
                    v.xf = 1.0f;
                    v.cur ^= 1;
                    std::swap(w0, w1);
                }
            }
            v.ph += inc;
            if (v.ph >= 1.0)
                v.ph -= 1.0;
            y *= a * amp * 0.3f;
            vl[s] += y * pan[lo][0];
            vr[s] += y * pan[lo][1];
            if (v.stage == 0)
                break;
        }
    }
    /* the DSP core */
    bool dspOn = pv[P_DSP_ON] != 0;
    if (pv[P_DSP_ALGO] != algoNow)
        fxFade = std::max(0.0f, fxFade - (float)n / (0.01f * sr));
    else
        fxFade = std::min(1.0f, fxFade + (float)n / (0.02f * sr));
    float volT = std::pow((float)pv[P_VOLUME] / 127.0f, 2.0f) * 1.4f;
    for (int s = 0; s < n; s++) {
        float l = vl[s], r = vr[s];
        mixS += ((dspOn ? core.mix : 0.0f) - mixS) * 0.002f;
        if (dspOn || mixS > 0.001f) {
            float wl, wr;
            core.run(l, r, wl, wr);
            float w = mixS * fxFade;
            l = l * (1.0f - 0.6f * w) + wl * w;
            r = r * (1.0f - 0.6f * w) + wr * w;
        }
        volS += (volT - volS) * 0.001f;
        l *= volS;
        r *= volS;
        /* the output stage: DC out, a guard against shrill highs, the limiter at -3 dBFS */
        float yl = l - dcxL + dcK * dcL;
        dcxL = l;
        dcL = yl;
        float yr = r - dcxR + dcK * dcR;
        dcxR = r;
        dcR = yr;
        hfL += ((yl + yr) * 0.5f - hfL) * hfK;
        float hi = (yl + yr) * 0.5f - hfL;
        hfE += (hi * hi - hfE) * 0.002f;
        float hg = hfE > 0.05f ? std::sqrt(0.05f / hfE) : 1.0f;
        yl = hfL + (yl - hfL) * hg;
        yr = hfL + (yr - hfL) * hg;
        float pk = std::max(std::fabs(yl), std::fabs(yr));
        float want = pk * limG > 0.70f ? 0.70f / pk : 1.0f;
        limG += (want - limG) * (want < limG ? limA : limK);
        if (pk * limG > 0.7079f)
            limG = 0.7079f / pk;
        L[s] = yl * limG;
        R[s] = yr * limG;
        meterLvl = std::max(pk * limG, meterLvl * 0.9995f);
    }
    if (!std::isfinite(L[0]) || !std::isfinite(R[n - 1]) || !std::isfinite(dcL) || !std::isfinite(dcR)) {
        panic();
        std::memset(L, 0, sizeof(float) * (size_t)n);
        std::memset(R, 0, sizeof(float) * (size_t)n);
    }
}

void Engine::render(float *L, float *R, int n)
{
    while (n > 0) {
        int k = std::min(n, CH);
        loopRun(k);
        bool idle = voicesSounding() == 0 && meterLvl < 2e-5f && std::fabs(mixS - (pv[P_DSP_ON] ? core.mix : 0.0f)) < 0.002f;
        if (idle) {
            /* nothing plays: no work (the balls still move, the meter falls) */
            motion((float)k / sr);
            std::memset(L, 0, sizeof(float) * (size_t)k);
            std::memset(R, 0, sizeof(float) * (size_t)k);
        } else
            chunk(L, R, k);
        L += k;
        R += k;
        n -= k;
    }
}

} // namespace f5
