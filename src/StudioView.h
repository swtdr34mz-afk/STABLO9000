/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz */
/* STUDIO: every parameter of STABLO9000 on one page, in the look of D4WN (near black, cards, coloured strips, values
 * that glow). Left the six voices as channel strips (each with its own wave, its knobs, MULTIPLY, LINK and its level);
 * right the ENVELOPES with their curves, the DSP with the algorithm's own names, PHYSICS (the screen and one ball at a
 * time, picked by its tab) and GLOBAL (locations, morph, lock, assign, play). Knobs: drag, double-click for the
 * default, right-click for MIDI learn and the host's menu, the wheel for a step. */
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "SwtdHelp.h"

class StudioView : public juce::Component, private juce::Timer
{
public:
    explicit StudioView(StbProcessor &);
    ~StudioView() override { stopTimer(); }
    std::function<void()> onPanel;
    swtd::Found tipAt(juce::Component &c);
    void paint(juce::Graphics &) override;
    void paintOverChildren(juce::Graphics &) override;

    struct Live {
        virtual ~Live() = default;
        virtual void poll() = 0;
    };
    int ball = 0;                                /* the ball the PHYSICS card edits */
    void pollAll()
    {
        for (auto *l : live)
            l->poll();
    }

private:
    void timerCallback() override;
    template <class T, class... A> T *add(A &&...a);
    void programMenu(juce::Component &at);
    StbProcessor &proc;
    std::vector<std::unique_ptr<juce::Component>> parts;
    std::vector<Live *> live;
    std::vector<std::unique_ptr<Live>> modes;   /* (the DSP mode keys' names) */
    int shownProgram = -1;
    bool shownEdited = false;
    struct Card {
        juce::Rectangle<float> r;
        juce::String title;
        juce::Colour c;
    };
    std::vector<Card> cards;
};
