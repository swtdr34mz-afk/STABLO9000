/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz */
#include "StudioView.h"
#include "PluginEditor.h"
#include <cmath>

using namespace f5;
using SV = StudioView;

namespace
{
/* D4WN's colours */
const juce::Colour BG(0xff050607), BAR(0xff0b0c0f), CARD(0xff0d0f12), CARD2(0xff15171b), LINE(0xff1f232a), TXT(0xffe9e7e0),
    DIM(0xff8d939d), CYAN(0xff00d4ff);
const juce::Colour VOICE[NVOICE] = {juce::Colour(0xffff2a4f), juce::Colour(0xff00d4ff), juce::Colour(0xff8b5cff),
                                    juce::Colour(0xffffb020), juce::Colour(0xff3cffa0), juce::Colour(0xff3c8de8)};
const juce::Colour BALL[NBALL] = {juce::Colour(0xffc08cff), juce::Colour(0xff8ca6ff), juce::Colour(0xff6cffbf), juce::Colour(0xffffb35a),
                                  juce::Colour(0xffff74a6)};

juce::Font F(int face, float size) { return stbui::font(face, size); }

using ParamFn = std::function<int()>;

/* ------------------------------------------------------------------------------------- a knob --- */
/* a dark knob in a glowing ring (D4WN's): its name above, its value below in the colour */
struct Knob : juce::Component, SV::Live {
    Knob(StbProcessor &pr, ParamFn p, juce::String name, juce::Colour c) : proc(pr), which(std::move(p)), label(std::move(name)), col(c) {}
    StbProcessor &proc;
    ParamFn which;
    juce::String label;
    std::function<juce::String()> labelFn;
    juce::Colour col;
    int shown = -99999, shownP = -1, start = 0;
    juce::String shownL;
    void poll() override
    {
        int p = which(), v = p >= 0 ? proc.value(p) : 0;
        auto l = labelFn ? labelFn() : label;
        if (p != shownP || v != shown || l != shownL) {
            shownP = p;
            shown = v;
            shownL = l;
            repaint();
        }
    }
    void paint(juce::Graphics &g) override
    {
        int p = which();
        if (p < 0)
            return;
        const auto &d = PARAMS[p];
        int v = proc.value(p);
        auto r = getLocalBounds().toFloat();
        auto name = labelFn ? labelFn() : label;
        g.setFont(F(0, 11.5f));
        g.setColour(DIM);
        g.drawFittedText(name.toUpperCase(), r.removeFromTop(15.0f).toNearestInt(), juce::Justification::centred, 1, 0.8f);
        char b[40];
        paramText(p, v, b, sizeof b);
        g.setFont(F(3, 12.0f));
        g.setColour(col.withAlpha(0.95f));
        g.drawFittedText(b, r.removeFromBottom(15.0f).toNearestInt(), juce::Justification::centred, 1, 0.8f);
        auto c = r.getCentre();
        float rad = juce::jmin(r.getWidth(), r.getHeight()) * 0.5f - 4.0f;
        const float pi = juce::MathConstants<float>::pi;
        float frac = (float)(v - d.lo) / (float)juce::jmax(1, d.hi - d.lo);
        float zero = d.lo < 0 ? (float)(-d.lo) / (float)(d.hi - d.lo) : (d.kind == K_PAN ? 0.5f : 0.0f);
        float a0 = pi * (-0.75f + 1.5f * zero), a1 = pi * (-0.75f + 1.5f * frac);
        juce::Path track;
        track.addCentredArc(c.x, c.y, rad, rad, 0.0f, -0.75f * pi, 0.75f * pi, true);
        g.setColour(juce::Colour(0xff1c1f25));
        g.strokePath(track, juce::PathStrokeType(3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        if (std::abs(a1 - a0) > 0.01f) {
            juce::Path val;
            val.addCentredArc(c.x, c.y, rad, rad, 0.0f, juce::jmin(a0, a1), juce::jmax(a0, a1), true);
            g.setColour(col.withAlpha(0.22f));
            g.strokePath(val, juce::PathStrokeType(8.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour(col);
            g.strokePath(val, juce::PathStrokeType(3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        /* the knob: the panel's - black satin with a fine knurl, a machined aluminium top, the line */
        float kr = rad * 0.72f;
        g.setColour(juce::Colours::black.withAlpha(0.45f));
        g.fillEllipse(c.x - kr + 1.0f, c.y - kr + 2.5f, 2 * kr, 2 * kr);
        juce::ColourGradient body(juce::Colour(0xff34363a), c.x - kr * 0.6f, c.y - kr * 0.8f, juce::Colour(0xff050506), c.x + kr * 0.5f, c.y + kr, true);
        g.setGradientFill(body);
        g.fillEllipse(c.x - kr, c.y - kr, 2 * kr, 2 * kr);
        for (int i = 0; i < 40; i++) {
            float an = (float)i / 40.0f * 2.0f * pi, lit = 0.5f + 0.5f * std::cos(an + 2.3f);
            g.setColour(juce::Colours::white.withAlpha(0.025f + 0.07f * lit));
            g.drawLine(c.x + std::cos(an) * kr * 0.86f, c.y + std::sin(an) * kr * 0.86f, c.x + std::cos(an) * kr * 0.99f, c.y + std::sin(an) * kr * 0.99f, 0.8f);
        }
        float tr = kr * 0.66f;
        juce::ColourGradient face(juce::Colour(0xffb9bcc0), c.x - tr * 0.7f, c.y - tr * 0.7f, juce::Colour(0xff55595e), c.x + tr * 0.7f, c.y + tr * 0.8f, false);
        g.setGradientFill(face);
        g.fillEllipse(c.x - tr, c.y - tr, 2 * tr, 2 * tr);
        for (int i = 0; i < 28; i++) {
            float an = (float)i / 28.0f * 2.0f * pi, l = std::pow(0.5f + 0.5f * std::cos(an + 2.35f), 3.0f);
            g.setColour(juce::Colours::white.withAlpha(0.10f * l));
            g.drawLine(c.x, c.y, c.x + std::cos(an) * tr, c.y + std::sin(an) * tr, 1.4f);
        }
        g.setColour(juce::Colours::black.withAlpha(0.7f));
        g.drawEllipse(c.x - tr, c.y - tr, 2 * tr, 2 * tr, 0.9f);
        float a = a1 - pi * 0.5f;
        g.setColour(juce::Colour(0xff15171a));
        g.drawLine(c.x + std::cos(a) * tr * 0.15f, c.y + std::sin(a) * tr * 0.15f, c.x + std::cos(a) * tr * 0.92f, c.y + std::sin(a) * tr * 0.92f, 1.6f);
        g.setColour(TXT);
        g.drawLine(c.x + std::cos(a) * kr * 0.70f, c.y + std::sin(a) * kr * 0.70f, c.x + std::cos(a) * kr * 0.97f, c.y + std::sin(a) * kr * 0.97f, 2.0f);
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        int p = which();
        if (p < 0)
            return;
        if (e.mods.isPopupMenu() && swtd::MidiLearn::showMenu(*this, e, proc.param(p)))
            return;
        start = proc.value(p);
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        int p = which();
        if (p < 0 || e.mods.isPopupMenu())
            return;
        const auto &d = PARAMS[p];
        float per = e.mods.isShiftDown() ? 600.0f : 160.0f;
        int v = juce::jlimit(d.lo, d.hi, (int)std::lround((float)start - (float)e.getDistanceFromDragStartY() / per * (float)(d.hi - d.lo)));
        if (v != proc.value(p))
            proc.setValue(p, v);
    }
    void mouseDoubleClick(const juce::MouseEvent &) override
    {
        if (which() >= 0)
            proc.setValue(which(), PARAMS[which()].def);
    }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) override
    {
        if (which() >= 0)
            proc.setValue(which(), proc.value(which()) + (w.deltaY > 0 ? 1 : -1));
    }
};

/* ------------------------------------------------------------------------------------- a pill --- */
/* a button: lit (filled in its colour, dark text, a glow) when on */
struct Pill : juce::Component, SV::Live {
    Pill(juce::String t, std::function<bool()> isOn, std::function<void()> click, juce::Colour c)
        : text(std::move(t)), on(std::move(isOn)), onClick(std::move(click)), col(c)
    {
    }
    juce::String text;
    std::function<bool()> on;
    std::function<void()> onClick;
    juce::Colour col;
    juce::RangedAudioParameter *param = nullptr;
    int shown = -1;
    void poll() override
    {
        int v = on && on() ? 1 : 0;
        if (v != shown) {
            shown = v;
            repaint();
        }
    }
    void paint(juce::Graphics &g) override
    {
        auto r = getLocalBounds().toFloat().reduced(2.0f);
        bool lit = on && on();
        if (lit) {
            g.setColour(col.withAlpha(0.25f));
            g.fillRoundedRectangle(r.expanded(1.5f), 5.0f);
            g.setColour(col);
            g.fillRoundedRectangle(r, 4.0f);
            g.setColour(juce::Colours::white.withAlpha(0.25f));
            g.drawLine(r.getX() + 3, r.getY() + 0.8f, r.getRight() - 3, r.getY() + 0.8f, 0.8f);
        } else {
            g.setColour(CARD2);
            g.fillRoundedRectangle(r, 4.0f);
            g.setColour(LINE);
            g.drawRoundedRectangle(r, 4.0f, 1.0f);
        }
        g.setFont(F(1, juce::jmin(12.5f, r.getHeight() * 0.58f)));
        g.setColour(lit ? juce::Colour(0xff06080a) : TXT.withAlpha(0.85f));
        g.drawFittedText(text, r.toNearestInt(), juce::Justification::centred, 1, 0.75f);
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu()) {
            if (param)
                swtd::MidiLearn::showMenu(*this, e, param);
            return;
        }
        if (onClick)
            onClick();
        repaint();
    }
};

/* ------------------------------------------------------------------------------- a drop-down --- */
struct Drop : juce::Component, SV::Live {
    Drop(StbProcessor &pr, ParamFn p, juce::Colour c) : proc(pr), which(std::move(p)), col(c) {}
    StbProcessor &proc;
    ParamFn which;
    juce::Colour col;
    int shown = -1, shownP = -1;
    void poll() override
    {
        int p = which(), v = proc.value(p);
        if (v != shown || p != shownP) {
            shown = v;
            shownP = p;
            repaint();
        }
    }
    void paint(juce::Graphics &g) override
    {
        auto r = getLocalBounds().toFloat().reduced(2.0f);
        g.setColour(BAR);
        g.fillRoundedRectangle(r, 4.0f);
        g.setColour(col.withAlpha(0.6f));
        g.drawRoundedRectangle(r, 4.0f, 1.0f);
        char b[48];
        paramText(which(), proc.value(which()), b, sizeof b);
        g.setFont(F(1, 12.5f));
        g.setColour(col);
        g.drawFittedText(juce::String(b).toUpperCase(), r.reduced(9.0f, 0.0f).withTrimmedRight(14.0f).toNearestInt(), juce::Justification::centredLeft, 1,
                         0.8f);
        g.setColour(DIM);
        g.drawText(juce::String::charToString((juce::juce_wchar)0x25BE), r.removeFromRight(18.0f), juce::Justification::centred);
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        int p = which();
        if (e.mods.isPopupMenu() && swtd::MidiLearn::showMenu(*this, e, proc.param(p)))
            return;
        const auto &d = PARAMS[p];
        juce::PopupMenu m;
        for (int i = d.lo; i <= d.hi; i++)
            m.addItem(1 + i - d.lo, d.choice[i - d.lo], true, proc.value(p) == i);
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this), [sp = juce::Component::SafePointer<Drop>(this), p](int r) {
            if (sp != nullptr && r > 0)
                sp->proc.setValue(p, PARAMS[p].lo + r - 1);
        });
    }
};

/* --------------------------------------------------------------------------- the voice's wave --- */
struct WaveV : juce::Component, SV::Live {
    WaveV(StbProcessor &pr, int voice, juce::Colour c) : proc(pr), v(voice), col(c) { setInterceptsMouseClicks(false, false); }
    StbProcessor &proc;
    int v;
    juce::Colour col;
    int sig = -1;
    void poll() override
    {
        int s = 0;
        for (int k = 0; k < NVP - 1; k++)
            s = s * 131 + proc.value(vp(v, k));
        if (s != sig) {
            sig = s;
            repaint();
        }
    }
    void paint(juce::Graphics &g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour(BAR);
        g.fillRoundedRectangle(r, 4.0f);
        g.setColour(LINE);
        g.drawHorizontalLine((int)r.getCentreY(), r.getX() + 4, r.getRight() - 4);
        float odd = proc.value(vp(v, VP_ODD)) / 127.0f, even = proc.value(vp(v, VP_EVEN)) / 127.0f;
        int m = juce::jmin(partialsOf(proc.value(vp(v, VP_PART))), 80);
        float e = 1.0f - proc.value(vp(v, VP_TILT)) / 64.0f;
        bool mult = proc.value(vp(v, VP_MULT)) != 0;
        float oa = std::pow(odd, 1.3f), ea = std::pow(even, 1.3f);
        const int N = 120;
        std::vector<float> y(N);
        float pk = 1e-6f;
        for (int i = 0; i < N; i++) {
            float x = 2.0f * (float)i / (float)(N - 1), so = 0.0f, se = 0.0f;
            for (int k = 1; k <= m; k++) {
                float s = (k == 1 ? 1.0f : ((k & 1) ? oa : ea) * std::pow((float)k, -e)) * std::sin(juce::MathConstants<float>::twoPi * (float)k * x);
                if (k == 1) { so += s; se += s; } else if (k & 1) so += s; else se += s;
            }
            y[(size_t)i] = mult ? so * se : so + se - std::sin(juce::MathConstants<float>::twoPi * x);
            pk = juce::jmax(pk, std::abs(y[(size_t)i]));
        }
        juce::Path p;
        auto pr = r.reduced(6.0f, 8.0f);
        for (int i = 0; i < N; i++) {
            float px = pr.getX() + pr.getWidth() * (float)i / (float)(N - 1), py = pr.getCentreY() - y[(size_t)i] / pk * pr.getHeight() * 0.45f;
            if (i == 0) p.startNewSubPath(px, py); else p.lineTo(px, py);
        }
        g.setColour(col.withAlpha(0.25f));
        g.strokePath(p, juce::PathStrokeType(5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour(col);
        g.strokePath(p, juce::PathStrokeType(1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
};

/* --------------------------------------------------------------------------- an envelope curve --- */
struct EnvV : juce::Component, SV::Live {
    EnvV(StbProcessor &pr, int group, juce::Colour c) : proc(pr), gr(group), col(c) { setInterceptsMouseClicks(false, false); }
    StbProcessor &proc;
    int gr;
    juce::Colour col;
    int sig = -1;
    void poll() override
    {
        int s = 0;
        for (int k = 0; k < NEP; k++)
            s = s * 131 + proc.value(ep(gr, k));
        if (s != sig) {
            sig = s;
            repaint();
        }
    }
    void paint(juce::Graphics &g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour(BAR);
        g.fillRoundedRectangle(r, 4.0f);
        auto pr = r.reduced(6.0f, 7.0f);
        float v1 = proc.value(ep(gr, EP_1)) / 127.0f, v2 = proc.value(ep(gr, EP_2)) / 127.0f, v3 = proc.value(ep(gr, EP_3)) / 127.0f,
              v4 = proc.value(ep(gr, EP_4)) / 127.0f;
        juce::Path p;
        if (proc.value(ep(gr, EP_MODE)) == EM_ONESHOT) {
            float w = pr.getWidth(), a = w * 0.22f * v1 + 2.0f, d = w * 0.22f * v2 + 2.0f, s = w * 0.22f, rl = w * 0.28f * v4 + 2.0f;
            float x = pr.getX(), b = pr.getBottom(), t = pr.getY(), sy = b - (b - t) * v3;
            p.startNewSubPath(x, b);
            p.lineTo(x + a, t);
            p.quadraticTo(x + a + d * 0.3f, sy, x + a + d, sy);
            p.lineTo(x + a + d + s, sy);
            p.quadraticTo(x + a + d + s + rl * 0.3f, b, x + a + d + s + rl, b);
        } else {
            /* the cycle: the rate as waves, the depth as their swing, the fade as their way in */
            float cycles = 1.0f + 7.0f * v1;
            for (int i = 0; i <= 80; i++) {
                float x = (float)i / 80.0f, fin = juce::jlimit(0.0f, 1.0f, x / juce::jmax(0.05f, v3 * 0.8f));
                float c = 0.5f - 0.5f * std::cos(juce::MathConstants<float>::twoPi * cycles * x);
                float y = 1.0f - v4 * fin * c;
                float px = pr.getX() + pr.getWidth() * x, py = pr.getBottom() - pr.getHeight() * y;
                if (i == 0) p.startNewSubPath(px, py); else p.lineTo(px, py);
            }
        }
        g.setColour(col.withAlpha(0.25f));
        g.strokePath(p, juce::PathStrokeType(5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour(col);
        g.strokePath(p, juce::PathStrokeType(1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
};

/* ----------------------------------------------------------------------- a voice's level meter --- */
struct Meter : juce::Component, SV::Live {
    Meter(StbProcessor &pr, int voice, juce::Colour c) : proc(pr), v(voice), col(c) { setInterceptsMouseClicks(false, false); }
    StbProcessor &proc;
    int v;
    juce::Colour col;
    float shown = -1.0f;
    int note = -2;
    void poll() override
    {
        float l = juce::jlimit(0.0f, 1.0f, proc.voiceLevel[v].load() * 2.2f);
        int n = proc.voiceNote[v].load();
        if (std::abs(l - shown) > 0.01f || n != note) {
            shown = l;
            note = n;
            repaint();
        }
    }
    void paint(juce::Graphics &g) override
    {
        auto r = getLocalBounds().toFloat();
        auto txt = r.removeFromBottom(18.0f);
        auto bar = r.withSizeKeepingCentre(10.0f, r.getHeight());
        g.setColour(BAR);
        g.fillRoundedRectangle(bar, 3.0f);
        auto fill = bar.withTop(bar.getBottom() - bar.getHeight() * juce::jmax(0.0f, shown));
        g.setColour(col.withAlpha(0.25f));
        g.fillRoundedRectangle(fill.expanded(3.0f, 0.0f), 4.0f);
        g.setColour(col);
        g.fillRoundedRectangle(fill, 3.0f);
        g.setFont(F(3, 12.0f));
        g.setColour(note >= 0 ? col : DIM.withAlpha(0.5f));
        g.drawText(note >= 0 ? juce::MidiMessage::getMidiNoteName(note, true, true, 4) : juce::String("--"), txt, juce::Justification::centred);
    }
};

/* --------------------------------------------------------------------------- the balls' screen --- */
struct Balls : juce::Component, SV::Live {
    Balls(StbProcessor &pr, SV &s) : proc(pr), view(s) {}
    StbProcessor &proc;
    SV &view;
    void poll() override { repaint(); }
    void paint(juce::Graphics &g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour(BAR);
        g.fillRoundedRectangle(r, 5.0f);
        auto in = r.reduced(6.0f);
        float s = in.getWidth() / 250.0f;
        g.setColour(LINE);
        for (int k = 1; k < 10; k++) {
            g.drawVerticalLine((int)(in.getX() + k * 25 * s), in.getY(), in.getBottom());
            g.drawHorizontalLine((int)(in.getY() + k * 25 * s), in.getX(), in.getRight());
        }
        bool on = proc.value(P_PHYS_ON) != 0;
        for (int b = 0; b < NBALL; b++) {
            float x = in.getX() + proc.ballX[b].load() * s, y = in.getY() + proc.ballY[b].load() * s;
            float al = on && proc.value(bp(b, BP_RUN)) ? 1.0f : 0.3f;
            juce::ColourGradient gl(BALL[b].withAlpha(0.5f * al), x, y, BALL[b].withAlpha(0.0f), x + 15, y, true);
            g.setGradientFill(gl);
            g.fillEllipse(x - 15, y - 15, 30, 30);
            g.setColour(BALL[b].withAlpha(al));
            g.fillEllipse(x - 4.5f, y - 4.5f, 9, 9);
            if (b == view.ball)
                g.drawEllipse(x - 8.5f, y - 8.5f, 17, 17, 1.2f);
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        auto in = getLocalBounds().toFloat().reduced(6.0f);
        float s = in.getWidth() / 250.0f, bd = 1e9f;
        int best = -1;
        for (int b = 0; b < NBALL; b++) {
            float d = e.position.getDistanceFrom({in.getX() + proc.ballX[b].load() * s, in.getY() + proc.ballY[b].load() * s});
            if (d < bd) {
                bd = d;
                best = b;
            }
        }
        if (best >= 0 && bd < 26.0f)
            view.ball = best;
    }
};

/* the DSP modes' names follow the algorithm */
struct ModeName : SV::Live {
    ModeName(StbProcessor &pr, Pill *pp, int mm) : proc(pr), pl(pp), m(mm) {}
    StbProcessor &proc;
    Pill *pl;
    int m;
    void poll() override
    {
        juce::String t = juce::String(ALGO_MODE[proc.value(P_DSP_ALGO)][m]).toUpperCase();
        if (t != pl->text) {
            pl->text = t;
            pl->repaint();
        }
    }
};

const char *const ALGO_TEXT[NALGO] = {
    "A regenerating stereo delay up to 4 s. FLANGE sweeps the time, SMEAR lets it wander: the repeats bend.",
    "A 16-stage phaser. MODE: positive, negative or through-zero feedback.",
    "An 8-line FDN reverb, Hadamard mixed. WIDE, LARGE, or REVERSE: the tails swell in.",
    "The FDN with a frequency shifter in its loop: the tails climb, fall, or split.",
    "The phaser into seven nested all-passes: a gassy little room. MODE sets their sizes.",
    "A through-zero flanger: two taps against each other, a slow drift for stereo.",
    "A granular cloud from the last 4 s: density, size, pitch, how far back.",
    "A head scanning the last seconds, into an FDN: forward, pendulum or random jumps.",
    "Four all-passes swept by an LFO and by their own output. CHAOS when pushed.",
};
} // namespace

/* ================================================================================== the view === */
template <class T, class... A> T *SV::add(A &&...a)
{
    auto *c = new T(std::forward<A>(a)...);
    parts.emplace_back(c);
    addAndMakeVisible(c);
    if (auto *l = dynamic_cast<Live *>(c))
        live.push_back(l);
    return c;
}

void SV::programMenu(juce::Component &at)
{
    juce::PopupMenu m;
    int n = proc.programCount();
    for (int i = 0; i < n; i++)
        m.addItem(1 + i, juce::String(i + 1).paddedLeft('0', 3) + "  " + proc.getProgramName(i), true, proc.getCurrentProgram() == i);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&at), [sp = juce::Component::SafePointer<SV>(this)](int r) {
        if (sp != nullptr && r > 0)
            sp->proc.setCurrentProgram(r - 1);
    });
}

SV::StudioView(StbProcessor &p) : proc(p)
{
    setOpaque(true);
    auto knob = [this](float x, float y, float w, float h, ParamFn pf, juce::String name, juce::Colour c) {
        auto *k = add<Knob>(proc, std::move(pf), std::move(name), c);
        k->setBounds(juce::Rectangle<float>(x, y, w, h).toNearestInt());
        return k;
    };
    auto pill = [this](float x, float y, float w, float h, juce::String t, std::function<bool()> on, std::function<void()> click, juce::Colour c) {
        auto *b = add<Pill>(std::move(t), std::move(on), std::move(click), c);
        b->setBounds(juce::Rectangle<float>(x, y, w, h).toNearestInt());
        return b;
    };
    auto toggle = [this](int prm) { proc.setValue(prm, proc.value(prm) ? 0 : 1); };
    auto fixed = [](int prm) -> ParamFn { return [prm] { return prm; }; };

    /* ---- the top bar: the views, the program (click: the list), a hint */
    pill(250, 10, 90, 34, "PANEL", [] { return false; }, [this] { if (onPanel) onPanel(); }, CYAN);
    pill(346, 10, 90, 34, "STUDIO", [] { return true; }, [] {}, CYAN);
    auto *list = pill(448, 8, 344, 38, "", [] { return false; }, [] {}, CYAN);
    list->setAlpha(0.01f);   /* (the counter is painted below it; the click opens the list) */
    list->onClick = [this, list] { programMenu(*list); };
    pill(800, 10, 40, 34, juce::String::charToString((juce::juce_wchar)0x25C0), [] { return false; }, [this] {
        int n = proc.programCount();
        proc.setCurrentProgram((proc.getCurrentProgram() - 1 + n) % n);
    }, CYAN);
    pill(846, 10, 40, 34, juce::String::charToString((juce::juce_wchar)0x25B6), [] { return false; }, [this] {
        proc.setCurrentProgram((proc.getCurrentProgram() + 1) % proc.programCount());
    }, CYAN);

    /* ---- the six voices: channel strips */
    for (int v = 0; v < NVOICE; v++) {
        const float x = 12.0f + 120.0f * (float)v, w = 114.0f;
        const auto c = VOICE[v];
        cards.push_back({{x, 66, w, 684}, "", c});
        add<WaveV>(proc, v, c)->setBounds(juce::Rectangle<float>(x + 7, 96, w - 14, 74).toNearestInt());
        static const char *const nm[6] = {"Odd", "Even", "Partials", "Tilt", "Tune", "Octave"};
        for (int k = 0; k < 6; k++)
            knob(x + 4 + (float)(k % 2) * 53.0f, 178 + (float)(k / 2) * 84.0f, 53, 82, fixed(vp(v, k)), nm[k], c);
        pill(x + 7, 434, w - 14, 26, "MULTIPLY", [this, v] { return proc.value(vp(v, VP_MULT)) != 0; }, [=] { toggle(vp(v, VP_MULT)); }, c)->param =
            proc.param(vp(v, VP_MULT));
        for (int o = 0; o < NVOICE; o++) {
            auto *b = pill(x + 7 + (float)o * 16.7f, 488, 16, 22, juce::String(o + 1), [this, v, o] {
                return o == v || ((proc.value(vp(v, VP_LINK)) >> o) & 1);
            }, [this, v, o] {
                if (o != v)
                    proc.setValue(vp(v, VP_LINK), proc.value(vp(v, VP_LINK)) ^ (1 << o));
            }, o == v ? c.withAlpha(0.45f) : c);
            b->param = proc.param(vp(v, VP_LINK));
        }
        add<Meter>(proc, v, c)->setBounds(juce::Rectangle<float>(x + 7, 524, w - 14, 184).toNearestInt());
    }

    /* ---- the envelopes */
    cards.push_back({{738, 66, 274, 266}, "ENVELOPES", CYAN});
    for (int gr = 0; gr < 2; gr++) {
        const float x = 746.0f + 132.0f * (float)gr;
        const auto c = gr ? VOICE[3] : VOICE[0];
        pill(x, 96, 62, 22, "SHOT", [this, gr] { return proc.value(ep(gr, EP_MODE)) == EM_ONESHOT; }, [this, gr] { proc.setValue(ep(gr, EP_MODE), 0); }, c)
            ->param = proc.param(ep(gr, EP_MODE));
        pill(x + 64, 96, 62, 22, "CYCLE", [this, gr] { return proc.value(ep(gr, EP_MODE)) == EM_CYCLE; }, [this, gr] { proc.setValue(ep(gr, EP_MODE), 1); }, c)
            ->param = proc.param(ep(gr, EP_MODE));
        add<EnvV>(proc, gr, c)->setBounds(juce::Rectangle<float>(x, 122, 126, 52).toNearestInt());
        static const char *const n1[4] = {"Attack", "Decay", "Sustain", "Release"}, *const n2[4] = {"Rate", "Spread", "Fade", "Depth"};
        for (int k = 0; k < 4; k++) {
            auto *kn = knob(x + (float)(k % 2) * 63.0f, 178 + (float)(k / 2) * 76.0f, 63, 74, fixed(ep(gr, EP_1 + k)), n1[k], c);
            kn->labelFn = [this, gr, k] { return juce::String(proc.value(ep(gr, EP_MODE)) ? n2[k] : n1[k]); };
        }
    }

    /* ---- the DSP: the algorithm, its modes by name, its four by name, filter, mix */
    cards.push_back({{1022, 66, 466, 266}, "DSP CORE", CYAN});
    pill(1420, 68, 60, 24, "ON", [this] { return proc.value(P_DSP_ON) != 0; }, [=] { toggle(P_DSP_ON); }, CYAN)->param = proc.param(P_DSP_ON);
    add<Drop>(proc, fixed(P_DSP_ALGO), CYAN)->setBounds(1030, 96, 214, 28);
    for (int m = 0; m < 3; m++) {
        auto *b = pill(1250.0f + 78.0f * (float)m, 96, 76, 28, "", [this, m] { return proc.value(P_DSP_MODE) == m; }, [this, m] { proc.setValue(P_DSP_MODE, m); },
                       CYAN);
        b->param = proc.param(P_DSP_MODE);
        modes.push_back(std::make_unique<ModeName>(proc, b, m));
        live.push_back(modes.back().get());
        modes.back()->poll();
    }
    for (int k = 0; k < 6; k++) {
        int prm = k < 4 ? P_DSP_1 + k : k == 4 ? P_DSP_FILTER : P_DSP_MIX;
        auto *kn = knob(1030.0f + 75.5f * (float)k, 138, 75, 110, fixed(prm), k == 4 ? "Filter" : k == 5 ? "Mix" : "", CYAN);
        if (k < 4)
            kn->labelFn = [this, k] { return juce::String(ALGO_SLIDER[proc.value(P_DSP_ALGO)][k]); };
    }

    /* ---- PHYSICS: the screen, ON and SPEED, the ball tabs and the picked ball's every setting */
    cards.push_back({{738, 342, 512, 408}, "PHYSICS", CYAN});
    pill(1180, 344, 60, 24, "ON", [this] { return proc.value(P_PHYS_ON) != 0; }, [=] { toggle(P_PHYS_ON); }, CYAN)->param = proc.param(P_PHYS_ON);
    add<Balls>(proc, *this)->setBounds(748, 374, 204, 204);
    knob(800, 588, 100, 92, fixed(P_PHYS_SPEED), "Speed", CYAN);
    for (int b = 0; b < NBALL; b++)
        pill(964.0f + 55.0f * (float)b, 374, 53, 26, juce::String(b + 1).paddedLeft('0', 2), [this, b] { return ball == b; }, [this, b] { ball = b; },
             BALL[b]);
    auto bpf = [this](int k) -> ParamFn { return [this, k] { return bp(ball, k); }; };
    pill(964, 410, 70, 28, "RUN", [this] { return proc.value(bp(ball, BP_RUN)) != 0; }, [this] {
        proc.setValue(bp(ball, BP_RUN), proc.value(bp(ball, BP_RUN)) ? 0 : 1);
    }, CYAN);
    add<Drop>(proc, bpf(BP_DEST), CYAN)->setBounds(1038, 410, 202, 28);
    static const char *const wv[3] = {"SIN", "SQR", "TRI"};
    for (int ax = 0; ax < 2; ax++) {
        const float x = 964.0f + 140.0f * (float)ax;
        const int W0 = ax ? BP_YW : BP_XW;
        for (int k = 0; k < 3; k++)
            pill(x + 45.0f * (float)k, 474, 44, 22, wv[k], [this, W0, k] { return proc.value(bp(ball, W0)) == k; }, [this, W0, k] {
                proc.setValue(bp(ball, W0), k);
            }, CYAN);
        static const char *const an[3] = {"Amp", "Freq", "Phase"};
        for (int k = 0; k < 3; k++)
            knob(x + 45.0f * (float)k, 500, 45, 74, bpf(W0 + 1 + k), an[k], CYAN);
    }
    knob(964, 612, 56, 74, bpf(BP_DEPTH), "Depth", CYAN);
    pill(1024, 628, 70, 24, "MAGNET", [this] { return proc.value(bp(ball, BP_MAG)) != 0; }, [this] {
        proc.setValue(bp(ball, BP_MAG), proc.value(bp(ball, BP_MAG)) ? 0 : 1);
    }, CYAN);
    knob(1096, 612, 48, 74, bpf(BP_MSTR), "Pull", CYAN);
    knob(1144, 612, 48, 74, bpf(BP_MX), "X", CYAN);
    knob(1192, 612, 48, 74, bpf(BP_MY), "Y", CYAN);

    /* ---- GLOBAL */
    cards.push_back({{1260, 342, 228, 408}, "GLOBAL", CYAN});
    for (int l = 0; l < 3; l++)
        knob(1266.0f + 72.0f * (float)l, 372, 72, 80, fixed(P_LOC_A + l), juce::String("Loc ") + (char)('A' + l), CYAN);
    knob(1266, 460, 76, 84, fixed(P_MORPH), "Morph", VOICE[2]);
    pill(1346, 464, 66, 24, juce::CharPointer_UTF8("CAPT \xce\xb1"), [this] { return proc.currentProgram().seq.have[0] != 0; }, [this] {
        proc.command(StbProcessor::C_MORPH, 0);
    }, VOICE[2]);
    pill(1414, 464, 66, 24, juce::CharPointer_UTF8("CAPT \xce\xb2"), [this] { return proc.currentProgram().seq.have[1] != 0; }, [this] {
        proc.command(StbProcessor::C_MORPH, 1);
    }, VOICE[2]);
    pill(1346, 494, 134, 24, "MORPH ON", [this] { return proc.value(P_MORPH_ON) != 0; }, [=] { toggle(P_MORPH_ON); }, VOICE[2])->param =
        proc.param(P_MORPH_ON);
    pill(1346, 522, 134, 24, "HARMONIC LOCK", [this] { return proc.value(P_LOCK) != 0; }, [=] { toggle(P_LOCK); }, CYAN)->param = proc.param(P_LOCK);
    static const char *const as[3] = {"POLY", "ROBIN", "CHAN"};
    for (int m = 0; m < 3; m++)
        pill(1268.0f + 71.0f * (float)m, 558, 70, 24, as[m], [this, m] { return proc.value(P_ASSIGN) == m; }, [this, m] { proc.setValue(P_ASSIGN, m); },
             CYAN)->param = proc.param(P_ASSIGN);
    pill(1268, 586, 212, 24, "KEEP PITCH ON DICE", [this] { return proc.value(P_KEEP_PITCH) != 0; }, [=] { toggle(P_KEEP_PITCH); }, CYAN)->param =
        proc.param(P_KEEP_PITCH);
    knob(1264, 640, 56, 84, fixed(P_VEL), "Velocity", CYAN);
    knob(1320, 640, 56, 84, fixed(P_PB_RANGE), "Bend", CYAN);
    knob(1376, 640, 56, 84, fixed(P_GLIDE), "Glide", CYAN);
    knob(1432, 640, 56, 84, fixed(P_VOLUME), "Volume", CYAN);
    startTimerHz(24);
}

void SV::timerCallback()
{
    if (!isVisible())
        return;
    for (auto *l : live)
        l->poll();
    if (proc.getCurrentProgram() != shownProgram || proc.edited() != shownEdited) {
        shownProgram = proc.getCurrentProgram();
        shownEdited = proc.edited();
        repaint(0, 0, getWidth(), 56);
        repaint(0, 680, 740, 80);
    }
}

swtd::Found SV::tipAt(juce::Component &c)
{
    if (auto *k = dynamic_cast<Knob *>(&c)) {
        int p = k->which();
        return {p >= 0 ? proc.param(p) : nullptr, juce::String(p >= 0 ? PARAMS[p].name : "").toUpperCase()};
    }
    if (auto *d = dynamic_cast<Drop *>(&c))
        return {proc.param(d->which()), juce::String(PARAMS[d->which()].name).toUpperCase()};
    if (auto *pl = dynamic_cast<Pill *>(&c))
        return {pl->param, pl->text};
    return {};
}

void SV::paint(juce::Graphics &g)
{
    g.fillAll(BG);
    /* the top bar */
    g.setColour(BAR);
    g.fillRect(0, 0, getWidth(), 54);
    g.setColour(TXT);
    g.setFont(F(4, 20.0f));
    g.drawText("STABLO 9000", juce::Rectangle<float>(18, 10, 220, 34), juce::Justification::centredLeft);
    /* the program, as D4WN's counter */
    auto lcd = juce::Rectangle<float>(448, 8, 344, 38);
    g.setColour(juce::Colour(0xff08090b));
    g.fillRoundedRectangle(lcd, 4.0f);
    g.setColour(LINE);
    g.drawRoundedRectangle(lcd, 4.0f, 1.0f);
    g.setFont(F(3, 20.0f));
    g.setColour(CYAN.withAlpha(0.3f));
    g.drawText(juce::String(proc.getCurrentProgram() + 1).paddedLeft('0', 3), lcd.reduced(12, 0).translated(0, 1), juce::Justification::centredLeft);
    g.setColour(CYAN);
    g.drawText(juce::String(proc.getCurrentProgram() + 1).paddedLeft('0', 3), lcd.reduced(12, 0), juce::Justification::centredLeft);
    g.setFont(F(1, 16.0f));
    g.drawText(proc.programName() + (proc.edited() ? " *" : ""), lcd.reduced(70, 0), juce::Justification::centredLeft);
    g.setFont(F(0, 11.5f));
    g.setColour(DIM);
    g.drawText(juce::CharPointer_UTF8("drag \xc2\xb7 double-click: default \xc2\xb7 right-click: MIDI learn \xc2\xb7 shift: fine"),
               juce::Rectangle<float>(900, 10, 580, 34), juce::Justification::centredRight);
    /* D4WN's line under the bar: the voices' colours */
    juce::ColourGradient line(VOICE[0], 0, 0, VOICE[5], (float)getWidth(), 0, false);
    for (int v = 1; v < NVOICE - 1; v++)
        line.addColour((double)v / (NVOICE - 1), VOICE[v]);
    g.setGradientFill(line);
    g.fillRect(0.0f, 54.0f, (float)getWidth(), 2.5f);
    /* the cards */
    for (auto &c : cards) {
        g.setColour(CARD);
        g.fillRoundedRectangle(c.r, 5.0f);
        g.setColour(LINE);
        g.drawRoundedRectangle(c.r, 5.0f, 1.0f);
        g.setColour(c.c);
        g.fillRect(c.r.getX() + 1, c.r.getY(), c.r.getWidth() - 2, 2.5f);
        if (c.title.isNotEmpty()) {
            g.setFont(F(2, 12.5f));
            g.setColour(TXT);
            g.drawText(c.title, c.r.withHeight(28.0f).reduced(10.0f, 0.0f).translated(0, 2), juce::Justification::centredLeft);
        }
    }
    /* the voice strips' names, their envelope, LINK, and D4WN's coloured footers (the partials) */
    for (int v = 0; v < NVOICE; v++) {
        auto r = cards[(size_t)v].r;
        g.setFont(F(2, 13.0f));
        g.setColour(VOICE[v]);
        g.drawText("VOICE " + juce::String(v + 1), r.withHeight(26.0f).reduced(8.0f, 0.0f).translated(0, 3), juce::Justification::centredLeft);
        g.setFont(F(0, 10.5f));
        g.setColour(DIM);
        g.drawText(v < 3 ? "ENV 1-3" : "ENV 4-6", r.withHeight(26.0f).reduced(8.0f, 0.0f).translated(0, 3), juce::Justification::centredRight);
        g.drawText("LINK", juce::Rectangle<float>(r.getX() + 8, 466, 60, 18), juce::Justification::centredLeft);
        auto foot = juce::Rectangle<float>(r.getX(), r.getBottom() - 30, r.getWidth(), 30);
        g.setColour(VOICE[v]);
        g.fillRoundedRectangle(foot, 4.0f);
        g.setColour(juce::Colour(0xff06080a));
        g.setFont(F(2, 12.5f));
        char b[24];
        paramText(vp(v, VP_PART), proc.value(vp(v, VP_PART)), b, sizeof b);
        g.drawText(juce::String(b) + " PARTIALS", foot, juce::Justification::centred);
    }
    /* the envelopes' columns, the algorithm in words, the ball editor's headings */
    g.setFont(F(0, 11.0f));
    g.setColour(DIM);
    g.drawText("VOICES 1-3", juce::Rectangle<float>(746, 72, 126, 20), juce::Justification::centredRight);
    g.drawText("VOICES 4-6", juce::Rectangle<float>(878, 72, 126, 20), juce::Justification::centredRight);
    g.setFont(F(0, 12.0f));
    g.drawFittedText(ALGO_TEXT[proc.value(P_DSP_ALGO)], juce::Rectangle<int>(1032, 262, 446, 54), juce::Justification::centredLeft, 2, 0.9f);
    g.setFont(F(0, 11.0f));
    g.drawText("X AXIS", juce::Rectangle<float>(964, 452, 130, 18), juce::Justification::centredLeft);
    g.drawText("Y AXIS", juce::Rectangle<float>(1104, 452, 130, 18), juce::Justification::centredLeft);
    g.drawText("TARGET", juce::Rectangle<float>(1040, 438, 100, 14), juce::Justification::centredLeft);
}

void SV::paintOverChildren(juce::Graphics &g)
{
    /* the picked ball's colour along the editor's edge */
    g.setColour(BALL[ball]);
    g.fillRoundedRectangle(958, 408, 3, 280, 1.5f);
}
