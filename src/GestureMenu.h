/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz */
/* GESTURE: a lane's right-click menu (record, length, depth, target, clear), the same on the panel and in STUDIO */
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

namespace stbui
{
inline void gestureCmd(StbProcessor &proc, int lane, int op, int val = 0) { proc.command(StbProcessor::C_GEST, lane << 12 | op << 8 | (val & 255)); }

inline void gestureMenu(StbProcessor &proc, int l, juce::Component &at)
{
    using E = f5::Engine;
    const auto q = proc.seqCopy();
    const int depth = 127 - q.gAtten[l];
    juce::PopupMenu m;
    m.addSectionHeader("GESTURE " + juce::String(l + 1) + ": " + (q.gDest[l] ? juce::String(f5::destName(q.gDest[l] - 1)) : juce::String("the first knob moved")));
    m.addItem(1, q.gHave[l] ? "Record again" : "Record");
    m.addItem(2, "Record any knob");
    juce::PopupMenu len, dep, tgt;
    for (int i : {3, 4, 0, 1, 2})
        len.addItem(10 + i, f5::GEST_LEN_NAME[i], true, q.gLen[l] == i);
    for (int d = 1; d <= 4; d++)
        dep.addItem(20 + d, juce::String(d * 25) + "%", true, std::abs(depth - (d * 127) / 4) <= 2);
    tgt.addItem(100, "The first knob moved", true, q.gDest[l] == 0);
    for (int d = 0; d < f5::NDEST; d++)
        tgt.addItem(101 + d, f5::destName(d), true, q.gDest[l] == d + 1);
    m.addSubMenu("Length", len);
    m.addSubMenu("Depth", dep);
    m.addSubMenu("Target", tgt);
    m.addItem(3, "Clear", q.gHave[l] || q.gDest[l]);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&at), [&proc, l](int r) {
        if (r == 1)
            gestureCmd(proc, l, E::G_REC);
        else if (r == 2) {
            gestureCmd(proc, l, E::G_DEST, 0);
            gestureCmd(proc, l, E::G_REC);
        } else if (r == 3)
            gestureCmd(proc, l, E::G_CLEAR);
        else if (r >= 10 && r < 20)
            gestureCmd(proc, l, E::G_LEN, r - 10);
        else if (r > 20 && r <= 24)
            gestureCmd(proc, l, E::G_DEPTH, ((r - 20) * 127) / 4);
        else if (r >= 100)
            gestureCmd(proc, l, E::G_DEST, r - 100);
    });
}
} // namespace stbui
