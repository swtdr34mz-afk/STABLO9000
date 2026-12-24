/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz */
#include "PluginEditor.h"
#include "../common/SwtdGrip.h"
#include "WindowSize.h"
#include "PanelDialog.h"
#include "StudioView.h"
#include "GestureMenu.h"
#include <BinaryData.h>
#include <cmath>
#include "../common/SwtdPicture.h"

using namespace f5;
using Panel = StbPanel;

/* ===================================================================================== the look === */
namespace stbui
{
/* the finish: graphite or bone, the player's choice (FINISH on the panel); the last one chosen is the start for a new
 * instance (kept beside the window's size) */
static juce::File finishFile() { return winsize::file("STABLO9000").getSiblingFile("finish.txt"); }
int &finish()
{
    static int f = finishFile().existsAsFile() && finishFile().loadFileAsString().trim() == "bone" ? 1 : 0;
    return f;
}
void setFinish(int f)
{
    finish() = f ? 1 : 0;
    finishFile().getParentDirectory().createDirectory();
    finishFile().replaceWithText(f ? "bone" : "graphite");
}
const Palette &pal()
{
    static const Palette dark{juce::Colour(0xff2a2b2c), juce::Colour(0xffe2dccb), juce::Colour(0xffa9a493),
                              juce::Colour(0xff2f9e8f), juce::Colour(0xff17574f), juce::Colour(0xff050807),
                              juce::Colour(0xff44ead2), juce::Colour(0xff0b0c0d), true};
    static const Palette bone{juce::Colour(0xffd9d3c3), juce::Colour(0xff17171a), juce::Colour(0xff55534c),
                              juce::Colour(0xff2f9e8f), juce::Colour(0xff17574f), juce::Colour(0xff050807),
                              juce::Colour(0xff44ead2), juce::Colour(0xff121314), false};
    return finish() == 0 ? dark : bone;
}

Fonts::Fonts()
{
    semi = juce::Typeface::createSystemTypefaceFor(BinaryData::FiraSansSemiBold_ttf, BinaryData::FiraSansSemiBold_ttfSize);
    bold = juce::Typeface::createSystemTypefaceFor(BinaryData::FiraSansBold_ttf, BinaryData::FiraSansBold_ttfSize);
    xbold = juce::Typeface::createSystemTypefaceFor(BinaryData::FiraSansExtraBold_ttf, BinaryData::FiraSansExtraBold_ttfSize);
    mono = juce::Typeface::createSystemTypefaceFor(BinaryData::AnonymousProBold_ttf, BinaryData::AnonymousProBold_ttfSize);
    wide = juce::Typeface::createSystemTypefaceFor(BinaryData::KronaOneRegular_ttf, BinaryData::KronaOneRegular_ttfSize);
}

juce::Font font(int face, float size)
{
    juce::SharedResourcePointer<Fonts> f;
    juce::Typeface::Ptr t = face == 0 ? f->semi : face == 1 ? f->bold : face == 2 ? f->xbold : face == 3 ? f->mono : f->wide;
    return juce::Font(juce::FontOptions(t).withHeight(size));
}

/* a small, steady random for each part (by where it sits): no two knobs or caps alike */
static float jitter(float x, float y, int k)
{
    uint32_t h = (uint32_t)(x * 73.0f) * 2654435761u ^ (uint32_t)(y * 97.0f) * 40503u ^ (uint32_t)k * 2246822519u;
    h ^= h >> 15;
    h *= 2246822519u;
    h ^= h >> 13;
    return (float)(h & 0xffff) / 65535.0f;
}


/* glass over a screen: the lamp (up left) mirrored softly - a window of light without edges, a broad streak across, the top
 * a little brighter, at the bottom the bezel's shadow. k: how strong (small displays less) */
static void glass(juce::Graphics &g, juce::Rectangle<float> r, float corner, float k = 1.0f)
{
    juce::Graphics::ScopedSaveState ss(g);
    juce::Path clip;
    clip.addRoundedRectangle(r, corner);
    g.reduceClipRegion(clip);
    juce::ColourGradient top(juce::Colours::white.withAlpha(0.07f * k), r.getX(), r.getY(), juce::Colours::white.withAlpha(0.0f), r.getX(),
                             r.getY() + r.getHeight() * 0.55f, false);
    g.setGradientFill(top);
    g.fillRect(r);
    /* the window: a soft shape, stacked faint so its edge melts away */
    auto win = juce::Rectangle<float>(r.getX() + r.getWidth() * 0.07f, r.getY() + r.getHeight() * 0.06f, r.getWidth() * 0.30f, r.getHeight() * 0.36f);
    for (int i = 0; i < 9; i++) {
        g.setColour(juce::Colours::white.withAlpha(0.010f * k));
        g.fillRoundedRectangle(win.reduced((float)i * juce::jmin(win.getWidth(), win.getHeight()) * 0.045f), 6.0f + (float)i);
    }
    /* the streak: a broad soft band, corner to corner */
    juce::ColourGradient band(juce::Colours::white.withAlpha(0.0f), r.getX(), r.getY(), juce::Colours::white.withAlpha(0.0f), r.getRight(),
                              r.getBottom(), false);
    band.addColour(0.36, juce::Colours::white.withAlpha(0.0f));
    band.addColour(0.47, juce::Colours::white.withAlpha(0.045f * k));
    band.addColour(0.53, juce::Colours::white.withAlpha(0.055f * k));
    band.addColour(0.66, juce::Colours::white.withAlpha(0.0f));
    g.setGradientFill(band);
    g.fillRect(r);
    /* the bezel's shadow on the glass: the bottom and the left edge a little darker */
    juce::ColourGradient sh(juce::Colours::black.withAlpha(0.0f), r.getX(), r.getBottom() - juce::jmin(16.0f, r.getHeight() * 0.3f),
                            juce::Colours::black.withAlpha(0.35f), r.getX(), r.getBottom(), false);
    g.setGradientFill(sh);
    g.fillRect(r);
    juce::ColourGradient sl(juce::Colours::black.withAlpha(0.22f), r.getX(), r.getY(), juce::Colours::black.withAlpha(0.0f), r.getX() + 6.0f, r.getY(), false);
    g.setGradientFill(sl);
    g.fillRect(r);
}

static void text(juce::Graphics &g, const juce::String &t, float cx, float y, float size, int face, juce::Colour c,
                 std::vector<juce::Rectangle<float>> *boxes = nullptr)
{
    auto f = font(face, size);
    float w = juce::GlyphArrangement::getStringWidth(f, t);
    juce::Rectangle<float> r(cx - w * 0.5f - 2.0f, y - size * 0.5f - 1.0f, w + 4.0f, size + 2.0f);
    g.setColour(c);
    g.setFont(f);
    g.drawText(t, r, juce::Justification::centred, false);
    if (boxes != nullptr)
        boxes->push_back(r.reduced(2.0f, 1.0f));
}
} // namespace stbui
using namespace stbui;

/* ===================================================================================== the layout === */
namespace Lay
{
/* the top band */
constexpr float EX0 = 40, EY0 = 40, EX1 = 345, EY1 = 350;                 /* "execute." */
constexpr float SEG1X = 62, SEG2X = 198, SEGY = 82, SEGW = 124, SEGH = 48;
constexpr float NAMEX = 86, NAMEY = 144, NAMEW = 210, NAMEH = 26;
constexpr float DATAX = 104, DATAY = 246, DATAR = 30;
constexpr float MAX = 212, MBX = 284, MROW = 230, LROW = 300;               /* MORPH a / b, LOCK / DICE */
constexpr float LOOPX = 82, LOOPY = 318;
constexpr float VX0 = 412, VDX = 62, VSELY = 96, VMULY = 312;              /* the voices */
constexpr float SPX = 430, SPY = 206;                                       /* the spiral */
constexpr float WVX = 524, WVY = 150, WVW = 202, WVH = 112;                 /* the wave preview */
constexpr float PX = 800, PY = 48, PS = 250;                                /* the physics screen */
constexpr float BALLX0 = 814, BALLDX = 44, BALLY = 334;
constexpr float SPDX = 1100, SPDY = 330, PONX = 1036;
constexpr float RX0 = 1125;                                                 /* the right block */
constexpr float LOCX[3] = {1192, 1298, 1404}, LOCY = 156, LOCR = 25;
constexpr float ACTY = 66;                                                    /* voice activity: over the voice keys */
constexpr float ASGX = 470, ASGLED0 = 518;                                  /* ASSIGN: on the bottom row */
constexpr float DSEGX = 1140, DSEGY = 252, DSEGW = 56, DSEGH = 48;
constexpr float ALGX = 1210, ALGY = 263, ALGW = 254, ALGH = 26;
constexpr float DMX[3] = {1236, 1294, 1352}, DMY = 336, DONX = 1432;
constexpr float DIV = 384;                                                  /* the line between the bands */
/* the bottom band: three banks of sliders */
constexpr float SLY = 432, SLH = 222, SLDX = 66, LABY = 676;
constexpr float ENVX0 = 82, HARX0 = 432, DSPX0 = 900;
constexpr float MORX = 1356, MORY = 478, VOLY = 596, KR = 27, JACKX = 1436;
constexpr float GRPY = 718, GRP1X = 70, GRP2X = 176, CYCX = 300;
constexpr float FINX = 1182, STUX = 1236, PHOX = 1290, BTNY = 712;
constexpr float GESX0 = 712, GESDX = 48;                                    /* GESTURE: four lanes, on the bottom row */
constexpr float BNCX = 934, HITX = 990, HITLED0 = 1028, SYNX = 1112;         /* BOUNCE, what a hit does, SYNC */
} // namespace Lay

/* ===================================================================================== the parts === */
namespace
{
juce::RangedAudioParameter *paramOf(Panel &p, int i) { return i >= 0 && i < NPARAM ? p.proc.param(i) : nullptr; }

/* the parameter and every voice's that LINK makes follow it: what a control moves */
std::vector<juce::RangedAudioParameter *> linkedTo(Panel &pn, int p)
{
    std::vector<juce::RangedAudioParameter *> v{paramOf(pn, p)};
    if (p >= P_V1 && p < P_E1) {
        const int voice = (p - P_V1) / NVP, k = (p - P_V1) % NVP;
        if (k != VP_LINK)
            for (int o = 0, mask = pn.proc.value(vp(voice, VP_LINK)); o < NVOICE; o++)
                if (o != voice && ((mask >> o) & 1))
                    v.push_back(paramOf(pn, vp(o, k)));
    }
    return v;
}

/* a value into the parameter, and into every voice that LINK makes follow it */
void setLinked(Panel &pn, int p, int v)
{
    pn.proc.setValue(p, v);
    pn.touch(p);
    if (p >= P_V1 && p < P_E1) {
        int voice = (p - P_V1) / NVP, k = (p - P_V1) % NVP;
        if (k == VP_LINK)
            return;
        int mask = pn.proc.value(vp(voice, VP_LINK));
        for (int o = 0; o < NVOICE; o++)
            if (o != voice && ((mask >> o) & 1))
                pn.proc.setValue(vp(o, k), v);
    }
}

/* ----------------------------------------------------------------------------------- a knob --- */
/* a black knurled knob with a white line (the Programma's), or the endless DATA encoder (onTurn) */
class Knob : public juce::Component, public Panel::Live
{
public:
    Knob(Panel &pn, int param, float radius, juce::String name) : panel(pn), p(param), r(radius), label(std::move(name)) {}
    std::function<void(int)> onTurn;
    void poll() override
    {
        float v = onTurn ? turns : (float)panel.proc.value(p);
        if (v != shown) {
            shown = v;
            repaint();
        }
    }
    swtd::Found tip() const { return {onTurn ? nullptr : paramOf(panel, p), label}; }
    void paint(juce::Graphics &g) override
    {
        auto c = getLocalBounds().toFloat().getCentre();
        const auto gl = pal().glow();
        const float pi = juce::MathConstants<float>::pi;
        float frac = 0.5f, zero = 0.0f;
        if (!onTurn && p >= 0) {
            const auto &d = PARAMS[p];
            frac = (float)(panel.proc.value(p) - d.lo) / (float)juce::jmax(1, d.hi - d.lo);
            zero = d.lo < 0 ? (float)(-d.lo) / (float)(d.hi - d.lo) : (d.kind == K_PAN ? 0.5f : 0.0f);
        } else
            frac = 0.5f + turns * 0.04f;
        float ang = pi * (-0.75f + 1.5f * frac);
        float jx = jitter(getX(), getY(), 1), jy = jitter(getX(), getY(), 2);
        /* the value ring: a dark track, the value lit in the one colour (from zero for the centred ones) */
        float rr = r + 5.0f;
        {
            juce::Path track;
            track.addCentredArc(c.x, c.y, rr, rr, 0.0f, -0.75f * pi, 0.75f * pi, true);
            g.setColour(juce::Colours::black.withAlpha(pal().dark ? 0.5f : 0.22f));
            g.strokePath(track, juce::PathStrokeType(2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            if (!onTurn) {
                float a0 = pi * (-0.75f + 1.5f * zero), a1 = ang;
                if (std::abs(a1 - a0) > 0.01f) {
                    juce::Path val;
                    val.addCentredArc(c.x, c.y, rr, rr, 0.0f, juce::jmin(a0, a1), juce::jmax(a0, a1), true);
                    g.setColour(gl.withAlpha(0.22f));
                    g.strokePath(val, juce::PathStrokeType(6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                    g.setColour(gl);
                    g.strokePath(val, juce::PathStrokeType(2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                }
            } else
                for (int i = 0; i < 24; i++) {   /* DATA: endless - its dots turn with it */
                    float a = turns * 0.26f + (float)i / 24.0f * 2.0f * pi;
                    g.setColour(gl.withAlpha(i % 6 == 0 ? 0.7f : 0.18f));
                    g.fillEllipse(c.x + std::sin(a) * rr - 1.2f, c.y - std::cos(a) * rr - 1.2f, 2.4f, 2.4f);
                }
        }
        /* its shadow (inside the part) */
        g.setColour(juce::Colours::black.withAlpha(0.35f));
        g.fillEllipse(c.x - r + 1.5f, c.y - r + 3.0f, 2 * r, 2 * r);
        /* the body: black satin, a fine knurl on the side */
        juce::ColourGradient body(juce::Colour(0xff34363a), c.x - r * 0.6f, c.y - r * 0.8f, juce::Colour(0xff050506), c.x + r * 0.5f, c.y + r, true);
        g.setGradientFill(body);
        g.fillEllipse(c.x - r, c.y - r, 2 * r, 2 * r);
        for (int i = 0; i < 48; i++) {
            float a = jx * 0.3f + (float)i / 48.0f * 2.0f * pi;
            float lit = 0.5f + 0.5f * std::cos(a + 2.3f);
            g.setColour(juce::Colours::white.withAlpha(0.025f + 0.07f * lit));
            g.drawLine(c.x + std::cos(a) * r * 0.86f, c.y + std::sin(a) * r * 0.86f, c.x + std::cos(a) * r * 0.99f, c.y + std::sin(a) * r * 0.99f, 0.8f);
        }
        /* the top: a machined aluminium disc, its brushing catching the lamp up left */
        float tr = r * 0.66f;
        juce::ColourGradient face(juce::Colour(0xffb9bcc0), c.x - tr * 0.7f, c.y - tr * 0.7f, juce::Colour(0xff55595e), c.x + tr * 0.7f, c.y + tr * 0.8f, false);
        g.setGradientFill(face);
        g.fillEllipse(c.x - tr, c.y - tr, 2 * tr, 2 * tr);
        for (int i = 0; i < 36; i++) {   /* the radial brushing: a soft fan of light, brightest toward the lamp */
            float a = (float)i / 36.0f * 2.0f * pi;
            float l = std::pow(0.5f + 0.5f * std::cos(a + 2.35f), 3.0f);
            g.setColour(juce::Colours::white.withAlpha(0.10f * l));
            g.drawLine(c.x, c.y, c.x + std::cos(a) * tr, c.y + std::sin(a) * tr, 1.6f);
        }
        g.setColour(juce::Colours::white.withAlpha(0.05f + 0.05f * jy));   /* worn where the fingers go */
        g.fillEllipse(c.x - tr * 0.5f, c.y - tr * 0.55f, tr * 0.9f, tr * 0.6f);
        g.setColour(juce::Colours::black.withAlpha(0.7f));
        g.drawEllipse(c.x - tr, c.y - tr, 2 * tr, 2 * tr, 1.0f);
        g.setColour(juce::Colours::white.withAlpha(0.35f));
        juce::Path rimLight;
        rimLight.addCentredArc(c.x, c.y, tr - 0.7f, tr - 0.7f, 0.0f, -2.3f, -0.7f, true);
        g.strokePath(rimLight, juce::PathStrokeType(0.9f));
        /* the line: a dark notch across the disc, white on the black ring */
        float a = ang - juce::MathConstants<float>::halfPi;
        g.setColour(juce::Colour(0xff15171a));
        g.drawLine(c.x + std::cos(a) * tr * 0.15f, c.y + std::sin(a) * tr * 0.15f, c.x + std::cos(a) * tr * 0.92f, c.y + std::sin(a) * tr * 0.92f,
                   juce::jmax(1.6f, r * 0.08f));
        g.setColour(juce::Colour(0xfff1eee6).withAlpha(0.92f - 0.1f * jy));
        g.drawLine(c.x + std::cos(a) * r * 0.70f, c.y + std::sin(a) * r * 0.70f, c.x + std::cos(a) * r * 0.97f, c.y + std::sin(a) * r * 0.97f,
                   juce::jmax(2.0f, r * 0.1f));
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (!onTurn && e.mods.isPopupMenu() && swtd::MidiLearn::showMenu(*this, e, paramOf(panel, p)))
            return;
        start = onTurn ? 0 : panel.proc.value(p);
        acc = 0.0f;
        if (onTurn)
            return;
        panel.touch(p);
        for (auto *q : linkedTo(panel, p))   /* (one gesture from the press to the release) */
            grip.add(q);
    }
    void mouseUp(const juce::MouseEvent &) override { grip.letGo(); }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu())
            return;
        float dy = (float)-e.getDistanceFromDragStartY();
        if (onTurn) {
            float steps = dy / 18.0f;
            int whole = (int)steps - (int)acc;
            if (whole != 0) {
                acc += (float)whole;
                turns += (float)whole;
                onTurn(whole);
            }
            return;
        }
        const auto &d = PARAMS[p];
        float range = (float)(d.hi - d.lo);
        float per = (e.mods.isShiftDown() ? 600.0f : 180.0f);
        int v = juce::jlimit(d.lo, d.hi, (int)std::lround((float)start + dy / per * range));
        if (v != panel.proc.value(p))
            setLinked(panel, p, v);
    }
    void mouseDoubleClick(const juce::MouseEvent &) override
    {
        if (!onTurn)
            setLinked(panel, p, PARAMS[p].def);
    }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) override
    {
        const int d = swtd::wheelSteps(this, w);
        if (d == 0)
            return;
        if (onTurn) {
            turns += (float)d;
            onTurn(d);
            return;
        }
        for (auto *q : linkedTo(panel, p))
            swtd::gestureTouch(this, q);
        setLinked(panel, p, juce::jlimit(PARAMS[p].lo, PARAMS[p].hi, panel.proc.value(p) + d));
    }

private:
    swtd::Grip grip;
    Panel &panel;
    int p;
    float r;
    juce::String label;
    float shown = -1e9f, turns = 0.0f, acc = 0.0f;
    int start = 0;
};

/* --------------------------------------------------------------------------------- a fader --- */
/* a fader in its slot (the slot is printed on the panel): the Programma's teal cap. param(): which (the HARMONICS
 * faders follow the chosen voice, the ENVELOPE faders the chosen envelope) */
class Fader : public juce::Component, public Panel::Live
{
public:
    Fader(Panel &pn, std::function<int()> param, std::function<juce::String()> name) : panel(pn), which(std::move(param)), label(std::move(name)) {}
    static constexpr float CAPW = 32.0f, CAPH = 15.0f;
    void poll() override
    {
        int p = which();
        int v = p >= 0 ? panel.proc.value(p) : 0;
        if (p != shownP || v != shownV) {
            shownP = p;
            shownV = v;
            repaint();
        }
    }
    swtd::Found tip() const { return {paramOf(panel, which()), label()}; }
    float travel() const { return (float)getHeight() - CAPH - 4.0f; }
    void paint(juce::Graphics &g) override
    {
        int p = which();
        if (p < 0)
            return;
        const auto &d = PARAMS[p];
        const auto gl = pal().glow();
        float frac = (float)(panel.proc.value(p) - d.lo) / (float)juce::jmax(1, d.hi - d.lo);
        float zero = d.lo < 0 ? (float)(-d.lo) / (float)(d.hi - d.lo) : 0.0f;
        float cx = (float)getWidth() * 0.5f;
        float yTop = 2.0f + CAPH * 0.5f, yBot = 2.0f + travel() + CAPH * 0.5f;
        float y = 2.0f + travel() * (1.0f - frac);
        float jx = jitter(getX(), 0, 3), jy = jitter(getX(), 0, 4);
        /* the slot: a dark groove, its inner shadow; inside it the value as a thin line of light */
        juce::Rectangle<float> slot(cx - 3.2f, yTop - 6.0f, 6.4f, yBot - yTop + 12.0f);
        g.setColour(juce::Colour(0xff030303));
        g.fillRoundedRectangle(slot, 3.2f);
        g.setColour(juce::Colours::white.withAlpha(pal().dark ? 0.07f : 0.3f));
        g.drawLine(slot.getRight() + 0.6f, slot.getY() + 3.0f, slot.getRight() + 0.6f, slot.getBottom() - 3.0f, 0.8f);
        float yz = yBot - (yBot - yTop) * zero, yc = y + CAPH * 0.5f;
        if (std::abs(yc - yz) > 0.5f) {
            juce::Rectangle<float> fill(cx - 1.1f, juce::jmin(yz, yc), 2.2f, std::abs(yz - yc));
            g.setColour(gl.withAlpha(0.18f));
            g.fillRoundedRectangle(fill.expanded(2.2f, 0.0f), 2.0f);
            g.setColour(gl.withAlpha(0.9f));
            g.fillRoundedRectangle(fill, 1.1f);
        }
        /* the cap: anodised graphite, a chamfer that catches the lamp, two grip grooves, a light pipe across */
        juce::Rectangle<float> cap(cx - CAPW * 0.5f + (jx - 0.5f) * 1.6f, y + (jy - 0.5f) * 2.0f, CAPW, CAPH);
        /* no cap sits like the other: a hair of tilt on its stem */
        juce::Graphics::ScopedSaveState tilt(g);
        g.addTransform(juce::AffineTransform::rotation((jitter(getX(), 0, 9) - 0.5f) * 0.06f, cap.getCentreX(), cap.getCentreY()));
        g.setColour(juce::Colours::black.withAlpha(0.45f));
        g.fillRoundedRectangle(cap.translated(1.5f, 3.0f).expanded(0.5f), 3.5f);
        juce::ColourGradient body(juce::Colour(0xff3a3e44), cap.getX(), cap.getY(), juce::Colour(0xff101215), cap.getX(), cap.getBottom(), false);
        body.addColour(0.5, juce::Colour(0xff23262a));
        g.setGradientFill(body);
        g.fillRoundedRectangle(cap, 3.0f);
        g.setColour(juce::Colours::white.withAlpha(0.28f));
        g.drawLine(cap.getX() + 2.5f, cap.getY() + 0.8f, cap.getRight() - 2.5f, cap.getY() + 0.8f, 0.9f);
        g.setColour(juce::Colours::black.withAlpha(0.55f));
        for (float gy : {cap.getY() + 3.6f, cap.getBottom() - 3.6f})
            g.drawLine(cap.getX() + 4.0f, gy, cap.getRight() - 4.0f, gy, 0.8f);
        g.setColour(juce::Colours::white.withAlpha(0.06f));
        for (float gy : {cap.getY() + 4.4f, cap.getBottom() - 2.8f})
            g.drawLine(cap.getX() + 4.0f, gy, cap.getRight() - 4.0f, gy, 0.6f);
        float my = cap.getCentreY();
        g.setColour(gl.withAlpha(0.28f));
        g.fillRoundedRectangle(cap.getX() + 2.0f, my - 2.2f, CAPW - 4.0f, 4.4f, 2.0f);
        g.setColour(gl.brighter(0.4f));
        g.fillRoundedRectangle(cap.getX() + 3.0f, my - 0.8f, CAPW - 6.0f, 1.6f, 0.8f);
        /* a little wear: the thumb's gloss, dust in the far grooves */
        g.setColour(juce::Colours::white.withAlpha(0.05f + 0.05f * jy));
        g.fillEllipse(cap.getX() + 6.0f + 8.0f * jx, cap.getY() + 1.8f, 10.0f, 3.0f);
        g.setColour(juce::Colour(0xffd8d0bc).withAlpha(0.14f + 0.1f * jx));
        g.fillEllipse(cap.getRight() - 6.0f, cap.getBottom() - 4.2f, 2.0f, 1.2f);
        g.setColour(juce::Colours::black.withAlpha(0.8f));
        g.drawRoundedRectangle(cap, 3.0f, 0.8f);
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        int p = which();
        if (p < 0)
            return;
        if (e.mods.isPopupMenu() && swtd::MidiLearn::showMenu(*this, e, paramOf(panel, p)))
            return;
        panel.touch(p);
        for (auto *q : linkedTo(panel, p))
            grip.add(q);
        set(e.position.y - CAPH * 0.5f, e.mods.isShiftDown());
    }
    void mouseUp(const juce::MouseEvent &) override { grip.letGo(); }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (!e.mods.isPopupMenu())
            set(e.position.y - CAPH * 0.5f, e.mods.isShiftDown());
    }
    void mouseDoubleClick(const juce::MouseEvent &) override
    {
        int p = which();
        if (p >= 0)
            setLinked(panel, p, PARAMS[p].def);
    }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) override
    {
        int p = which();
        const int d = swtd::wheelSteps(this, w);
        if (p < 0 || d == 0)
            return;
        for (auto *q : linkedTo(panel, p))
            swtd::gestureTouch(this, q);
        setLinked(panel, p, juce::jlimit(PARAMS[p].lo, PARAMS[p].hi, panel.proc.value(p) + d));
    }

private:
    swtd::Grip grip;
    void set(float y, bool fine)
    {
        int p = which();
        const auto &d = PARAMS[p];
        float frac = juce::jlimit(0.0f, 1.0f, 1.0f - (y - 2.0f) / travel());
        int v = d.lo + (int)std::lround(frac * (float)(d.hi - d.lo));
        if (fine)
            v = (panel.proc.value(p) + v) / 2;
        if (v != panel.proc.value(p))
            setLinked(panel, p, v);
    }
    Panel &panel;
    std::function<int()> which;
    std::function<juce::String()> label;
    int shownP = -2, shownV = -1;
};

/* ------------------------------------------------------------------------------- a button --- */
/* a small round black push button (the Programma's), or the red LOOP */
class Btn : public juce::Component, public Panel::Live
{
public:
    Btn(juce::String name, std::function<void()> click, bool red = false) : label(std::move(name)), onClick(std::move(click)), isRed(red) {}
    std::function<void(const juce::MouseEvent &)> onRight;
    std::function<float()> lit;                    /* (its light: 0..1, lit from inside) */
    juce::String glyph;                            /* (printed on the key: an arrow) */
    float kw = 30.0f, kh = 19.0f;                  /* the key's size (the box leaves room for its glow) */
    juce::RangedAudioParameter *param = nullptr;   /* (the tooltip's and the right click's, if it is one) */
    void poll() override
    {
        float v = lit ? lit() : 0.0f;
        if (std::fabs(v - shown) > 0.02f) {
            shown = v;
            repaint();
        }
    }
    swtd::Found tip() const { return {param, label}; }
    void paint(juce::Graphics &g) override
    {
        auto c = getLocalBounds().toFloat().getCentre();
        float jx = jitter(getX(), getY(), 5), jy = jitter(getX(), getY(), 6);
        float push = down ? 0.7f : 0.0f;
        /* each key sits a hair off true, as real ones do */
        juce::Rectangle<float> key(c.x - kw * 0.5f + (jx - 0.5f) * 0.8f, c.y - kh * 0.5f + (jy - 0.5f) * 0.6f + push, kw, kh);
        float v = juce::jlimit(0.0f, 1.0f, shown);
        const auto gl = pal().glow();
        /* the light on the panel around it (inside the part's box) */
        if (v > 0.01f) {
            juce::ColourGradient halo(gl.withAlpha(0.30f * v), key.getCentreX(), key.getCentreY(), gl.withAlpha(0.0f), key.getCentreX() + kw * 0.5f + 7.0f,
                                      key.getCentreY(), true);
            g.setGradientFill(halo);
            g.fillRoundedRectangle(key.expanded(6.5f), 8.0f);
        }
        /* the well in the panel and the key's shadow */
        g.setColour(juce::Colours::black.withAlpha(0.55f));
        g.fillRoundedRectangle(key.expanded(1.6f).translated(0.0f, 0.8f - push), 5.0f);
        /* the rubber: satin, a little lighter on top; LOOP's red */
        auto base = isRed ? juce::Colour(0xff8e1a12) : juce::Colour(0xff1c1e21);
        juce::ColourGradient body(base.brighter(0.35f), key.getX(), key.getY(), base.darker(0.45f), key.getX(), key.getBottom(), false);
        g.setGradientFill(body);
        g.fillRoundedRectangle(key, 4.0f);
        if (v > 0.01f) {
            /* lit from inside: the middle brightest, deeper toward the edge */
            juce::ColourGradient in(gl.brighter(0.6f).withAlpha(0.95f * v), key.getCentreX(), key.getCentreY(), gl.withAlpha(0.35f * v), key.getRight(),
                                    key.getCentreY(), true);
            g.setGradientFill(in);
            g.fillRoundedRectangle(key.reduced(1.2f), 3.2f);
        }
        /* the fine grain of the rubber, the edge that catches the lamp, the thumb's shine in the middle */
        juce::Random rd((juce::int64)(getX() * 7 + getY() * 13));
        for (int i = 0; i < 26; i++) {
            g.setColour(juce::Colours::white.withAlpha(0.035f));
            g.fillRect(key.getX() + 2.0f + rd.nextFloat() * (kw - 4.0f), key.getY() + 2.0f + rd.nextFloat() * (kh - 4.0f), 0.8f, 0.8f);
        }
        g.setColour(juce::Colours::white.withAlpha(0.20f));
        g.drawLine(key.getX() + 3.0f, key.getY() + 0.9f, key.getRight() - 3.0f, key.getY() + 0.9f, 0.9f);
        g.setColour(juce::Colours::white.withAlpha(0.04f + 0.05f * jx));
        g.fillEllipse(key.getCentreX() - kw * 0.25f, key.getCentreY() - kh * 0.2f, kw * 0.5f, kh * 0.32f);
        g.setColour(juce::Colours::black.withAlpha(0.7f));
        g.drawRoundedRectangle(key, 4.0f, 0.8f);
        if (glyph.isNotEmpty()) {
            g.setColour(juce::Colour(0xffe8e4da).withAlpha(0.75f));
            g.setFont(font(1, kh * 0.5f));
            g.drawText(glyph, key, juce::Justification::centred);
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu()) {
            if (onRight)
                onRight(e);
            else if (param != nullptr)
                swtd::MidiLearn::showMenu(*this, e, param);
            return;
        }
        down = true;
        repaint();
    }
    void mouseUp(const juce::MouseEvent &e) override
    {
        if (!down)
            return;
        down = false;
        repaint();
        if (getLocalBounds().contains(e.getPosition()) && onClick)
            onClick();
    }

private:
    juce::String label;
    std::function<void()> onClick;
    bool isRed, down = false;
    float shown = -1.0f;
};

/* --------------------------------------------------------------------------------- an LED --- */
/* a small LED with its glow (inside its box): lit() 0..1, colour() its colour */
class Led : public juce::Component, public Panel::Live
{
public:
    Led(std::function<float()> l, juce::Colour) : lit(std::move(l)), col(pal().glow()) { setInterceptsMouseClicks(false, false); }
    std::function<float()> litFn() const { return lit; }
    std::function<juce::Colour()> colourFn;
    void poll() override
    {
        float v = lit();
        if (std::fabs(v - shown) > 0.02f) {
            shown = v;
            repaint();
        }
    }
    void paint(juce::Graphics &g) override
    {
        auto c = getLocalBounds().toFloat().getCentre();
        float v = juce::jlimit(0.0f, 1.0f, shown);
        auto cc = colourFn ? colourFn() : pal().glow();
        float R = (float)getWidth() * 0.5f;
        if (v > 0.01f) {
            juce::ColourGradient glow(cc.withAlpha(0.55f * v), c.x, c.y, cc.withAlpha(0.0f), c.x + R, c.y, true);
            g.setGradientFill(glow);
            g.fillEllipse(c.x - R, c.y - R, 2 * R, 2 * R);
        }
        float r = 3.6f;
        g.setColour(juce::Colours::black.withAlpha(0.7f));
        g.fillEllipse(c.x - r - 1.0f, c.y - r - 1.0f, 2 * r + 2.0f, 2 * r + 2.0f);
        auto off = cc.withMultipliedSaturation(0.35f).withMultipliedBrightness(0.28f);
        g.setColour(off.interpolatedWith(cc, v));
        g.fillEllipse(c.x - r, c.y - r, 2 * r, 2 * r);
        g.setColour(juce::Colours::white.withAlpha(0.25f + 0.6f * v));
        g.fillEllipse(c.x - r * 0.15f - 1.4f, c.y - r * 0.25f - 1.4f, 2.6f, 2.0f);
    }

private:
    std::function<float()> lit;
    juce::Colour col;
    float shown = -1.0f;
};

/* ------------------------------------------------------------------------ a 7-segment display --- */
class Seg : public juce::Component, public Panel::Live
{
public:
    Seg(std::function<juce::String()> t, int nDigits) : txt(std::move(t)), n(nDigits) {}
    std::function<void(const juce::MouseEvent &)> onClick;
    void poll() override
    {
        auto t = txt();
        if (t != shown) {
            shown = t;
            repaint();
        }
    }
    static int mask(juce::juce_wchar ch)
    {
        switch (juce::CharacterFunctions::toUpperCase(ch)) {
        case '0': return 0x3f; case '1': return 0x06; case '2': return 0x5b; case '3': return 0x4f; case '4': return 0x66;
        case '5': return 0x6d; case '6': return 0x7d; case '7': return 0x07; case '8': return 0x7f; case '9': return 0x6f;
        case 'A': return 0x77; case 'B': return 0x7c; case 'C': return 0x39; case 'D': return 0x5e; case 'E': return 0x79;
        case 'F': return 0x71; case 'H': return 0x76; case 'L': return 0x38; case 'P': return 0x73; case 'R': return 0x50;
        case 'T': return 0x78; case 'U': return 0x3e; case 'N': return 0x54; case 'O': return 0x5c; case '-': return 0x40;
        case '_': return 0x08; case 'S': return 0x6d; case 'Y': return 0x6e;
        default: return 0;
        }
    }
    void paint(juce::Graphics &g) override
    {
        auto r = getLocalBounds().toFloat();
        /* the bezel and the smoked glass */
        g.setColour(pal().bezel);
        g.fillRoundedRectangle(r, 4.0f);
        auto in = r.reduced(4.0f);
        g.setColour(pal().glass);
        g.fillRoundedRectangle(in, 2.5f);
        float dw = in.getWidth() / (float)n, h = in.getHeight() * 0.72f, w = dw * 0.56f;
        auto on = pal().glow(), off = pal().glow().withAlpha(0.06f);
        juce::String s = shown.paddedLeft(' ', n).substring(shown.length() > n ? shown.length() - n : 0);
        for (int i = 0; i < n; i++) {
            int m = mask(s[i]);
            float x = in.getX() + dw * (float)i + (dw - w) * 0.5f + 1.0f, y = in.getY() + (in.getHeight() - h) * 0.5f;
            for (int k = 0; k < 7; k++)
                segment(g, k, x, y, w, h, (m >> k) & 1 ? on : off, (m >> k) & 1);
        }
        /* the glass's soft reflection: brighter at the top, no hard edges */
        glass(g, in, 2.5f, 0.8f);
    }
    swtd::Found tip() const { return {nullptr, tipLabel}; }
    juce::String tipLabel;
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (onClick)
            onClick(e);
    }

private:
    static void segment(juce::Graphics &g, int k, float x, float y, float w, float h, juce::Colour c, bool lit)
    {
        float t = w * 0.17f, hh = h * 0.5f, sl = w * 0.1f;   /* thickness, half height, slant */
        juce::Rectangle<float> r;
        switch (k) {
        case 0: r = {x + t * 0.6f, y, w - t * 1.2f, t}; break;
        case 1: r = {x + w - t, y + t * 0.5f, t, hh - t * 0.5f}; break;
        case 2: r = {x + w - t, y + hh + t * 0.2f, t, hh - t * 0.6f}; break;
        case 3: r = {x + t * 0.6f, y + h - t, w - t * 1.2f, t}; break;
        case 4: r = {x, y + hh + t * 0.2f, t, hh - t * 0.6f}; break;
        case 5: r = {x, y + t * 0.5f, t, hh - t * 0.5f}; break;
        default: r = {x + t * 0.6f, y + hh - t * 0.5f, w - t * 1.2f, t}; break;
        }
        float skew = sl * (1.0f - (r.getCentreY() - y) / h);
        r = r.translated(skew, 0.0f);
        if (lit) {
            g.setColour(c.withAlpha(0.18f));
            g.fillRoundedRectangle(r.expanded(2.2f), t);
            g.setColour(c.withAlpha(0.35f));
            g.fillRoundedRectangle(r.expanded(1.0f), t * 0.7f);
        }
        g.setColour(lit ? c.brighter(0.25f) : c);
        g.fillRoundedRectangle(r, t * 0.45f);
    }
    std::function<juce::String()> txt;
    juce::String shown = "?";
    int n;
};

/* -------------------------------------------------------------------------------- a strip --- */
/* a line of text: on green phosphor behind glass (the program's name, the algorithm), or printed ink (the labels
 * that follow the chosen voice, envelope or algorithm) */
class Strip : public juce::Component, public Panel::Live
{
public:
    Strip(std::function<juce::String()> t, bool lcdStyle, float size) : txt(std::move(t)), lcd(lcdStyle), sz(size)
    {
        setInterceptsMouseClicks(lcd, false);
    }
    std::function<void(const juce::MouseEvent &)> onClick;
    juce::String tipLabel;
    swtd::Found tip() const { return {nullptr, tipLabel}; }
    void poll() override
    {
        auto t = txt();
        if (t != shown) {
            shown = t;
            repaint();
        }
    }
    void paint(juce::Graphics &g) override
    {
        auto r = getLocalBounds().toFloat();
        if (lcd) {
            g.setColour(pal().bezel);
            g.fillRoundedRectangle(r, 3.5f);
            auto in = r.reduced(3.0f);
            g.setColour(pal().glass);
            g.fillRoundedRectangle(in, 2.0f);
            g.setFont(font(3, sz));
            g.setColour(pal().phosphor.withAlpha(0.28f));
            g.drawText(shown, in.translated(0.0f, 0.6f).reduced(6.0f, 0.0f), juce::Justification::centredLeft, true);
            g.setColour(pal().phosphor);
            g.drawText(shown, in.reduced(6.0f, 0.0f), juce::Justification::centredLeft, true);
            glass(g, in, 2.0f, 0.7f);
        } else {
            auto f = font(1, sz);
            float w = juce::GlyphArrangement::getStringWidth(f, shown);
            float sx = juce::jmin(1.0f, (r.getWidth() - 2.0f) / juce::jmax(1.0f, w));   /* long names: a little narrower, never cut */
            g.setFont(f.withHorizontalScale(juce::jmax(0.8f, sx)));
            g.setColour(pal().ink);
            g.drawText(shown, r, juce::Justification::centred, false);
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (onClick)
            onClick(e);
    }

private:
    std::function<juce::String()> txt;
    juce::String shown = "?";
    bool lcd;
    float sz;
};

/* ------------------------------------------------------------------------- the wave preview --- */
/* the chosen voice's wave, worked out from its sliders (as the Programma app's preview): the odd part, the even part
 * and the sum (or, with MULTIPLY, the product), and under it the first partials as a comb */
class Wave : public juce::Component, public Panel::Live
{
public:
    explicit Wave(Panel &pn) : panel(pn) {}
    swtd::Found tip() const { return {nullptr, "WAVE PREVIEW"}; }
    void poll() override
    {
        int v = panel.voice, sig = v;
        for (int k = 0; k < NVP - 1; k++)
            sig = sig * 131 + panel.proc.value(vp(v, k));
        auto q = panel.proc.seqCopy();
        if (!dragging) {
            drawOn = q.drawOn[v] != 0;
            std::memcpy(dr, q.draw[v], sizeof dr);
        }
        sig = sig * 3 + (drawOn ? 1 : 0);
        for (int k = 0; k < NDRAW; k++)
            sig = sig * 31 + dr[k];
        if (sig != shown) {
            shown = sig;
            repaint();
        }
    }
    void paint(juce::Graphics &g) override
    {
        auto all = getLocalBounds().toFloat();
        g.setColour(pal().bezel);
        g.fillRoundedRectangle(all, 5.0f);
        auto r = all.reduced(5.0f);
        g.setColour(juce::Colour(0xff06100e));
        g.fillRoundedRectangle(r, 2.5f);
        const int v = panel.voice;
        float odd = panel.proc.value(vp(v, VP_ODD)) / 127.0f, even = panel.proc.value(vp(v, VP_EVEN)) / 127.0f;
        int m = juce::jmin(partialsOf(panel.proc.value(vp(v, VP_PART))), 96);
        float e = 1.0f - panel.proc.value(vp(v, VP_TILT)) / 64.0f;
        bool mult = panel.proc.value(vp(v, VP_MULT)) != 0;
        float oa = std::pow(odd, 1.3f), ea = std::pow(even, 1.3f);
        std::vector<float> amp((size_t)m + 1, 0.0f);
        if (m >= 1)
            amp[1] = 1.0f;
        for (int k = 2; k <= m; k++)
            amp[(size_t)k] = ((k & 1) ? oa : ea) * std::pow((float)k, -e);
        if (drawOn) {
            /* HARMONIC DRAW: the first 48 as drawn */
            m = juce::jmax(m, NDRAW);
            amp.resize((size_t)m + 1, 0.0f);
            for (int k = 1; k <= NDRAW; k++) {
                float a = dr[k - 1] / 255.0f;
                amp[(size_t)k] = a * a;
            }
        }
        /* two cycles across the screen */
        const int N = 220;
        std::vector<float> wo(N), we(N), w(N);
        float pk = 1e-6f, po = 1e-6f, pe = 1e-6f;
        for (int i = 0; i < N; i++) {
            float x = 2.0f * (float)i / (float)(N - 1);
            float so = 0.0f, se = 0.0f;
            for (int k = 1; k <= m; k++) {
                float s = amp[(size_t)k] * std::sin(juce::MathConstants<float>::twoPi * (float)k * x);
                if (k == 1) { so += s; se += s; }
                else if (k & 1) so += s;
                else se += s;
            }
            wo[(size_t)i] = so;
            we[(size_t)i] = se;
            w[(size_t)i] = mult ? so * se : so + se - std::sin(juce::MathConstants<float>::twoPi * x);
            pk = juce::jmax(pk, std::abs(w[(size_t)i]));
            po = juce::jmax(po, std::abs(so));
            pe = juce::jmax(pe, std::abs(se));
        }
        auto plot = r.withTrimmedBottom(20.0f).reduced(6.0f, 6.0f);
        if (drawOn) {
            /* the bars to draw on, the wave faint over them */
            auto ba = barArea();
            float bw = ba.getWidth() / (float)NDRAW;
            for (int k = 0; k < NDRAW; k++) {
                float h = ba.getHeight() * dr[k] / 255.0f;
                auto bar = juce::Rectangle<float>(ba.getX() + bw * (float)k + 0.4f, ba.getBottom() - juce::jmax(1.0f, h), juce::jmax(1.0f, bw - 1.0f),
                                                  juce::jmax(1.0f, h));
                g.setColour(pal().phosphor.withAlpha(((k + 1) & 1) ? 0.55f : 0.32f));
                g.fillRect(bar);
                g.setColour(pal().phosphor.withAlpha(0.95f));
                g.fillRect(bar.withHeight(1.2f));
            }
        }
        g.setColour(juce::Colour(0xff4ce8b4).withAlpha(0.08f));
        g.drawHorizontalLine((int)plot.getCentreY(), plot.getX(), plot.getRight());
        g.drawVerticalLine((int)plot.getCentreX(), plot.getY(), plot.getBottom());
        auto line = [&](const std::vector<float> &y, float peak, juce::Colour c, float th) {
            juce::Path p;
            for (int i = 0; i < N; i++) {
                float px = plot.getX() + plot.getWidth() * (float)i / (float)(N - 1);
                float py = plot.getCentreY() - y[(size_t)i] / peak * plot.getHeight() * 0.45f;
                if (i == 0) p.startNewSubPath(px, py); else p.lineTo(px, py);
            }
            g.setColour(c.withAlpha(c.getFloatAlpha() * 0.35f));
            g.strokePath(p, juce::PathStrokeType(th + 2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour(c);
            g.strokePath(p, juce::PathStrokeType(th, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        };
        if (!drawOn) {
            line(wo, po, juce::Colour(0xffc08cff).withAlpha(0.45f), 0.8f);
            line(we, pe, juce::Colour(0xffe8e2ff).withAlpha(0.35f), 0.8f);
        }
        line(w, pk, drawOn ? juce::Colour(0xffe8e2ff).withAlpha(0.32f) : pal().phosphor, drawOn ? 0.8f : 1.3f);
        /* the comb: the first 48 partials */
        auto comb = r.removeFromBottom(18.0f).reduced(6.0f, 3.0f);
        float maxA = 1.0f;
        int nb = 48;
        float bw = comb.getWidth() / (float)nb;
        for (int k = 1; k <= nb; k++) {
            float a = k <= m ? amp[(size_t)k] / maxA : 0.0f;
            float h = comb.getHeight() * juce::jlimit(0.0f, 1.0f, std::sqrt(a));
            g.setColour(((k & 1) ? juce::Colour(0xffc08cff) : juce::Colour(0xffe8e2ff)).withAlpha(k <= m ? 0.75f : 0.12f));
            g.fillRect(comb.getX() + bw * (float)(k - 1) + 0.5f, comb.getBottom() - juce::jmax(1.0f, h), juce::jmax(1.0f, bw - 1.2f), juce::jmax(1.0f, h));
        }
        g.setFont(font(3, 10.0f));
        g.setColour(pal().phosphor.withAlpha(0.7f));
        g.drawText("V" + juce::String(v + 1) + (mult ? " x" : ""), r.reduced(6.0f, 3.0f), juce::Justification::topRight);
        /* the DRAW key in the screen's corner */
        auto tag = drawTag();
        g.setColour(pal().phosphor.withAlpha(drawOn ? 0.9f : 0.12f));
        if (drawOn)
            g.fillRoundedRectangle(tag, 2.0f);
        else
            g.drawRoundedRectangle(tag, 2.0f, 0.8f);
        g.setColour(drawOn ? juce::Colour(0xff06100e) : pal().phosphor.withAlpha(0.7f));
        g.drawText("DRAW", tag, juce::Justification::centred);
        glass(g, r, 2.5f, 1.0f);
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        const int v = panel.voice;
        if (e.mods.isPopupMenu()) {
            juce::PopupMenu m;
            m.addItem(1, "Draw", true, drawOn);
            m.addItem(2, "Draw again from the sliders");
            m.addItem(3, "Only the fundamental");
            m.addItem(4, "Only the odd ones (1/k)");
            m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this), [this, v](int r) {
                if (r == 1)
                    panel.proc.command(StbProcessor::C_DRAWMODE, v << 4 | (drawOn ? 0 : 1));
                else if (r == 2)
                    panel.proc.command(StbProcessor::C_DRAWMODE, v << 4 | 2);
                else if (r == 3 || r == 4) {
                    panel.proc.command(StbProcessor::C_DRAWMODE, v << 4 | 1);
                    for (int k = 0; k < NDRAW; k++) {
                        int h = k + 1, lvl = r == 3 ? (h == 1 ? 255 : 0) : ((h & 1) ? (int)std::lround(255.0 / std::sqrt((double)h)) : 0);
                        panel.proc.command(StbProcessor::C_DRAW, v << 16 | k << 8 | lvl);
                    }
                }
            });
            return;
        }
        if (drawTag().expanded(3.0f).contains(e.position)) {
            panel.proc.command(StbProcessor::C_DRAWMODE, v << 4 | (drawOn ? 0 : 1));
            drawOn = !drawOn;
            repaint();
            return;
        }
        if (!drawOn)
            return;
        dragging = true;
        lastK = -1;
        paintAt(e.position);
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (dragging)
            paintAt(e.position);
    }
    void mouseUp(const juce::MouseEvent &) override { dragging = false; }

private:
    Panel &panel;
    int shown = -1;
    bool drawOn = false, dragging = false;
    uint8_t dr[NDRAW] = {};
    int lastK = -1, lastL = 0;
    juce::Rectangle<float> drawTag() const { return getLocalBounds().toFloat().reduced(11.0f, 8.0f).withSize(34.0f, 13.0f); }
    juce::Rectangle<float> barArea() const { return getLocalBounds().toFloat().reduced(5.0f).withTrimmedBottom(20.0f).reduced(6.0f, 6.0f).withTrimmedTop(12.0f); }
    void paintAt(juce::Point<float> p)
    {
        auto ba = barArea();
        int k = juce::jlimit(0, NDRAW - 1, (int)((p.x - ba.getX()) / ba.getWidth() * NDRAW));
        int l = juce::jlimit(0, 255, (int)std::lround((ba.getBottom() - p.y) / ba.getHeight() * 255.0f));
        int k0 = lastK < 0 ? k : lastK, l0 = lastK < 0 ? l : lastL;
        int steps = std::abs(k - k0);
        for (int i = 0; i <= steps; i++) {
            int kk = k0 + (k > k0 ? i : -i);
            int ll = steps ? l0 + (l - l0) * i / steps : l;
            dr[kk] = (uint8_t)ll;
            panel.proc.command(StbProcessor::C_DRAW, panel.voice << 16 | kk << 8 | ll);
        }
        lastK = k;
        lastL = l;
        repaint();
    }
};

/* ------------------------------------------------------------------------ the physics screen --- */
/* the five balls in their 250 x 250 square, with short trails; a click picks one (its target shows), a right click
 * sets it up (run, target, depth, waves, magnet) */
class Physics : public juce::Component, public Panel::Live
{
public:
    explicit Physics(Panel &pn) : panel(pn) {}
    static juce::Colour ballColour(int b)
    {
        static const juce::uint32 c[NBALL] = {0xffc08cff, 0xff8ca6ff, 0xff6cffbf, 0xffffb35a, 0xffff74a6};
        return juce::Colour(c[b]);
    }
    int picked = 0;
    swtd::Found tip() const { return {nullptr, "PHYSICS"}; }
    void poll() override
    {
        bool any = false;
        for (int b = 0; b < NBALL; b++) {
            float x = panel.proc.ballX[b].load(), y = panel.proc.ballY[b].load();
            auto &t = trail[b];
            if (t.empty() || std::abs(t.back().x - x) + std::abs(t.back().y - y) > 0.3f) {
                t.push_back({x, y});
                if (t.size() > 18)
                    t.erase(t.begin());
                any = true;
            }
        }
        int sig = 0;
        for (int b = 0; b < NBALL; b++)
            sig = sig * 3 + panel.proc.value(bp(b, BP_RUN)) + (panel.proc.value(bp(b, BP_MAG)) ? 2 : 0);
        sig = sig * 2 + panel.proc.value(P_PHYS_ON);
        sig = sig * 8 + panel.proc.value(P_BOUNCE) * 4 + panel.proc.value(P_PHYS_SYNC) * 2;
        for (int b = 0; b < NBALL; b++) {
            int h = panel.proc.ballHits[b].load();
            if (h != hits[b]) {
                hits[b] = h;
                flash[b] = 1.0f;
            }
            if (flash[b] > 0.0f) {
                flash[b] = flash[b] < 0.05f ? 0.0f : flash[b] * 0.72f;
                any = true;
            }
        }
        if (any || sig != lastSig || picked != lastPicked) {
            lastSig = sig;
            lastPicked = picked;
            repaint();
        }
    }
    void paint(juce::Graphics &g) override
    {
        auto all = getLocalBounds().toFloat();
        g.setColour(pal().bezel);
        g.fillRoundedRectangle(all, 9.0f);
        auto r = all.reduced(9.0f);
        g.setColour(juce::Colour(0xff06100e));
        g.fillRect(r);
        float s = r.getWidth() / 250.0f;
        g.setColour(juce::Colour(0xff4ce8b4).withAlpha(0.09f));
        for (int k = 1; k < 10; k++) {
            g.drawVerticalLine((int)(r.getX() + k * 25.0f * s), r.getY(), r.getBottom());
            g.drawHorizontalLine((int)(r.getY() + k * 25.0f * s), r.getX(), r.getRight());
        }
        bool on = panel.proc.value(P_PHYS_ON) != 0;
        for (int b = 0; b < NBALL; b++) {
            auto col = ballColour(b);
            bool run = on && panel.proc.value(bp(b, BP_RUN)) != 0;
            if (panel.proc.value(bp(b, BP_MAG))) {
                float mx = r.getX() + panel.proc.value(bp(b, BP_MX)) / 127.0f * 250.0f * s;
                float my = r.getY() + panel.proc.value(bp(b, BP_MY)) / 127.0f * 250.0f * s;
                g.setColour(col.withAlpha(0.5f));
                g.drawLine(mx - 5, my, mx + 5, my, 1.0f);
                g.drawLine(mx, my - 5, mx, my + 5, 1.0f);
            }
            auto &t = trail[b];
            for (size_t i = 1; i < t.size(); i++) {
                float a = (float)i / (float)t.size();
                g.setColour(col.withAlpha(run ? 0.35f * a : 0.0f));
                g.drawLine(r.getX() + t[i - 1].x * s, r.getY() + t[i - 1].y * s, r.getX() + t[i].x * s, r.getY() + t[i].y * s, 1.5f);
            }
            if (t.empty())
                continue;
            float x = r.getX() + t.back().x * s, y = r.getY() + t.back().y * s;
            float alpha = run ? 1.0f : 0.35f;
            juce::ColourGradient glow(col.withAlpha(0.55f * alpha), x, y, col.withAlpha(0.0f), x + 17.0f, y, true);
            g.setGradientFill(glow);
            g.fillEllipse(x - 17.0f, y - 17.0f, 34.0f, 34.0f);
            g.setColour(col.withAlpha(alpha));
            g.fillEllipse(x - 4.8f, y - 4.8f, 9.6f, 9.6f);
            if (flash[b] > 0.0f && run) {
                /* BOUNCE: a hit rings out */
                float rr = 6.0f + 14.0f * (1.0f - flash[b]);
                g.setColour(juce::Colours::white.withAlpha(0.8f * flash[b]));
                g.drawEllipse(x - rr, y - rr, rr * 2.0f, rr * 2.0f, 1.4f);
            }
            if (b == picked) {
                g.setColour(col.withAlpha(0.9f));
                g.drawEllipse(x - 9.0f, y - 9.0f, 18.0f, 18.0f, 1.0f);
            }
            g.setFont(font(3, 10.5f));
            g.setColour(col.withAlpha(0.75f * alpha));
            g.drawText(juce::String(b + 1).paddedLeft('0', 2), juce::Rectangle<float>(x + 8.0f, y - 6.0f, 22.0f, 12.0f), juce::Justification::centredLeft);
        }
        /* the picked ball's target, along the bottom */
        g.setFont(font(3, 12.0f));
        g.setColour(ballColour(picked).withAlpha(0.85f));
        juce::String line = juce::String(picked + 1).paddedLeft('0', 2) + " > " + destName(panel.proc.value(bp(picked, BP_DEST))) + "  " +
                            juce::String((int)std::lround(panel.proc.value(bp(picked, BP_DEPTH)) * 100.0 / 127.0)) + "%";
        if (!on)
            line = "PHYSICS OFF";
        g.drawText(line, r.reduced(7.0f, 4.0f), juce::Justification::bottomLeft);
        if (on && (panel.proc.value(P_BOUNCE) || panel.proc.value(P_PHYS_SYNC))) {
            static const char *const act[NBACT] = {"ENV", "MORPH", "SPARK", "ALL"};
            static const char *const dv[7] = {"4 BAR", "2 BAR", "1 BAR", "1/2", "1/4", "1/8", "1/16"};
            juce::String st;
            if (panel.proc.value(P_PHYS_SYNC))
                st << "SYNC " << dv[juce::jmin(6, panel.proc.value(P_PHYS_SPEED) * 7 / 128)];
            if (panel.proc.value(P_BOUNCE))
                st << (st.isEmpty() ? "" : "  ") << "BOUNCE " << act[panel.proc.value(P_BOUNCE_ACT)];
            g.setColour(pal().phosphor.withAlpha(0.75f));
            g.drawText(st, r.reduced(7.0f, 4.0f), juce::Justification::topRight);
        }
        /* the glass: a soft, wide reflection from the lamp, the top a little brighter */
        glass(g, r, 1.0f, 1.2f);
        g.setColour(juce::Colours::black.withAlpha(0.5f));
        g.drawRect(r, 1.5f);
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        auto r = getLocalBounds().toFloat().reduced(9.0f);
        float s = r.getWidth() / 250.0f;
        int best = -1;
        float bd = 1e9f;
        for (int b = 0; b < NBALL; b++) {
            float x = r.getX() + panel.proc.ballX[b].load() * s, y = r.getY() + panel.proc.ballY[b].load() * s;
            float d = e.position.getDistanceFrom({x, y});
            if (d < bd) {
                bd = d;
                best = b;
            }
        }
        if (best >= 0 && bd < 24.0f)
            picked = best;
        if (e.mods.isPopupMenu())
            ballMenu(picked);
        repaint();
    }
    void ballMenu(int b)
    {
        juce::PopupMenu m, tgt, depth, xw, yw;
        m.addSectionHeader("BALL " + juce::String(b + 1));
        m.addItem(1, "Run", true, panel.proc.value(bp(b, BP_RUN)) != 0);
        m.addItem(2, "Magnet", true, panel.proc.value(bp(b, BP_MAG)) != 0);
        for (int d = 0; d < NDEST; d++)
            tgt.addItem(100 + d, destName(d), true, panel.proc.value(bp(b, BP_DEST)) == d);
        m.addSubMenu("Target", tgt);
        for (int k = 0; k <= 4; k++)
            depth.addItem(200 + k, juce::String(k * 25) + "%", true, std::abs(panel.proc.value(bp(b, BP_DEPTH)) - k * 127 / 4) < 4);
        m.addSubMenu("Depth", depth);
        static const char *const wv[3] = {"Sine", "Square", "Triangle"};
        for (int k = 0; k < 3; k++) {
            xw.addItem(300 + k, wv[k], true, panel.proc.value(bp(b, BP_XW)) == k);
            yw.addItem(310 + k, wv[k], true, panel.proc.value(bp(b, BP_YW)) == k);
        }
        m.addSubMenu("X wave", xw);
        m.addSubMenu("Y wave", yw);
        m.addSeparator();
        m.addItem(400, "Everything else: STUDIO");
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withMousePosition(),
                        [sp = juce::Component::SafePointer<Physics>(this), b](int r) {
                            if (sp == nullptr || r == 0)
                                return;
                            auto &pr = sp->panel.proc;
                            if (r == 1) pr.setValue(bp(b, BP_RUN), pr.value(bp(b, BP_RUN)) ? 0 : 1);
                            else if (r == 2) pr.setValue(bp(b, BP_MAG), pr.value(bp(b, BP_MAG)) ? 0 : 1);
                            else if (r >= 100 && r < 100 + NDEST) pr.setValue(bp(b, BP_DEST), r - 100);
                            else if (r >= 200 && r <= 204) pr.setValue(bp(b, BP_DEPTH), (r - 200) * 127 / 4);
                            else if (r >= 300 && r < 303) pr.setValue(bp(b, BP_XW), r - 300);
                            else if (r >= 310 && r < 313) pr.setValue(bp(b, BP_YW), r - 310);
                            else if (r == 400 && sp->panel.onStudio) sp->panel.onStudio();
                        });
    }

private:
    Panel &panel;
    std::vector<juce::Point<float>> trail[NBALL];
    int lastSig = -1, lastPicked = -1;
    int hits[NBALL] = {};
    float flash[NBALL] = {};
};
} // namespace

/* ===================================================================================== the panel === */
template <class T, class... A> T *Panel::add(A &&...a)
{
    auto *c = new T(std::forward<A>(a)...);
    parts.emplace_back(c);
    addAndMakeVisible(c);
    if (auto *l = dynamic_cast<Live *>(c))
        live.push_back(l);
    return c;
}

Panel::StbPanel(StbProcessor &p) : proc(p)
{
    setOpaque(true);
    build();
    startTimerHz(30);
}

Panel::~StbPanel() { stopTimer(); }

void Panel::touch(int p)
{
    shownParam = p;
    shownAt = juce::Time::getMillisecondCounterHiRes() * 0.001;
}

void Panel::message(const juce::String &m)
{
    msg = m;
    msgAt = juce::Time::getMillisecondCounterHiRes() * 0.001;
}

void Panel::stepProgram(int d)
{
    int n = proc.programCount();
    if (n > 0)
        proc.setCurrentProgram((juce::jlimit(0, n - 1, proc.getCurrentProgram()) + d + n) % n);
}

void Panel::gestureMenu(int l, juce::Component &at) { stbui::gestureMenu(proc, l, at); }

void Panel::programMenu(juce::Rectangle<int> screen)
{
    juce::PopupMenu m, mine;
    for (int i = 0; i < NFACTORY; i++)
        m.addItem(1 + i, juce::String(i + 1).paddedLeft('0', 3) + "  " + FACTORY[i].name, true, proc.getCurrentProgram() == i);
    std::map<juce::String, juce::PopupMenu> cats;
    for (size_t i = 0; i < proc.userPrograms.size(); i++) {
        int idx = NFACTORY + (int)i;
        auto name = juce::String(idx + 1).paddedLeft('0', 3) + "  " + juce::String(proc.userPrograms[i].name);
        auto cat = i < proc.userCategories.size() ? proc.userCategories[i] : juce::String();
        if (cat.isEmpty())
            mine.addItem(1 + idx, name, true, proc.getCurrentProgram() == idx);
        else
            cats[cat].addItem(1 + idx, name, true, proc.getCurrentProgram() == idx);
    }
    for (auto &c : cats)
        mine.addSubMenu(c.first, c.second);
    if (mine.getNumItems() > 0)
        m.addSubMenu("Your sounds", mine);
    m.addSeparator();
    m.addItem(10001, "Save this sound...");
    m.addItem(10002, "Open the sounds folder");
    m.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(screen), [sp = juce::Component::SafePointer<Panel>(this)](int r) {
        if (sp == nullptr || r == 0)
            return;
        if (r == 10001)
            sp->writeDialog();
        else if (r == 10002) {
            auto f = StbProcessor::programFolder();
            f.createDirectory();
            f.startAsProcess();
        } else
            sp->proc.setCurrentProgram(r - 1);
    });
}

void Panel::writeDialog()
{
    auto *w = new juce::AlertWindow("Save this sound", "A name for it (it goes to Documents/STABLO9000/Programs):", juce::MessageBoxIconType::NoIcon);
    w->addTextEditor("name", proc.programName(), "Name");
    w->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
    w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    dialog = w;
    pdlg::showInside(*this, w);   /* (inside the plugin's window: a window of its own could open unseen behind the host's) */
    w->enterModalState(true, juce::ModalCallbackFunction::create([sp = juce::Component::SafePointer<Panel>(this), w](int r) {
                           if (sp != nullptr && r == 1) {
                               int at = pdlg::checked(sp->proc.writeProgram(w->getTextEditorContents("name")), *sp);
                               sp->message(at >= 0 ? "SAVED" : "----");
                           }
                       }),
                       true);
}

/* DICE: every voice slider, the envelopes, the locations and the DSP thrown anew (KEEP PITCH keeps the tuning and the
 * octaves; the balls and the volume stay) */
void Panel::dice()
{
    juce::Random rnd;
    bool keep = proc.value(P_KEEP_PITCH) != 0;
    auto set = [&](int p, int lo, int hi) { proc.setValue(p, lo + rnd.nextInt(hi - lo + 1)); };
    for (int v = 0; v < NVOICE; v++) {
        set(vp(v, VP_ODD), 0, 127);
        set(vp(v, VP_EVEN), 0, 127);
        set(vp(v, VP_PART), 10, 100);
        set(vp(v, VP_TILT), -50, 40);
        proc.setValue(vp(v, VP_MULT), rnd.nextFloat() < 0.2f ? 1 : 0);
        if (!keep) {
            set(vp(v, VP_TUNE), -30, 30);
            set(vp(v, VP_OCT), -1, 1);
        }
    }
    for (int g = 0; g < 2; g++) {
        proc.setValue(ep(g, EP_MODE), rnd.nextFloat() < 0.3f ? 1 : 0);
        set(ep(g, EP_1), 0, 90);
        set(ep(g, EP_2), 30, 110);
        set(ep(g, EP_3), 40, 127);
        set(ep(g, EP_4), 20, 100);
    }
    for (int l = 0; l < 3; l++)
        set(P_LOC_A + l, 20, 107);
    set(P_DSP_ALGO, 0, NALGO - 1);
    set(P_DSP_MODE, 0, 2);
    for (int k = 0; k < 4; k++)
        set(P_DSP_1 + k, 10, 117);
    set(P_DSP_FILTER, -30, 20);
    set(P_DSP_MIX, 15, 70);
    message("DICE");
}

void Panel::build()
{
    using namespace Lay;
    auto led = [this](float x, float y, std::function<float()> lit, juce::Colour c) {
        auto *l = add<Led>(std::move(lit), c);
        l->setBounds((int)(x - 11), (int)(y - 11), 22, 22);
        return l;
    };
    auto btn = [this](float x, float y, juce::String name, std::function<void()> click, bool red = false) {
        auto *b = add<Btn>(std::move(name), std::move(click), red);
        b->setBounds((int)(x - 22), (int)(y - 16), 44, 32);
        return b;
    };
    auto knob = [this](float x, float y, float r, int p, juce::String name) {
        auto *k = add<Knob>(*this, p, r, std::move(name));
        int s = (int)std::ceil(r + 8.0f);
        k->setBounds((int)(x - s), (int)(y - s), 2 * s, 2 * s);
        return k;
    };
    auto toggle = [this](int p) { proc.setValue(p, proc.value(p) ? 0 : 1); };
    const juce::Colour white(0xfff4f1ea), cyan(0xff6fe3ff), amber(0xffffc247), violet(0xffc08cff), red(0xffff5a3c), green(0xff6dff9a);

    /* ---- execute.: the displays, the program, DATA, MORPH, LOCK, DICE, LOOP */
    {
        auto *s1 = add<Seg>([this] { return juce::String(proc.getCurrentProgram() + 1).paddedLeft('0', 3); }, 4);
        s1->setBounds((int)SEG1X, (int)SEGY, (int)SEGW, (int)SEGH);
        s1->tipLabel = "PROGRAM";
        s1->onClick = [this, s1](const juce::MouseEvent &) { programMenu(s1->getScreenBounds()); };
        auto *s2 = add<Seg>([this] {
            double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
            if (now - msgAt < 1.2)
                return msg.substring(0, 4);
            if (shownParam >= 0 && now - shownAt < 3.0) {
                char b[32];
                paramText(shownParam, proc.value(shownParam), b, sizeof b);
                juce::String t(b);
                t = t.replace(" st", "").replace("+", "").replace(".", "");
                for (auto c : t)
                    if (Seg::mask(c) == 0 && c != ' ')
                        return juce::String(proc.value(shownParam));
                return t;
            }
            if (proc.looperState.load() == 3)
                return juce::String("LOOP");
            int n = 0;
            for (int v = 0; v < NOSC; v++)
                n += proc.voiceNote[v].load() >= 0;
            return n ? juce::String(n) + "--" : juce::String("----");
        }, 4);
        s2->setBounds((int)SEG2X, (int)SEGY, (int)SEGW, (int)SEGH);
        s2->tipLabel = "VALUE";
        auto *name = add<Strip>([this] { return proc.programName() + (proc.edited() ? " *" : ""); }, true, 15.0f);
        name->setBounds((int)NAMEX, (int)NAMEY, (int)NAMEW, (int)NAMEH);
        name->tipLabel = "PROGRAM NAME";
        name->onClick = [this, name](const juce::MouseEvent &) { programMenu(name->getScreenBounds()); };
        for (int d : {-1, 1}) {
            auto *k = add<Btn>(d < 0 ? "PREV" : "NEXT", [this, d] { stepProgram(d); });
            k->kw = 18.0f;
            k->kh = 22.0f;
            k->glyph = juce::String::charToString(d < 0 ? (juce::juce_wchar)0x25C0 : (juce::juce_wchar)0x25B6);
            float x = d < 0 ? NAMEX - 14 : NAMEX + NAMEW + 14;
            k->setBounds((int)(x - 12), (int)(NAMEY + NAMEH * 0.5f - 15), 24, 30);
        }
        auto *data = knob(DATAX, DATAY, DATAR, -1, "DATA");
        data->onTurn = [this](int d) { stepProgram(d); };
        /* MORPH a / b: each captures the voices as they are; with both, MORPH turns on (a right click: off) */
        auto morphBtn = [&](float x, int which, juce::Colour c) {
            led(x, MROW - 20, [this, which] { return (float)(proc.currentProgram().seq.have[which] ? 1 : 0) *
                                                      (proc.value(P_MORPH_ON) ? 1.0f : 0.45f); }, c);
            auto *b = btn(x, MROW, which ? "MORPH B" : "MORPH A", [this, which] {
                proc.command(StbProcessor::C_MORPH, which);
                juce::Timer::callAfterDelay(60, [sp = safeSelf] {
                    if (sp != nullptr) {
                        auto pr = sp->proc.currentProgram();
                        if (pr.seq.have[0] && pr.seq.have[1])
                            sp->proc.setValue(P_MORPH_ON, 1);
                    }
                });
                message(which ? "B" : "A");
            });
            b->onRight = [this](const juce::MouseEvent &) { proc.setValue(P_MORPH_ON, 0); };
        };
        morphBtn(MAX, 0, amber);
        morphBtn(MBX, 1, violet);
        led(MAX, LROW - 20, [this] { return proc.value(P_LOCK) ? 1.0f : 0.0f; }, white);
        btn(MAX, LROW, "LOCK", [=] { toggle(P_LOCK); })->param = proc.param(P_LOCK);
        auto *d = btn(MBX, LROW, "DICE", [this] { dice(); });
        d->onRight = [this, toggle](const juce::MouseEvent &e) {
            juce::PopupMenu m;
            m.addItem(1, "Keep pitch (tuning and octaves stay)", true, proc.value(P_KEEP_PITCH) != 0);
            m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(e.eventComponent).withMousePosition(), [toggle](int r) {
                if (r == 1)
                    toggle(P_KEEP_PITCH);
            });
        };
        led(LOOPX + 26, LOOPY, [this] {
            int s = proc.looperState.load();
            double t = juce::Time::getMillisecondCounterHiRes() * 0.001;
            return s == 0 ? 0.0f : s == 1 ? (std::fmod(t, 0.6) < 0.3 ? 1.0f : 0.15f) : s == 2 ? (std::fmod(t, 0.25) < 0.125 ? 1.0f : 0.3f) : 1.0f;
        }, red);
        btn(LOOPX, LOOPY, "LOOP", [this] { proc.command(StbProcessor::C_LOOP); }, true);
    }

    /* ---- the voices: select (the HARMONICS faders), MULTIPLY; a right click on a voice: LINK */
    for (int v = 0; v < NVOICE; v++) {
        float x = VX0 + VDX * (float)v;
        led(x, VSELY - 22, [this, v] { return voice == v ? 1.0f : 0.0f; }, cyan);
        auto *b = btn(x, VSELY, "VOICE " + juce::String(v + 1), [this, v] {
            voice = v;
            touch(vp(v, VP_ODD));
        });
        b->onRight = [this, v](const juce::MouseEvent &e) {
            juce::PopupMenu m;
            m.addSectionHeader("VOICE " + juce::String(v + 1) + " - LINK: these follow it");
            int mask = proc.value(vp(v, VP_LINK));
            for (int o = 0; o < NVOICE; o++)
                if (o != v)
                    m.addItem(1 + o, "Voice " + juce::String(o + 1), true, (mask >> o) & 1);
            m.addItem(20, "All");
            m.addItem(21, "None");
            m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(e.eventComponent).withMousePosition(),
                            [sp = safeSelf, v](int r) {
                                if (sp == nullptr || r == 0)
                                    return;
                                int p = vp(v, VP_LINK), mask = sp->proc.value(p);
                                if (r == 20)
                                    mask = 63 & ~(1 << v);
                                else if (r == 21)
                                    mask = 0;
                                else
                                    mask ^= 1 << (r - 1);
                                sp->proc.setValue(p, mask);
                            });
        };
        led(x, VMULY - 20, [this, v] { return proc.value(vp(v, VP_MULT)) ? 1.0f : 0.0f; }, red);
        btn(x, VMULY, "MULTIPLY " + juce::String(v + 1), [=] { toggle(vp(v, VP_MULT)); })->param = proc.param(vp(v, VP_MULT));
    }

    {
        auto *w = add<Wave>(*this);
        w->setBounds((int)WVX, (int)WVY, (int)WVW, (int)WVH);
    }

    /* ---- PHYSICS: the screen, the five balls' RUN, SPEED, ON */
    {
        auto *ph = add<Physics>(*this);
        ph->setBounds((int)PX - 9, (int)PY - 9, (int)PS + 18, (int)PS + 18);
        for (int b = 0; b < NBALL; b++) {
            float x = BALLX0 + BALLDX * (float)b;
            led(x, BALLY - 20, [this, b] { return proc.value(bp(b, BP_RUN)) ? (proc.value(P_PHYS_ON) ? 1.0f : 0.35f) : 0.0f; },
                Physics::ballColour(b));
            auto *bb = btn(x, BALLY, "BALL " + juce::String(b + 1), [=] {
                ph->picked = b;
                toggle(bp(b, BP_RUN));
            });
            bb->kw = 26.0f;   /* (a little narrower: the row under the screen keeps its air) */
            bb->onRight = [ph, b](const juce::MouseEvent &) {
                ph->picked = b;
                ph->ballMenu(b);
            };
        }
        knob(SPDX, SPDY, 18, P_PHYS_SPEED, "SPEED");
        led(PONX, BALLY - 20, [this] { return proc.value(P_PHYS_ON) ? 1.0f : 0.0f; }, green);
        btn(PONX, BALLY, "PHYSICS ON", [=] { toggle(P_PHYS_ON); })->param = proc.param(P_PHYS_ON);
    }

    /* ---- the right block: LOCATIONS, voice activity, ASSIGN, the DSP's display and modes */
    for (int l = 0; l < 3; l++)
        knob(LOCX[l], LOCY, LOCR, P_LOC_A + l, juce::String("LOCATION ") + (char)('A' + l));
    for (int v = 0; v < NVOICE; v++)
        led(VX0 + VDX * (float)v, ACTY, [this, v] { return juce::jlimit(0.0f, 1.0f, proc.voiceLevel[v].load() * 2.5f); }, cyan);
    btn(ASGX, GRPY, "ASSIGN", [this] { proc.setValue(P_ASSIGN, (proc.value(P_ASSIGN) + 1) % NASSIGN); })->param = proc.param(P_ASSIGN);
    for (int m = 0; m < NASSIGN; m++)
        led(ASGLED0 + 24.0f * (float)m, GRPY, [this, m] { return proc.value(P_ASSIGN) == m ? 1.0f : 0.0f; }, white);

    /* ---- GESTURE: a key a lane. Press, move a knob: one loop of it is recorded, then it plays in tempo. Press again:
     * stop / play; right click: length, depth, target, clear */
    for (int l = 0; l < NGEST; l++) {
        const float x = GESX0 + GESDX * (float)l;
        auto *ld = led(x, GRPY - 20, [this, l] {
            double t = juce::Time::getMillisecondCounterHiRes() * 0.001;
            switch (proc.gestState[l].load()) {
            case 1: return std::fmod(t, 0.5) < 0.25 ? 1.0f : 0.15f;
            case 2: return std::fmod(t, 0.16) < 0.08 ? 1.0f : 0.45f;
            case 3: return 0.45f + 0.55f * (1.0f - proc.gestPhase[l].load());
            case 4: return 0.22f;
            default: return 0.0f;
            }
        }, white);
        ld->colourFn = [this, l] { int st = proc.gestState[l].load(); return st == 1 || st == 2 ? juce::Colour(0xffff5a3c) : pal().glow(); };
        auto *b = btn(x, GRPY, "GESTURE " + juce::String(l + 1), [this, l] {
            int st = proc.gestState[l].load();
            proc.command(StbProcessor::C_GEST, l << 12 | (st >= 3 ? f5::Engine::G_PLAY : f5::Engine::G_REC) << 8);
        });
        b->onRight = [this, l, b](const juce::MouseEvent &) { gestureMenu(l, *b); };
    }

    /* ---- BOUNCE: the balls' hits do something; HIT picks what; SYNC puts the balls on the beat */
    led(BNCX, GRPY - 20, [this] { return proc.value(P_BOUNCE) ? 1.0f : 0.0f; }, white);
    btn(BNCX, GRPY, "BOUNCE", [=] { toggle(P_BOUNCE); })->param = proc.param(P_BOUNCE);
    btn(HITX, GRPY, "HIT", [this] { proc.setValue(P_BOUNCE_ACT, (proc.value(P_BOUNCE_ACT) + 1) % NBACT); })->param = proc.param(P_BOUNCE_ACT);
    for (int m = 0; m < 3; m++)
        led(HITLED0 + 24.0f * (float)m, GRPY, [this, m] {
            int a = proc.value(P_BOUNCE_ACT);
            return a == m || a == BA_ALL ? 1.0f : 0.0f;
        }, white);
    led(SYNX, GRPY - 20, [this] { return proc.value(P_PHYS_SYNC) ? 1.0f : 0.0f; }, white);
    btn(SYNX, GRPY, "SYNC", [=] { toggle(P_PHYS_SYNC); })->param = proc.param(P_PHYS_SYNC);
    {
        auto *s = add<Seg>([this] { return juce::String(proc.value(P_DSP_ALGO) + 1); }, 1);
        s->setBounds((int)DSEGX, (int)DSEGY, (int)DSEGW, (int)DSEGH);
        s->tipLabel = "ALGORITHM";
        auto algoMenu = [this](juce::Rectangle<int> at) {
            juce::PopupMenu m;
            for (int a = 0; a < NALGO; a++)
                m.addItem(1 + a, juce::String(a + 1) + "  " + ALGO_NAME[a], true, proc.value(P_DSP_ALGO) == a);
            m.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(at), [sp = safeSelf](int r) {
                if (sp != nullptr && r > 0)
                    sp->proc.setValue(P_DSP_ALGO, r - 1);
            });
        };
        s->onClick = [=](const juce::MouseEvent &e) {
            if (e.mods.isPopupMenu())
                algoMenu(s->getScreenBounds());
            else
                proc.setValue(P_DSP_ALGO, (proc.value(P_DSP_ALGO) + 1) % NALGO);
        };
        auto *nm = add<Strip>([this] {
            int a = proc.value(P_DSP_ALGO), m = proc.value(P_DSP_MODE);
            return juce::String(ALGO_NAME[a]) + "  / " + ALGO_MODE[a][m];
        }, true, 14.0f);
        nm->setBounds((int)ALGX, (int)ALGY, (int)ALGW, (int)ALGH);
        nm->tipLabel = "ALGORITHM";
        nm->onClick = [=](const juce::MouseEvent &) { algoMenu(nm->getScreenBounds()); };
        for (int m = 0; m < 3; m++) {
            led(DMX[m], DMY - 20, [this, m] { return proc.value(P_DSP_MODE) == m ? 1.0f : 0.0f; }, amber);
            btn(DMX[m], DMY, "MODE " + juce::String(m + 1), [this, m] { proc.setValue(P_DSP_MODE, m); })->param = proc.param(P_DSP_MODE);
        }
        led(DONX, DMY - 20, [this] { return proc.value(P_DSP_ON) ? 1.0f : 0.0f; }, green);
        btn(DONX, DMY, "DSP", [=] { toggle(P_DSP_ON); })->param = proc.param(P_DSP_ON);
    }

    /* ---- the bottom band: ENVELOPE, HARMONICS, DSP CORE */
    auto faders = [this](float x0, int n, std::function<int(int)> param, std::function<juce::String(int)> name) {
        for (int i = 0; i < n; i++) {
            float x = x0 + SLDX * (float)i;
            auto *f = add<Fader>(*this, [param, i] { return param(i); }, [name, i] { return name(i); });
            f->setBounds((int)(x - 18), (int)(Lay::SLY - 10), 36, (int)(Lay::SLH + 20));
            auto *l = add<Strip>([name, i] { return name(i); }, false, 11.5f);
            l->setBounds((int)(x - 32), (int)(Lay::LABY - 9), 64, 18);
        }
    };
    static const char *const ENVN[2][4] = {{"ATTACK", "DECAY", "SUSTAIN", "RELEASE"}, {"RATE", "SPREAD", "FADE", "DEPTH"}};
    faders(ENVX0, 4, [this](int i) { return ep(envGroup, EP_1 + i); },
           [this](int i) { return juce::String(ENVN[proc.value(ep(envGroup, EP_MODE))][i]); });
    static const char *const HARN[6] = {"ODD", "EVEN", "PARTIALS", "TILT", "TUNING", "OCTAVE"};
    faders(HARX0, 6, [this](int i) { return vp(voice, i); }, [](int i) { return juce::String(HARN[i]); });
    faders(DSPX0, 6, [](int i) { return i < 4 ? P_DSP_1 + i : i == 4 ? P_DSP_FILTER : P_DSP_MIX; },
           [this](int i) {
               if (i >= 4)
                   return juce::String(i == 4 ? "FILTER" : "MIX");
               return juce::String(ALGO_SLIDER[proc.value(P_DSP_ALGO)][i]).toUpperCase();
           });
    {
        auto *t = add<Strip>([this] { return "VOICE " + juce::String(voice + 1); }, false, 12.5f);
        t->setBounds((int)(HARX0 + SLDX * 2.5f + 40), (int)(Lay::SLY - 36), 80, 18);
        auto *e = add<Strip>([this] { return envGroup ? juce::String("VOICES 4-6") : juce::String("VOICES 1-3"); }, false, 12.5f);
        e->setBounds((int)(ENVX0 + SLDX * 1.5f + 44), (int)(Lay::SLY - 36), 90, 18);
    }
    led(GRP1X, GRPY - 20, [this] { return envGroup == 0 ? 1.0f : 0.0f; }, white);
    btn(GRP1X, GRPY, "ENVELOPE 1-3", [this] { envGroup = 0; });
    led(GRP2X, GRPY - 20, [this] { return envGroup == 1 ? 1.0f : 0.0f; }, white);
    btn(GRP2X, GRPY, "ENVELOPE 4-6", [this] { envGroup = 1; });
    led(CYCX, GRPY - 20, [this] { return proc.value(ep(envGroup, EP_MODE)) == EM_CYCLE ? 1.0f : 0.0f; }, amber);
    btn(CYCX, GRPY, "CYCLE", [this] {
        int p = ep(envGroup, EP_MODE);
        proc.setValue(p, proc.value(p) ? 0 : 1);
        touch(p);
    });
    knob(MORX, MORY, KR, P_MORPH, "MORPH");
    knob(MORX, VOLY, KR, P_VOLUME, "VOLUME");

    /* ---- FINISH (graphite or bone), STUDIO and PHONE */
    btn(FINX, BTNY, "FINISH", [this] {
        setFinish(finish() ? 0 : 1);
        background = {};
        for (auto &c : parts)
            c->repaint();
        repaint();
        if (onFinish)
            onFinish();
    });
    btn(STUX, BTNY, "STUDIO", [this] { if (onStudio) onStudio(); });
    /* (the LEDs over keys go into the keys: lit from inside) */
    std::vector<Led *> gone;
    for (auto &c : parts)
        if (auto *b = dynamic_cast<Btn *>(c.get())) {
            auto bc = b->getBounds().getCentre();
            for (auto &o : parts)
                if (auto *l = dynamic_cast<Led *>(o.get())) {
                    auto lc = l->getBounds().getCentre();
                    int dx = lc.x - bc.x, dy = lc.y - bc.y;
                    if ((std::abs(dx) <= 3 && dy >= -24 && dy <= -16) || (std::abs(dy) <= 3 && dx == 26)) {
                        b->lit = l->litFn();
                        gone.push_back(l);
                    }
                }
        }
    for (auto *l : gone) {
        live.erase(std::remove(live.begin(), live.end(), static_cast<Live *>(l)), live.end());
        parts.erase(std::remove_if(parts.begin(), parts.end(), [l](auto &c) { return c.get() == l; }), parts.end());
    }
    btn(PHOX, BTNY, "PHONE", [this] { proc.remote.showPanel(*this, juce::Rectangle<int>(48, 30).withCentre({(int)Lay::PHOX, (int)Lay::BTNY})); });
}

/* ------------------------------------------------------------------------------- the picture --- */
/* the print: lines, the spiral, the notation, every fixed name (records the zoom's sections and the labels' boxes) */
static void paintPrint(juce::Graphics &g, std::vector<juce::Rectangle<float>> *boxes)
{
    using namespace Lay;
    const auto ink = pal().ink, soft = pal().inkSoft;
    auto label = [&](const juce::String &t, float cx, float y, float sz = 11.5f) { text(g, t, cx, y, sz, 1, ink, boxes); };
    auto title = [&](const juce::String &t, float cx, float y, float x0, float y0, float x1, float y1) {
        text(g, t, cx, y, 13.0f, 2, ink, boxes);
        auto f = font(2, 13.0f);
        float w = juce::GlyphArrangement::getStringWidth(f, t);
        szoom::record({x0, y0, x1 - x0, y1 - y0}, {cx - w * 0.5f - 6.0f, y - 12.0f, w + 12.0f, 24.0f});
    };
    g.setColour(ink.withAlpha(0.85f));
    /* execute. */
    g.drawRect(juce::Rectangle<float>(EX0, EY0, EX1 - EX0, EY1 - EY0), 1.2f);
    g.setFont(font(0, 15.0f));
    g.drawText("execute.", juce::Rectangle<float>(EX0 + 14, EY0 + 6, 120, 22), juce::Justification::centredLeft);
    szoom::record({EX0 - 6, EY0 - 6, EX1 - EX0 + 12, EY1 - EY0 + 12}, {EX0 + 10, EY0 + 4, 80, 24});
    label("program", SEG1X + SEGW * 0.5f, SEGY + SEGH + 6, 10.5f);
    label("value", SEG2X + SEGW * 0.5f, SEGY + SEGH + 6, 10.5f);
    label("DATA", DATAX, DATAY + DATAR + 14);
    label(juce::CharPointer_UTF8("MORPH \xce\xb1"), MAX, MROW + 22);
    label(juce::CharPointer_UTF8("MORPH \xce\xb2"), MBX, MROW + 22);
    label("LOCK", MAX, LROW + 22);
    label("DICE", MBX, LROW + 22);
    label("LOOP", LOOPX + 40, LOOPY);
    /* the matrix of the original's corner, here the morph's: a little table in ink */
    {
        float tx = 262, ty = 50, cw = 14, ch = 11;
        g.setColour(ink.withAlpha(0.7f));
        for (int i = 0; i <= 2; i++) {
            g.drawLine(tx, ty + ch * i, tx + cw * 2, ty + ch * i, 0.8f);
            g.drawLine(tx + cw * i, ty, tx + cw * i, ty + ch * 2, 0.8f);
        }
        g.setFont(font(0, 9.0f));
        const char *cell[4] = {"1", "-1", "-1", "1"};
        for (int i = 0; i < 4; i++)
            g.drawText(cell[i], juce::Rectangle<float>(tx + cw * (i % 2), ty + ch * (i / 2), cw, ch), juce::Justification::centred);
        g.drawText(juce::CharPointer_UTF8("\xce\xb1\xe2\x86\x92\xce\xb2"), juce::Rectangle<float>(tx + cw * 2 + 4, ty + 2, 40, 18),
                   juce::Justification::centredLeft);
    }
    /* the voices and the spiral */
    title("VOICE", VX0 + VDX * 2.5f, 45, VX0 - 30, 36, VX0 + VDX * 5 + 30, 360);
    for (int v = 0; v < NVOICE; v++)
        label(juce::String(v + 1), VX0 + VDX * v, VSELY + 22, 11.0f);
    label("MULTIPLY", VX0 + VDX * 2.5f, VMULY + 25);
    g.setColour(ink.withAlpha(0.8f));
    for (int k = 0; k < 5; k++) {
        float r = 10.0f + 9.0f * (float)k;
        juce::Path p;
        p.addCentredArc(SPX + 2.0f * (float)k, SPY, r, r, 0.0f, 0.35f, juce::MathConstants<float>::twoPi + 0.15f, true);
        g.strokePath(p, juce::PathStrokeType(1.05f));
    }
    g.fillEllipse(SPX - 2.5f, SPY - 2.5f, 5.0f, 5.0f);
    g.drawLine(EX1 + 14, SPY, WVX - 6, SPY, 1.0f);
    /* a dotted thread from the spiral's eye down to MULTIPLY, as the original's diagrams run into their buttons */
    {
        juce::Path th;
        th.startNewSubPath(SPX, SPY);
        th.cubicTo(SPX + 30, SPY + 40, VX0 + VDX - 30, VMULY - 60, VX0 + VDX, VMULY - 34);
        juce::Path dashed;
        const float dl[2] = {2.0f, 3.5f};
        juce::PathStrokeType(0.9f).createDashedStroke(dashed, th, dl, 2);
        g.fillPath(dashed);
    }
    label("wave preview", WVX + WVW * 0.5f, WVY + WVH + 11, 9.5f);
    g.setFont(font(0, 12.0f));
    const char *marks[6] = {"e\xe2\x82\x81", "f\xe2\x82\x82", "\xc6\x92\xe2\x82\x82\xe2\x82\x99", "", "", ""};
    const float mx[1] = {EX1 + 12};
    for (int i = 0; i < 1; i++)
        g.drawText(juce::CharPointer_UTF8(marks[i]), juce::Rectangle<float>(mx[i], SPY - 19, 30, 16), juce::Justification::centredLeft);
    /* the physics */
    title("PHYSICS", BALLX0 + BALLDX * 2.0f, BALLY + 26, PX - 14, PY - 14, SPDX + 34, BALLY + 40);
    label("SPEED", SPDX, SPDY + 32, 10.5f);
    label("ON", PONX, BALLY + 22, 10.5f);
    /* the right block */
    {
        g.setColour(ink.withAlpha(0.92f));
        g.setFont(font(4, 25.0f));
        g.drawText("STABLO 9000", juce::Rectangle<float>(RX0, 42, 1475 - RX0, 34), juce::Justification::centred);
        g.setFont(font(0, 11.0f));
        g.setColour(soft);
        g.drawText("harmonic musical computer", juce::Rectangle<float>(RX0, 74, 1475 - RX0, 16), juce::Justification::centred);
    }
    for (int l = 0; l < 3; l++)
        label(juce::String("LOCATION ") + (char)('A' + l), LOCX[l], LOCY + LOCR + 15, 10.5f);
    label("ASSIGN", ASGX, GRPY + 21, 10.0f);
    label("GESTURE", GESX0 - 64, GRPY, 10.5f);
    for (int l = 0; l < NGEST; l++)
        label(juce::String(l + 1), GESX0 + GESDX * l, GRPY + 21, 10.0f);
    label("BOUNCE", BNCX, GRPY + 21, 10.0f);
    label("HIT", HITX, GRPY + 21, 10.0f);
    {
        const char *hn[3] = {"E", "M", "S"};
        for (int m = 0; m < 3; m++)
            label(hn[m], HITLED0 + 24.0f * m, GRPY + 18, 10.0f);
    }
    label("SYNC", SYNX, GRPY + 21, 10.0f);
    const char *as[3] = {"P", "R", "C"};
    for (int m = 0; m < 3; m++)
        label(as[m], ASGLED0 + 24.0f * m, GRPY + 18, 10.0f);
    title("DSP", 1300, 228, RX0 - 4, 216, 1478, 374);
    for (int m = 0; m < 3; m++)
        label(juce::String(m + 1), DMX[m], DMY + 22, 11.0f);
    label("ON", DONX, DMY + 22, 11.0f);
    /* the bands' line */
    g.setColour(ink.withAlpha(0.6f));
    g.drawLine(30, DIV, StbPanel::W - 30.0f, DIV, 1.0f);
    /* the bottom: titles, the slots with their scales */
    title("ENVELOPE", ENVX0 + SLDX * 1.5f - 40, SLY - 27, ENVX0 - 40, DIV + 6, ENVX0 + SLDX * 3 + 40, 745);
    title("HARMONICS", HARX0 + SLDX * 2.5f - 40, SLY - 27, HARX0 - 40, DIV + 6, HARX0 + SLDX * 5 + 40, 700);
    title("DSP CORE", DSPX0 + SLDX * 2.5f, SLY - 27, DSPX0 - 40, DIV + 6, DSPX0 + SLDX * 5 + 40, 700);
    for (float x0 : {ENVX0, HARX0, DSPX0}) {
        int n = x0 == ENVX0 ? 4 : 6;
        for (int i = 0; i < n; i++) {
            float x = x0 + SLDX * (float)i;
            g.setColour(soft.withAlpha(0.7f));
            for (int t = 0; t <= 10; t++) {
                float y = SLY + 2.0f + Fader::CAPH * 0.5f + (SLH + 20.0f - Fader::CAPH - 4.0f - 20.0f) * (float)t / 10.0f;
                float l = t % 5 == 0 ? 7.0f : 4.0f;
                g.drawLine(x - 20.0f - l, y, x - 20.0f, y, 0.8f);
            }
        }
    }
    label("1-3", GRP1X + 30, GRPY, 10.5f);
    label("4-6", GRP2X + 30, GRPY, 10.5f);
    label("CYCLE", CYCX + 38, GRPY, 10.5f);
    label("MORPH", MORX, MORY + KR + 16);
    label("VOLUME", MORX, VOLY + KR + 16);
    label("OUT", JACKX, VOLY + 26, 10.0f);
    label("FINISH", FINX, BTNY + 21, 10.0f);
    label("STUDIO", STUX, BTNY + 21, 10.0f);
    label("PHONE", PHOX, BTNY + 21, 10.0f);
}

void Panel::paintBackground(juce::Graphics &g0, float d)
{
    const int iw = (int)std::ceil(W * d), ih = (int)std::ceil(H * d);
    /* the powder coat, pixel by pixel: the paint's fine grain, a broad soft lamp from the upper left (the matte finish
     * lets the structure show through), the faint cloud of an old panel (a software image: written into directly) */
    juce::Image img(juce::Image::ARGB, iw, ih, true, juce::SoftwareImageType());
    {
        juce::Image::BitmapData bd(img, juce::Image::BitmapData::writeOnly);
        auto base = pal().panel;
        float br = base.getFloatRed() * 255.0f, bgc = base.getFloatGreen() * 255.0f, bb = base.getFloatBlue() * 255.0f;
        uint32_t s = 0x2545f491u;
        for (int y = 0; y < ih; y++) {
            float py = (float)y / d;
            for (int x = 0; x < iw; x++) {
                float px = (float)x / d;
                s ^= s << 13;
                s ^= s >> 17;
                s ^= s << 5;
                float grain = ((float)(s & 1023) / 1023.0f - 0.5f) * (pal().dark ? 7.0f : 6.0f);
                float lx = (px - 300.0f) / 1100.0f, ly = (py - 60.0f) / 700.0f;
                float lamp = std::exp(-(lx * lx + ly * ly) * 1.8f) * (pal().dark ? 20.0f : 16.0f);
                float cloud = 2.0f * std::sin(px * 0.013f + std::sin(py * 0.011f) * 2.0f) * std::sin(py * 0.017f + px * 0.004f);
                float k = grain + lamp + cloud;
                auto *p = bd.getPixelPointer(x, y);
                p[2] = (juce::uint8)juce::jlimit(0.0f, 255.0f, br + k);
                p[1] = (juce::uint8)juce::jlimit(0.0f, 255.0f, bgc + k);
                p[0] = (juce::uint8)juce::jlimit(0.0f, 255.0f, bb + k * 0.95f);
                p[3] = 255;
            }
        }
    }
    {
        juce::Graphics g(img);
        g.addTransform(juce::AffineTransform::scale(d));
        /* the edge of the panel: a bevel, the corners rounded onto black */
        g.setColour(juce::Colours::black);
        juce::Path outside;
        outside.addRectangle(0, 0, (float)W, (float)H);
        outside.addRoundedRectangle(6, 6, W - 12.0f, H - 12.0f, 12.0f);
        outside.setUsingNonZeroWinding(false);
        g.fillPath(outside);
        g.setColour(juce::Colours::white.withAlpha(pal().dark ? 0.07f : 0.3f));
        g.drawRoundedRectangle(7, 7, W - 14.0f, H - 14.0f, 11.0f, 1.2f);
        /* the print */
        std::vector<juce::Rectangle<float>> boxes;
        paintPrint(g, &boxes);
        printed = boxes;
        /* the output jack */
        {
            float x = Lay::JACKX, y = Lay::VOLY;
            g.setColour(juce::Colours::black.withAlpha(0.4f));
            g.fillEllipse(x - 11 + 2, y - 11 + 3, 22, 22);
            juce::ColourGradient nut(juce::Colour(0xff9a7fd6), x - 6, y - 8, juce::Colour(0xff3f2c6e), x + 6, y + 8, false);
            g.setGradientFill(nut);
            g.fillEllipse(x - 10, y - 10, 20, 20);
            g.setColour(juce::Colour(0xff050505));
            g.fillEllipse(x - 4.5f, y - 4.5f, 9, 9);
        }
        /* dust, a smudge or two and a few scratches: only on the panel between the parts */
        std::vector<juce::Rectangle<float>> keep;
        for (auto &c : parts)
            keep.push_back(c->getBounds().toFloat().expanded(3.0f));
        auto free = [&](float x, float y) {
            for (auto &k : keep)
                if (k.contains(x, y))
                    return false;
            return x > 14 && y > 14 && x < W - 14 && y < H - 14;
        };
        juce::Random r(9000);
        for (int i = 0; i < 900; i++) {
            float x = r.nextFloat() * W, y = r.nextFloat() * H;
            if (!free(x, y))
                continue;
            float sz = 0.4f + r.nextFloat() * (r.nextFloat() < 0.1f ? 1.6f : 0.7f);
            g.setColour((pal().dark ? juce::Colour(0xffd8d2c0) : juce::Colour(0xff4a443b)).withAlpha(0.05f + r.nextFloat() * 0.13f));
            g.fillEllipse(x, y, sz, sz);
        }
        for (int i = 0; i < 4; i++) {
            float x = 90 + r.nextFloat() * (W - 180), y = 60 + r.nextFloat() * (H - 120);
            if (!free(x, y))
                continue;
            juce::ColourGradient sm(juce::Colours::white.withAlpha(pal().dark ? 0.025f : 0.05f), x, y, juce::Colours::white.withAlpha(0.0f), x + 34, y, true);
            g.setGradientFill(sm);
            g.fillEllipse(x - 34, y - 22, 68, 44);
        }
        for (int i = 0; i < 6; i++) {
            float x = r.nextFloat() * W, y = r.nextFloat() * H, a = r.nextFloat() * 6.28f, l = 10 + r.nextFloat() * 30;
            float x2 = x + std::cos(a) * l, y2 = y + std::sin(a) * l;
            if (!free(x, y) || !free(x2, y2) || !free((x + x2) * 0.5f, (y + y2) * 0.5f))
                continue;
            g.setColour(juce::Colours::white.withAlpha(pal().dark ? 0.06f : 0.12f));
            g.drawLine(x, y, x2, y2, 0.5f);
        }
        /* the maker's tag */
        int sz = 0;
        if (auto *data = BinaryData::getNamedResource("swtdr34mztag_png", sz)) {
            auto tag = swtd::soft(juce::ImageCache::getFromMemory(data, sz));
            if (tag.isValid()) {
                float h = 16.0f, w = h * (float)tag.getWidth() / (float)tag.getHeight();
                g.setOpacity(0.85f);
                g.drawImage(tag, juce::Rectangle<float>(W - 26.0f - w, H - 30.0f, w, h), juce::RectanglePlacement::centred);
                g.setOpacity(1.0f);
            }
        }
    }
    background = img;
    backgroundDensity = d;
    juce::ignoreUnused(g0);
}

void Panel::paint(juce::Graphics &g)
{
    float d = g.getInternalContext().getPhysicalPixelScaleFactor();
    d = juce::jlimit(0.5f, 3.0f, d);
    if (!background.isValid() || std::abs(d - backgroundDensity) > 0.05f) {
        if (sharp.moving && background.isValid()) {
            /* (moving: the picture only stretched) */
        } else
            paintBackground(g, d);
    }
    g.drawImage(background, getLocalBounds().toFloat());
}

void Panel::timerCallback()
{
    for (auto *l : live)
        l->poll();
}

std::vector<szoom::Section> Panel::zoomSections()
{
    return szoom::collect([](juce::Graphics &g) { paintPrint(g, nullptr); });
}

juce::StringArray Panel::layoutProblems()
{
    juce::StringArray out;
    if (!background.isValid()) {
        juce::Image tmp(juce::Image::ARGB, 4, 4, true);
        juce::Graphics g(tmp);
        paintBackground(g, 0.25f);
    }
    /* every printed label against every part, the parts against each other (an LED may sit on its button's box
     * edge: their boxes are checked shrunk to what they draw) */
    std::vector<std::pair<juce::Rectangle<float>, juce::String>> boxes;
    for (auto &c : parts) {
        auto r = c->getBounds().toFloat();
        juce::String kind = typeid(*c).name();
        if (dynamic_cast<Btn *>(c.get()) || dynamic_cast<Led *>(c.get()))
            r = r.withSizeKeepingCentre(r.getWidth() * 0.5f, r.getHeight() * 0.5f);
        else if (dynamic_cast<Knob *>(c.get()))
            r = r.reduced(8.0f);
        else if (dynamic_cast<Fader *>(c.get()))
            r = r.reduced(4.0f, 8.0f);
        boxes.push_back({r, kind + " @" + juce::String(c->getX()) + "," + juce::String(c->getY())});
    }
    for (size_t i = 0; i < boxes.size(); i++)
        for (size_t j = i + 1; j < boxes.size(); j++)
            if (boxes[i].first.intersects(boxes[j].first))
                out.add("overlap: " + boxes[i].second + " / " + boxes[j].second);
    for (auto &t : printed)
        for (auto &b : boxes)
            if (t.intersects(b.first))
                out.add("label at " + juce::String((int)t.getX()) + "," + juce::String((int)t.getY()) + " under " + b.second);
    for (auto &b : boxes)
        if (b.first.getX() < 12 || b.first.getY() < 12 || b.first.getRight() > W - 12 || b.first.getBottom() > H - 12)
            out.add("at the edge: " + b.second);
    return out;
}

/* ===================================================================================== the editor === */
StbEditor::StbEditor(StbProcessor &p)
    : AudioProcessorEditor(&p), proc(p), panel(p),
      zoom(*this, panel, (float)StbPanel::W, (float)StbPanel::H, pal().cap, pal().ink, &panel.sharp)
{
    addAndMakeVisible(panel);
    panel.setBounds(0, 0, StbPanel::W, StbPanel::H);
    zoom.setSections(panel.zoomSections());
    const double W = StbPanel::W, H = StbPanel::H;
    auto area = juce::Rectangle<int>(0, 0, 1920, 1080);
    if (auto *d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        area = d->userArea;
    double fit = juce::jmin((area.getWidth() - 40) / W, (area.getHeight() - 90) / H);
    fit = juce::jlimit(0.4, 1.6, fit);
    const double keptScale = (double)proc.uiScale.load();
    const bool keptSet = proc.uiScaleSet;
    setResizable(true, true);
    setResizeLimits((int)(W * 0.4), (int)(H * 0.4), (int)(W * juce::jmax(0.5, fit)), (int)(H * juce::jmax(0.5, fit)));
    getConstrainer()->setFixedAspectRatio(W / H);
    /* the first time: at most the standard size and at most 70 % of the screen (FL Studio puts its own frame around
     * it); after that the size it was left at, never larger than the screen */
    double s = keptSet ? keptScale : winsize::last("STABLO9000", juce::jmin(1.0, juce::jmin(0.7 * area.getWidth() / W, 0.7 * area.getHeight() / H)));
    s = juce::jlimit(0.4, fit, s);
    sized = true;
    setSize((int)std::lround(W * s), (int)std::lround(H * s));
    help.withManual(kManual, "STABLO9000");
    addAndMakeVisible(help);
    swtd::fitToScreen(*this);
    studio = std::make_unique<StudioView>(proc);
    addChildComponent(*studio);
    studio->onPanel = [this] { showView(0); };
    panel.onStudio = [this] { showView(1); };
    panel.onFinish = [this] { repaint(); };
    if (proc.uiView.load() == 1)
        showView(1);
    tips.setFinder([this](juce::Component &c, juce::Point<int>) -> swtd::Found {
        if (studio != nullptr && studio->isParentOf(&c))
            return studio->tipAt(c);
        if (auto *k = dynamic_cast<Knob *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<Fader *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<Btn *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<Seg *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<Strip *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<Physics *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<Wave *>(&c)) return k->tip();
        return {};
    });
    if (welcome::pending("STABLO9000")) {
        welcome::Card::Info wi;
        wi.plugin = "STABLO9000";
        wi.title = "STABLO9000";
        wi.glow = pal().cap;
        for (int i = 1; i < NFACTORY && i <= 3; i++)
            wi.signature.add(juce::String(FACTORY[i].name).fromFirstOccurrenceOf("SIG ", false, false));
        welcomeCard = std::make_unique<welcome::Card>(wi);
        welcomeCard->onClose = [sp = juce::Component::SafePointer<StbEditor>(this)] {
            if (sp != nullptr)
                sp->welcomeCard.reset();
        };
        addAndMakeVisible(*welcomeCard);
        welcomeCard->setBounds(getLocalBounds());
    }
    resized();
}

StbEditor::~StbEditor() { studio.reset(); }

void StbEditor::showView(int v)
{
    proc.uiView = v;
    const bool st = v == 1;
    studio->setVisible(st);
    panel.setVisible(!st);
    help.setVisible(!st);
    resized();
}

void StbEditor::resized()
{
    if (studio != nullptr) {
        studio->setBounds(0, 0, StbPanel::W, StbPanel::H);
        studio->setTransform(juce::AffineTransform::scale((float)getWidth() / (float)StbPanel::W));
    }
    if (welcomeCard != nullptr)
        welcomeCard->setBounds(getLocalBounds());
    /* ? and Ko-fi: on the row of STUDIO and PHONE, centred in the free space after them */
    help.place(1352.0f / (float)StbPanel::W, Lay::BTNY / (float)StbPanel::H, 0.0145f);
    zoom.resized();
    if (!sized)
        return;
    float s = (float)getWidth() / (float)StbPanel::W;
    proc.uiScale = s;
    proc.uiScaleSet = true;
    winsize::remember("STABLO9000", (double)s);
}
