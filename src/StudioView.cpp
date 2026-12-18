/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz */
#include "StudioView.h"
#include "PluginEditor.h"

using namespace f5;

namespace
{
const juce::Colour BG(0xff141617), CARD(0xff1c1f21), TRACK(0xff0b0c0d), TEXT(0xffe6e1d3), DIM(0xff8d8a80);
}

/* one parameter: its name, a bar, its value */
struct StudioView::Bar : public juce::Component
{
    Bar(StbProcessor &pr, int param, juce::String name, juce::Colour c) : proc(pr), p(param), label(std::move(name)), col(c) {}
    StbProcessor &proc;
    int p;
    juce::String label;
    juce::Colour col;
    int shown = -99999;
    void poll()
    {
        int v = proc.value(p);
        if (v != shown) {
            shown = v;
            repaint();
        }
    }
    void paint(juce::Graphics &g) override
    {
        auto r = getLocalBounds().toFloat();
        const auto &d = PARAMS[p];
        int v = proc.value(p);
        char b[48];
        paramText(p, v, b, sizeof b);
        g.setFont(stbui::font(0, 11.5f));
        auto top = r.removeFromTop(14.0f);
        /* the value on the right, the name in what is left (never under the value) */
        float vw = juce::GlyphArrangement::getStringWidth(g.getCurrentFont(), b) + 6.0f;
        g.setColour(TEXT);
        g.drawText(b, top, juce::Justification::centredRight, true);
        g.setColour(DIM);
        g.drawFittedText(label, top.withTrimmedRight(vw).toNearestInt(), juce::Justification::centredLeft, 1, 0.75f);
        auto bar = r.reduced(0.0f, 2.0f);
        g.setColour(TRACK);
        g.fillRoundedRectangle(bar, 2.5f);
        float frac = (float)(v - d.lo) / (float)juce::jmax(1, d.hi - d.lo);
        bool centred = d.lo < 0 && d.hi > 0;
        if (centred) {
            float z = bar.getX() + bar.getWidth() * (float)(-d.lo) / (float)(d.hi - d.lo), x = bar.getX() + bar.getWidth() * frac;
            g.setColour(col.withAlpha(0.85f));
            g.fillRoundedRectangle(juce::Rectangle<float>(juce::jmin(z, x), bar.getY(), std::abs(x - z) + 1.0f, bar.getHeight()), 2.0f);
        } else {
            g.setColour(col.withAlpha(0.85f));
            g.fillRoundedRectangle(bar.withWidth(juce::jmax(2.0f, bar.getWidth() * frac)), 2.5f);
        }
    }
    void setFrom(float x)
    {
        const auto &d = PARAMS[p];
        if (d.hi - d.lo <= 1 && (d.kind == K_ONOFF))
            return;
        float frac = juce::jlimit(0.0f, 1.0f, x / (float)getWidth());
        proc.setValue(p, d.lo + (int)std::lround(frac * (float)(d.hi - d.lo)));
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu() && swtd::MidiLearn::showMenu(*this, e, proc.param(p)))
            return;
        const auto &d = PARAMS[p];
        if (d.kind == K_ONOFF) {
            proc.setValue(p, proc.value(p) ? 0 : 1);
            return;
        }
        if (d.kind == K_CHOICE || d.kind == K_MASK) {
            juce::PopupMenu m;
            if (d.kind == K_MASK) {
                int mask = proc.value(p);
                for (int i = 0; i < NVOICE; i++)
                    m.addItem(1 + i, "Voice " + juce::String(i + 1), true, (mask >> i) & 1);
            } else
                for (int i = d.lo; i <= d.hi; i++)
                    m.addItem(1 + i - d.lo, d.choice[i - d.lo], true, proc.value(p) == i);
            m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this), [sp = juce::Component::SafePointer<Bar>(this), mask = d.kind == K_MASK](int r) {
                if (sp == nullptr || r == 0)
                    return;
                const auto &dd = PARAMS[sp->p];
                if (mask)
                    sp->proc.setValue(sp->p, sp->proc.value(sp->p) ^ (1 << (r - 1)));
                else
                    sp->proc.setValue(sp->p, dd.lo + r - 1);
            });
            return;
        }
        setFrom(e.position.x);
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (!e.mods.isPopupMenu() && PARAMS[p].kind != K_CHOICE && PARAMS[p].kind != K_MASK)
            setFrom(e.position.x);
    }
    void mouseDoubleClick(const juce::MouseEvent &) override { proc.setValue(p, PARAMS[p].def); }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) override
    {
        proc.setValue(p, proc.value(p) + (w.deltaY > 0 ? 1 : -1));
    }
};

StudioView::StudioView(StbProcessor &p) : proc(p)
{
    setOpaque(true);
    const float W = 1500.0f, top = 58.0f, bh = 30.0f, gap = 6.0f;
    auto col = juce::Colour(0xff2f9e8f);
    auto addBar = [this](int param, juce::String name, juce::Colour c, juce::Rectangle<float> r) {
        auto *b = new Bar(proc, param, std::move(name), c);
        bars.emplace_back(b);
        addAndMakeVisible(b);
        b->setBounds(r.toNearestInt());
    };
    /* the voices: six columns */
    static const char *const vn[NVP] = {"Odd", "Even", "Partials", "Tilt", "Tuning", "Octave", "Multiply", "Link"};
    float x = 20.0f, cw = 118.0f;
    groups.push_back({{x - 8, top - 30, cw * 6 + 8 * 5 + 16, (bh + gap) * NVP + 40}, "VOICES"});
    for (int v = 0; v < NVOICE; v++) {
        float cx = x + (cw + 8.0f) * (float)v;
        for (int k = 0; k < NVP; k++)
            addBar(vp(v, k), juce::String(v + 1) + " " + vn[k], col, {cx, top + (bh + gap) * (float)k, cw, bh});
    }
    /* the envelopes, the locations, the rest */
    float x2 = x + (cw + 8.0f) * 6 + 24.0f, cw2 = 150.0f;
    static const char *const en[NEP] = {"Mode", "Attack / Rate", "Decay / Spread", "Sustain / Fade", "Release / Depth"};
    groups.push_back({{x2 - 8, top - 30, cw2 * 2 + 24, (bh + gap) * NVP + 40}, "ENVELOPES  1-3 / 4-6"});
    for (int g = 0; g < 2; g++)
        for (int k = 0; k < NEP; k++)
            addBar(ep(g, k), en[k], juce::Colour(0xffe0b050), {x2 + (cw2 + 8.0f) * (float)g, top + (bh + gap) * (float)k, cw2, bh});
    const int rest[] = {P_LOC_A, P_LOC_B, P_LOC_C, P_MORPH, P_MORPH_ON, P_LOCK};
    for (int i = 0; i < 6; i++)
        addBar(rest[i], PARAMS[rest[i]].name, juce::Colour(0xffc08cff), {x2 + (cw2 + 8.0f) * (float)(i % 2), top + (bh + gap) * (float)(5 + i / 2), cw2, bh});
    float x3 = x2 + cw2 * 2 + 40.0f, cw3 = 1500.0f - 20.0f - x3;
    groups.push_back({{x3 - 8, top - 30, cw3 + 16, (bh + gap) * NVP + 40}, "PLAY"});
    const int play[] = {P_ASSIGN, P_KEEP_PITCH, P_VEL, P_PB_RANGE, P_GLIDE, P_VOLUME};
    for (int i = 0; i < 6; i++)
        addBar(play[i], PARAMS[play[i]].name, juce::Colour(0xff6fe3ff), {x3, top + (bh + gap) * (float)i, cw3, bh});

    /* the DSP and the balls */
    float top2 = top + (bh + gap) * NVP + 52.0f;
    const int dsp[] = {P_DSP_ON, P_DSP_ALGO, P_DSP_MODE, P_DSP_1, P_DSP_2, P_DSP_3, P_DSP_4, P_DSP_FILTER, P_DSP_MIX};
    groups.push_back({{x - 8, top2 - 30, cw * 2 + 24, (bh + gap) * 9 + 40}, "DSP CORE"});
    for (int i = 0; i < 9; i++)
        addBar(dsp[i], PARAMS[dsp[i]].name, juce::Colour(0xff6dff9a), {x + (cw + 8.0f) * (float)(i % 2), top2 + (bh + gap) * (float)(i / 2), cw, bh});
    float xb = x + (cw + 8.0f) * 2 + 32.0f, cwb = (W - 20.0f - xb - 8.0f * 5) / 6.0f;
    groups.push_back({{xb - 8, top2 - 30, W - 20.0f - xb + 16, (bh + gap) * 9 + 40}, "PHYSICS"});
    addBar(P_PHYS_ON, "Physics On", juce::Colour(0xffffffff), {xb, top2, cwb, bh});
    addBar(P_PHYS_SPEED, "Speed", juce::Colour(0xffffffff), {xb, top2 + (bh + gap), cwb, bh});
    static const char *const bn[NBP] = {"Run", "Target", "Depth", "X Wave", "X Amp", "X Freq", "X Phase", "Y Wave", "Y Amp", "Y Freq", "Y Phase",
                                        "Magnet", "Magnet Pull", "Magnet X", "Magnet Y"};
    static const juce::uint32 bc[NBALL] = {0xffc08cff, 0xff8ca6ff, 0xff6cffbf, 0xffffb35a, 0xffff74a6};
    float rowH = (bh + gap) * 9.0f / 8.0f;
    for (int b = 0; b < NBALL; b++) {
        float bx = xb + (cwb + 8.0f) * (float)(b + 1);
        for (int k = 0; k < NBP; k++) {
            int half = k < 8 ? 0 : 1;
            float w2 = (cwb - 4.0f) * 0.5f;
            juce::Rectangle<float> r(bx + half * (w2 + 4.0f), top2 + rowH * (float)(k < 8 ? k : k - 8), half ? w2 : w2, bh);
            addBar(bp(b, k), juce::String(b + 1) + " " + bn[k], juce::Colour(bc[b]), r);
        }
    }
    back.onClick = [this] {
        if (onPanel)
            onPanel();
    };
    back.setColour(juce::TextButton::buttonColourId, CARD);
    back.setColour(juce::TextButton::textColourOffId, TEXT);
    addAndMakeVisible(back);
    back.setBounds(1500 - 110, 12, 90, 26);
    startTimerHz(15);
}

void StudioView::timerCallback()
{
    if (!isVisible())
        return;
    for (auto &b : bars)
        static_cast<Bar *>(b.get())->poll();
}

swtd::Found StudioView::tipAt(juce::Component &c)
{
    if (auto *b = dynamic_cast<Bar *>(&c))
        return {proc.param(b->p), juce::String(PARAMS[b->p].name).toUpperCase()};
    return {};
}

void StudioView::paint(juce::Graphics &g)
{
    g.fillAll(BG);
    g.setColour(TEXT);
    g.setFont(stbui::font(4, 18.0f));
    g.drawText("STABLO 9000  -  STUDIO", juce::Rectangle<float>(20, 8, 600, 30), juce::Justification::centredLeft);
    for (auto &gr : groups) {
        g.setColour(CARD);
        g.fillRoundedRectangle(gr.r, 6.0f);
        g.setColour(DIM);
        g.setFont(stbui::font(2, 12.0f));
        g.drawText(gr.title, gr.r.withHeight(22.0f).translated(10.0f, 3.0f), juce::Justification::centredLeft);
    }
}
