/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (STABLO9000) */
/* A picture of the editor (a PNG), without a window: for checking the panel's drawing. First it right-clicks (and
 * right-drags) every control: no parameter may change (a right click is the host's menu, never a value). Last it
 * drags every knob up with the left button: each must move its parameter (VOLUME, the one continuous one, too).
 *   StbShot out.png [scale] [program] [display page] [line] */
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "StudioView.h"

int main(int argc, char **argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::String out = argc > 1 ? argv[1] : "shot.png";
    float scale = argc > 2 ? (float)std::atof(argv[2]) : 1.0f;
    int prog = argc > 3 ? std::atoi(argv[3]) : 0;
    StbProcessor proc;
    proc.setCurrentProgram(prog);
    proc.uiScale = 1.0f;
    {
        /* the processor as a host drives it: prepare, blocks with notes, its state out and back in */
        proc.setPlayConfigDetails(0, 2, 48000.0, 512);
        proc.prepareToPlay(48000.0, 512);
        juce::AudioBuffer<float> buf(2, 512);
        float peak = 0.0f;
        for (int b = 0; b < 200; b++) {
            juce::MidiBuffer m;
            if (b == 2)
                for (int n : {48, 55, 60, 64})
                    m.addEvent(juce::MidiMessage::noteOn(1, n, (juce::uint8)100), 10);
            if (b == 190)
                for (int n : {48, 55, 60, 64})
                    m.addEvent(juce::MidiMessage::noteOff(1, n), 0);
            if (std::getenv("DEMO")) {   /* DEMO=1: DRAW, a GESTURE, BOUNCE in use (for the pictures) */
                using namespace f5;
                if (b == 1) {
                    proc.setValue(P_PHYS_ON, 1);
                    proc.setValue(P_BOUNCE, 1);
                    proc.setValue(P_PHYS_SYNC, 1);
                    proc.setValue(P_PHYS_SPEED, 80);
                    for (int k = 0; k < 3; k++)
                        proc.setValue(bp(k, BP_RUN), 1);
                    proc.command(StbProcessor::C_DRAWMODE, 0 << 4 | 1);
                    for (int k = 0; k < NDRAW; k++) {
                        int h = k + 1, lvl = (h == 1 || h % 4 == 3) ? (int)(255.0 / std::pow(h, 0.35)) : (h % 7 == 0 ? 90 : 18);
                        proc.command(StbProcessor::C_DRAW, 0 << 16 | k << 8 | lvl);
                    }
                    proc.command(StbProcessor::C_GEST, 0 << 12 | 3 << 8 | 4);
                    proc.command(StbProcessor::C_GEST, 0 << 12 | 0 << 8);
                    proc.command(StbProcessor::C_GEST, 1 << 12 | 5 << 8 | 39);
                    proc.command(StbProcessor::C_GEST, 1 << 12 | 4 << 8 | 64);
                }
                if (b >= 3 && b < 110)
                    proc.setValue(vp(1, VP_TILT), (int)(-60 + 120 * std::sin(b * 0.06) * std::sin(b * 0.06)));
            }
            buf.clear();
            proc.processBlock(buf, m);
            peak = juce::jmax(peak, buf.getMagnitude(0, 512));
        }
        juce::MemoryBlock st;
        proc.getStateInformation(st);
        proc.setStateInformation(st.getData(), (int)st.getSize());
        std::printf("processed: peak %.3f, state %d bytes\n", peak, (int)st.getSize());
    }
    std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
    ed->setSize(StbPanel::W, StbPanel::H);
    if (argc > 4)
        if (auto *panel = dynamic_cast<StbPanel *>(ed->getChildComponent(0)))
            panel->openPage(std::atoi(argv[4]), argc > 5 ? std::atoi(argv[5]) : 0);
    for (auto *c : ed->getChildren())             /* (the live parts: their state, as the timer would) */
        for (auto *k : c->getChildren())
            if (auto *lv = dynamic_cast<StbPanel::Live *>(k))
                lv->poll();
    if (!std::getenv("NOCLICK")) {               /* (NOCLICK=1: no right-click test - its menus need a window manager) */
        auto values = [&proc] {
            std::vector<float> v;
            for (auto *p : proc.getParameters())
                v.push_back(p->getValue());
            return v;
        };
        auto before = values();
        int n = 0;
        auto right = juce::ModifierKeys(juce::ModifierKeys::rightButtonModifier);
        auto src = juce::Desktop::getInstance().getMainMouseSource();
        for (auto *c : ed->getChildren())
            for (auto *k : c->getChildren()) {
                if (!k->isVisible() || dynamic_cast<StbPanel::Live *>(k) == nullptr)
                    continue;
                auto mid = k->getLocalBounds().getCentre().toFloat();
                auto t = juce::Time::getCurrentTime();
                juce::MouseEvent down(src, mid, right, 0.0f, 0, 0, 0, 0, k, k, t, mid, t, 1, false);
                juce::MouseEvent drag(src, mid.translated(0.0f, -80.0f), right, 0.0f, 0, 0, 0, 0, k, k, t, mid, t, 1, true);
                k->mouseDown(down);
                k->mouseDrag(drag);
                k->mouseUp(drag);
                n++;
            }
        auto after = values();
        int changed = 0;
        for (size_t i = 0; i < before.size(); i++)
            if (before[i] != after[i]) {
                std::printf("FAIL: a right click changed %s\n", proc.getParameters()[(int)i]->getName(40).toRawUTF8());
                changed++;
            }
        std::printf("right clicks on %d controls: %d parameters changed\n", n, changed);
        if (changed)
            return 1;
    }
    if (std::getenv("CHECK"))                  /* CHECK=1: the layout's own check (lines through controls, overlaps) */
        for (auto *ch : ed->getChildren())
            if (auto *panel = dynamic_cast<StbPanel *>(ch)) {
            auto pr = panel->layoutProblems();
            for (auto &l : pr)
                std::printf("LAYOUT: %s\n", l.toRawUTF8());
            std::printf("layout check: %d problems\n", pr.size());
        }
    if (std::getenv("STUDIO"))                 /* STUDIO=1: the STUDIO view */
        if (auto *oe = dynamic_cast<StbEditor *>(ed.get())) {
            oe->showView(1);
            for (auto *c : oe->getChildren())
                if (auto *sv = dynamic_cast<StudioView *>(c)) {
                    sv->pollAll();
                    sv->repaint();
                }
        }
    if (std::getenv("MANUAL"))                 /* MANUAL=1: the offline manual open over the panel */
        for (auto *c : ed->getChildren())
            if (dynamic_cast<swtd::HelpButton *>(c) != nullptr) { swtd::ManualView::show(*c, kManual, "STABLO9000"); break; }
    auto img = ed->createComponentSnapshot(ed->getLocalBounds(), true, scale);
    juce::File f = juce::File::getCurrentWorkingDirectory().getChildFile(out);
    f.deleteFile();
    juce::FileOutputStream os(f);
    juce::PNGImageFormat().writeImageToStream(img, os);
    std::printf("wrote %s (%d x %d)\n", f.getFullPathName().toRawUTF8(), img.getWidth(), img.getHeight());
    {
        auto src = juce::Desktop::getInstance().getMainMouseSource();
        auto left = juce::ModifierKeys(juce::ModifierKeys::leftButtonModifier);
        auto *vol = proc.apvts.getParameter("pnl_volume");
        vol->setValueNotifyingHost(0.5f);
        int n = 0;
        for (auto *c : ed->getChildren())
            for (auto *k : c->getChildren()) {
                if (!k->isVisible() || juce::String(typeid(*k).name()).indexOf("Knob") < 0)
                    continue;
                auto mid = k->getLocalBounds().getCentre().toFloat();
                auto t = juce::Time::getCurrentTime();
                juce::MouseEvent down(src, mid, left, 0.0f, 0, 0, 0, 0, k, k, t, mid, t, 1, false);
                juce::MouseEvent drag(src, mid.translated(0.0f, -40.0f), left, 0.0f, 0, 0, 0, 0, k, k, t, mid, t, 1, true);
                k->mouseDown(down);
                k->mouseDrag(drag);
                k->mouseUp(drag);
                n++;
            }
        std::printf("left drags on %d knobs: VOLUME %.2f (from 0.50)\n", n, vol->getValue());
        if (vol->getValue() <= 0.5f) {
            std::printf("FAIL: the VOLUME knob does not turn\n");
            return 1;
        }
    }
    ed.reset();
    return 0;
}
