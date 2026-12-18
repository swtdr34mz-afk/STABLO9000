/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz */
/* STUDIO: every parameter of STABLO9000 on one page, for the DAW (the hardware pages its sliders; here nothing is
 * hidden): the six voices side by side, the envelopes, the locations and the rest, the DSP and the five balls. Each a
 * bar: drag it, double-click for its default, right-click for MIDI learn and the host's menu, the wheel for a step. */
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

    struct Bar;

private:
    void timerCallback() override;
    StbProcessor &proc;
    std::vector<std::unique_ptr<juce::Component>> bars;
    struct Group {
        juce::Rectangle<float> r;
        juce::String title;
    };
    std::vector<Group> groups;
    juce::TextButton back{"PANEL"};
};
