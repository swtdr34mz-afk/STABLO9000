/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz */
/* The editor: STABLO9000's front panel, drawn at 1500 x 760 and scaled to the window (drag the corner). After the
 * Programma 900's: the "execute." block (the displays, the program, DATA, MORPH, LOCK, DICE, LOOP), the six VOICES
 * (select, MULTIPLY, LINK) over a printed spiral, the PHYSICS screen with its five balls, the LOCATIONS, voice activity
 * and assign, the DSP core's display and modes; below the ENVELOPE, the HARMONICS of the chosen voice and the DSP
 * sliders, MORPH and VOLUME. STUDIO shows every parameter at once. No keys: played from MIDI. */
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "ManualText.h"
#include "PluginProcessor.h"
#include "SectionZoom.h"
#include "SwtdHelp.h"
#include "TipsText.h"
#include "Welcome.h"
#include "../common/SwtdPicture.h"

namespace stbui
{
/* the panel's colours (one place: the light and the dark finish) */
struct Palette {
    juce::Colour glow() const { return juce::Colour(0xff44ead2); }   /* the one colour that lights */
    juce::Colour panel, ink, inkSoft, cap, capDark, glass, phosphor, bezel;
    bool dark;
};
const Palette &pal();
int &finish();
void setFinish(int f);   /* 0 graphite, 1 bone */

/* the fonts, freed with the last editor (no typefaces left in statics: FL Studio hung on closing otherwise) */
struct Fonts {
    Fonts();
    juce::Typeface::Ptr semi, bold, xbold, mono, wide;
};
juce::Font font(int face, float size);   /* 0 semi, 1 bold, 2 extra bold, 3 mono, 4 wide (the title) */
} // namespace stbui

class StudioView;
class StbPanel : public juce::Component, private juce::Timer
{
public:
    static constexpr int W = 1500, H = 760;
    explicit StbPanel(StbProcessor &);
    ~StbPanel() override;
    void paint(juce::Graphics &) override;

    StbProcessor &proc;
    szoom::Sharp sharp;
    std::vector<szoom::Section> zoomSections();
    std::function<void()> onStudio, onFinish;
    juce::StringArray layoutProblems();
    void openPage(int, int = 0) {}                /* (the snapshot tool's call: no pages here) */

    int voice = 0;                               /* the voice the HARMONICS sliders show */
    int envGroup = 0;                            /* the envelope the ENVELOPE sliders show (voices 1-3, 4-6) */
    int shownParam = -1;                         /* the value display: the last parameter touched */
    double shownAt = -10.0;
    void touch(int p);
    void programMenu(juce::Rectangle<int> screen);
    void gestureMenu(int lane, juce::Component &at);
    void writeDialog();
    void dice();
    void stepProgram(int d);
    void message(const juce::String &m);
    juce::String msg;
    double msgAt = -10.0;

    struct Live {
        virtual ~Live() = default;
        virtual void poll() = 0;
    };
    template <class T, class... A> T *add(A &&...a);

private:
    void timerCallback() override;
    void build();
    void paintBackground(juce::Graphics &, float density);
    juce::Image background;
    float backgroundDensity = 0.0f;
    std::vector<std::unique_ptr<juce::Component>> parts;
    std::vector<Live *> live;
    std::vector<juce::Rectangle<float>> printed;   /* (the printed lines' and labels' boxes, for the check) */
    juce::Component::SafePointer<juce::AlertWindow> dialog;
    juce::Component::SafePointer<StbPanel> safeSelf{this};   /* (for the nested lambdas: MSVC reads `this` there as the lambda) */
};

class StbEditor : public juce::AudioProcessorEditor
{
public:
    explicit StbEditor(StbProcessor &);
    ~StbEditor() override;
    void resized() override;
    void showView(int v);                        /* 0: the panel, 1: STUDIO */
    bool sized = false;

private:
    StbProcessor &proc;
    juce::SharedResourcePointer<stbui::Fonts> fonts;   /* (before the panel: freed after it) */
    StbPanel panel;
    szoom::Driver zoom;
    swtd::Tips tips{this, "stablo9000", kTips};
    swtd::ValueEntry values{this, tips};
    swtd::HelpButton help{"stablo9000"};
    std::unique_ptr<welcome::Card> welcomeCard;
    std::unique_ptr<StudioView> studio;
    swtd::SoftWindow softWindow{*this};          /* Windows: drawn in software (SwtdPicture.h) */
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(StbEditor)
};
