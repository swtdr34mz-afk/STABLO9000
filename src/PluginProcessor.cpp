/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (STABLO9000) */
#include "PluginProcessor.h"
#include "../common/SwtdGesture.h"
#include "SwtdPresets.h"
#include <algorithm>
#include <cmath>
#include "PanelDialog.h"
#include "Welcome.h"
#include "WindowSize.h"
#include "PluginEditor.h"
#include "BinaryData.h"
#include "SwtdFolder.h"

using namespace f5;

/* ------------------------------------------------------------------------------- parameters --- */
juce::AudioProcessorValueTreeState::ParameterLayout StbProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (int p = 0; p < NPARAM; p++) {
        const ParamDef &d = PARAMS[p];
        layout.add(std::make_unique<juce::AudioParameterInt>(
            juce::ParameterID{d.id, 1}, d.name, d.lo, d.hi, d.def,
            juce::AudioParameterIntAttributes().withStringFromValueFunction([p](int v, int) {
                char t[32];
                paramText(p, v, t, sizeof t);
                return juce::String(t);
            })));
    }
    layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"host_sync", 1}, "Host Sync", true));
    layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"warmup", 1}, "Warm-Up", true));
    layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"quality", 1}, "Quality",
                                                            juce::StringArray{"ECO (2x)", "HIGH (4x)"}, 1));
    layout.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{"transpose", 1}, "Transpose", -2, 2, 0));
    layout.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{"master_coarse", 1}, "Master Coarse", -12, 12, 0));
    layout.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{"master_fine", 1}, "Master Fine", -50, 50, 0));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"volume", 1}, "Volume", juce::NormalisableRange<float>(0.0f, 1.0f), 0.7f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction([](float v, int) {
            return v <= 0.0001f ? juce::String("-inf") : juce::String(20.0f * std::log10(v * v * 2.0f), 1) + " dB";
        })));
    return layout;
}

StbProcessor::StbProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "STABLO9000", createLayout())
{
    for (int p = 0; p < NPARAM; p++)
        params[p] = apvts.getParameter(PARAMS[p].id);
    keepLegacyBank();
    loadUserPrograms();
    live = FACTORY[0];
    applyProgram(FACTORY[0], true);
    setupRemote();
}

void StbProcessor::loadSound(const Program &p)
{
    compare = false;
    applyProgram(p, true);
    setProgramName(juce::String(p.name));
    updateHostDisplay(ChangeDetails().withProgramChanged(true));
}

/* the phone remote: filter, envelopes, effects, arp / seq / unison / glide, HOLD, PANIC and the programs (< >) */
void StbProcessor::setupRemote()
{
    using K = swtd::remote::Kind;
    for (auto [id, label] : {std::pair{"v1_odd", "Odd 1"}, {"v1_even", "Even 1"}, {"v1_part", "Partials 1"}, {"v1_tilt", "Tilt 1"},
                             {"morph", "Morph"}})
        remote.addParam(id, label, "HARMONICS");
    for (auto [id, label] : {std::pair{"e1_1", "Env A"}, {"e1_2", "Env D"}, {"e1_3", "Env S"}, {"e1_4", "Env R"}})
        remote.addParam(id, label, "ENVELOPE");
    for (auto [id, label] : {std::pair{"dsp_1", "DSP 1"}, {"dsp_2", "DSP 2"}, {"dsp_3", "DSP 3"}, {"dsp_4", "DSP 4"},
                             {"dsp_filter", "Filter"}, {"dsp_mix", "Mix"}, {"pnl_volume", "Volume"}})
        remote.addParam(id, label, "DSP");
    remote.addParam("dsp_on", "DSP", "PERFORM", K::toggle);
    remote.addParam("phys_on", "Physics", "PERFORM", K::toggle);
    remote.addParam("morph_on", "Morph", "PERFORM", K::toggle);
    remote.addParam("lock", "Lock", "PERFORM", K::toggle);
    remote.addAction("loop", "Loop", "PERFORM", [this] { command(C_LOOP); }, K::pad);
    remote.setLitGetter("loop", [this] { return looperState.load() != 0; });
    remote.addAction("panic", "Panic", "PERFORM", [this] { command(C_PANIC); }, K::pad);
    remote.setPresetHooks([this](int d) {
                              const int n = programCount();
                              if (n > 0)
                                  setCurrentProgram((juce::jlimit(0, n - 1, getCurrentProgram()) + d + n) % n);
                          },
                          [this] { return programName(); });
    remote.start();
}


int StbProcessor::value(int p) const { return (int)std::lround(params[p]->convertFrom0to1(params[p]->getValue())); }
void StbProcessor::setValue(int p, int v)
{
    auto *q = params[p];
    v = juce::jlimit(PARAMS[p].lo, PARAMS[p].hi, v);
    swtd::gestureBegin(q);
    q->setValueNotifyingHost(q->convertTo0to1((float)v));
    swtd::gestureEnd(q);
}

void StbProcessor::command(Cmd c, int v)
{
    int s1, n1, s2, n2;
    fifo.prepareToWrite(1, s1, n1, s2, n2);
    if (n1 > 0)
        cmds[(size_t)s1] = {(int)c, v};
    else if (n2 > 0)
        cmds[(size_t)s2] = {(int)c, v};
    fifo.finishedWrite(n1 + n2);
}

/* ------------------------------------------------------------------------------- programs --- */
void StbProcessor::applyProgram(const Program &p0, bool toHost)
{
    Program p = p0;
    {
        juce::SpinLock::ScopedLockType lock(progLock);
        pending = p;
        live = p;
    }
    if (toHost)
        for (int i = 0; i < NPARAM; i++)
            params[i]->setValueNotifyingHost(params[i]->convertTo0to1((float)p.p[i]));
    /* (the parameters first, the flag last: no block takes the new program with the old values) */
    pendingSet.store(true);
}

const Program &StbProcessor::storedProgram() const
{
    return program < NFACTORY ? FACTORY[program] : userPrograms[(size_t)(program - NFACTORY)];
}

void StbProcessor::setCurrentProgram(int index)
{
    if (index < 0 || index >= programCount())
        return;
    program = index;
    compare = false;
    applyProgram(storedProgram(), true);
    updateHostDisplay(ChangeDetails().withProgramChanged(true));
}

const juce::String StbProcessor::getProgramName(int index)
{
    if (index >= 0 && index < NFACTORY)
        return juce::String(FACTORY[index].name);
    if (index >= NFACTORY && index < programCount())
        return juce::String(userPrograms[(size_t)(index - NFACTORY)].name);
    return {};
}

juce::String StbProcessor::programName() const
{
    juce::SpinLock::ScopedLockType lock(progLock);
    return juce::String(live.name);
}
void StbProcessor::setProgramName(const juce::String &n)
{
    juce::SpinLock::ScopedLockType lock(progLock);
    std::snprintf(live.name, NAME_LEN, "%s", n.substring(0, NAME_LEN - 1).toRawUTF8());
}
SeqData StbProcessor::seqCopy() const
{
    juce::SpinLock::ScopedLockType lock(progLock);
    return live.seq;
}
int StbProcessor::chordNotes() const { return 0; }

Program StbProcessor::currentProgram() const
{
    Program p;
    {
        juce::SpinLock::ScopedLockType lock(progLock);
        p = live;
    }
    for (int i = 0; i < NPARAM; i++)
        p.p[i] = (int16_t)value(i);
    return p;
}

bool StbProcessor::edited() const
{
    if (program < 0 || program >= f5::NFACTORY + (int)userPrograms.size())
        return false;
    const Program &s = storedProgram();
    for (int i = 0; i < NPARAM; i++)
        if (value(i) != s.p[i])
            return true;
    return false;
}

void StbProcessor::setCompare(bool on)
{
    if (on == compare)
        return;
    if (on) {
        editKept = currentProgram();
        compare = true;
        applyProgram(storedProgram(), true);
    } else {
        compare = false;
        applyProgram(editKept, true);
    }
}

juce::File StbProcessor::programFolder() { return swtd::folder::of("STABLO9000").getChildFile("Programs"); }

void StbProcessor::programToXml(const Program &p, juce::XmlElement &x)
{
    x.setAttribute("name", juce::String(p.name));
    x.setAttribute("version", 1);
    for (int i = 0; i < NPARAM; i++)
        x.setAttribute(PARAMS[i].id, (int)p.p[i]);
    juce::MemoryBlock mb(&p.seq, sizeof p.seq);
    x.setAttribute("seq", mb.toBase64Encoding());
}

bool StbProcessor::programFromXml(const juce::XmlElement &x, Program &p)
{
    programInit(p);
    std::snprintf(p.name, NAME_LEN, "%s", x.getStringAttribute("name", "Program").substring(0, NAME_LEN - 1).toRawUTF8());
    for (int i = 0; i < NPARAM; i++)
        p.p[i] = (int16_t)juce::jlimit(PARAMS[i].lo, PARAMS[i].hi, x.getIntAttribute(PARAMS[i].id, PARAMS[i].def));
    juce::MemoryBlock mb;
    /* (a program from an older version has a shorter block: the rest, DRAW and GESTURE, stays empty) */
    seqClear(p.seq);
    if (mb.fromBase64Encoding(x.getStringAttribute("seq")) && mb.getSize() > 0 && mb.getSize() <= sizeof p.seq)
        std::memcpy(&p.seq, mb.getData(), mb.getSize());
    if (p.seq.length > SEQ_STEPS)
        p.seq.length = SEQ_STEPS;
    return true;
}

void StbProcessor::keepLegacyBank() {}

void StbProcessor::loadUserPrograms()
{
    userPrograms.clear();
    userFiles.clear();
    userCategories.clear();
    /* every subfolder is a category (Bass, Pads ...); loose files first, the old bank (Legacy) last */
    for (auto &e : swtd::presets::scan(programFolder(), "*.stb", {"STABLO9000"}))
        if (auto &f = e.file; auto xml = juce::XmlDocument::parse(f))
            if (xml->hasTagName("STBPROGRAM")) {
                Program p;
                if (programFromXml(*xml, p)) {
                    userPrograms.push_back(p);
                    userFiles.push_back(f);
                    userCategories.push_back(e.category);
                }
            }
}

int StbProcessor::writeProgram(const juce::String &name)
{
    auto clean = name.trim().substring(0, NAME_LEN - 1);
    if (clean.isEmpty())
        return -1;
    Program p = currentProgram();
    std::snprintf(p.name, NAME_LEN, "%s", clean.toRawUTF8());
    juce::XmlElement xml("STBPROGRAM");
    programToXml(p, xml);
    auto folder = programFolder();
    folder.createDirectory();
    if (!xml.writeTo(folder.getChildFile(juce::File::createLegalFileName(clean) + ".stb")))
        return -1;
    setProgramName(clean);
    loadUserPrograms();
    for (size_t i = 0; i < userPrograms.size(); i++)
        if (juce::String(userPrograms[i].name) == clean) {
            program = NFACTORY + (int)i;
            updateHostDisplay(ChangeDetails().withProgramChanged(true));
            return program;
        }
    return -1;
}

bool StbProcessor::isBusesLayoutSupported(const BusesLayout &layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void StbProcessor::prepareToPlay(double sampleRate, int)
{
    glide.prepare(sampleRate, params);
    uiMidi.reset(sampleRate);
    engine.prepare(sampleRate);
    if (!warmedUp) {                             /* (the first start only: as a hardware synth switched on cold) */
        warmedUp = true;
        if (apvts.getRawParameterValue("warmup")->load() > 0.5f)
            engine.startWarmUp();
    }
    Program cur = currentProgram();             /* (it takes the lock itself: not inside it) */
    {
        juce::SpinLock::ScopedLockType lock(progLock);
        pending = cur;
    }
    pendingSet.store(true);
    sentVoices = -1;
    lastGain = -1.0f;
    std::fill(std::begin(mpeHeld), std::end(mpeHeld), 0);   /* (a lost note-off must not switch MPE on later) */
}

void StbProcessor::clearHeld()
{
    for (bool &h : held)
        h = false;
    nHeld = 0;
}

void StbProcessor::handleMidi(const juce::MidiMessage &m)
{
    const int ch = m.getChannel();
    /* MPE switches itself on: the controller's MPE message (RPN 6 on channel 1), or notes held on two member
       channels (2..16) at once */
    if (ch >= 1 && ch <= 16) {
        if (m.isController()) {
            const int c = m.getControllerNumber(), v = m.getControllerValue();
            if (c == 101) mpeRpn[ch][0] = v;
            else if (c == 100) mpeRpn[ch][1] = v;
            else if (c == 6 && ch == 1 && mpeRpn[1][0] == 0 && mpeRpn[1][1] == 6) mpeOn = v > 0;
        } else if (ch >= 2 && m.isNoteOn()) {
            for (int c = 2; c <= 16; c++) if (c != ch && mpeHeld[c] > 0) mpeOn = true;
            mpeHeld[ch]++;
        } else if (ch >= 2 && m.isNoteOff() && mpeHeld[ch] > 0) mpeHeld[ch]--;
    }
    engine.setMpe(mpeOn.load());
    /* a learned CC comes first (the fixed CCs below skip it); an MPE note's own CCs stay the note's */
    if (midiLearn.handle(m, *this, mpeOn.load() && ch >= 2))
        return;
    if (m.isNoteOn()) {
        int n = juce::jlimit(0, 127, m.getNoteNumber() + 12 * transpose);
        if (!held[n]) {
            held[n] = true;
            nHeld++;
        }
        engine.noteChannel(ch);
        engine.noteOn(n, m.getFloatVelocity());
        engine.noteChannel(0);
    } else if (m.isNoteOff()) {
        int n = juce::jlimit(0, 127, m.getNoteNumber() + 12 * transpose);
        if (held[n]) {
            held[n] = false;
            nHeld--;
        }
        engine.noteOff(n);
    } else if (m.isPitchWheel())
        engine.mpeBend(ch, (float)(m.getPitchWheelValue() - 8192) / 8192.0f);
    else if (m.isChannelPressure())
        engine.mpePressure(ch, (float)m.getChannelPressureValue() / 127.0f);
    else if (m.isAftertouch())
        engine.pressure((float)m.getAfterTouchValue() / 127.0f);
    else if (m.isSustainPedalOn() || m.isSustainPedalOff())
        engine.sustain(m.isSustainPedalOn());
    else if (m.isController()) {
        int cc = m.getControllerNumber();
        float v = (float)m.getControllerValue() / 127.0f;
        if (cc == 74 && mpeOn.load() && ch >= 2) { engine.mpeSlide(ch, v); return; }   /* (MPE slide: that note's) */
        switch (cc) {
        case 1: engine.modWheel(v); break;
        case 2: engine.breath(v); break;
        case 4: engine.foot(v); break;
        case 11: engine.expression(v); break;
        case 120: engine.panic(); clearHeld(); break;
        case 123: engine.allOff(); clearHeld(); break;
        case 121:
            engine.bend(0.0f);
            engine.modWheel(0.0f);
            engine.pressure(0.0f);
            engine.sustain(false);
            break;
        default: break;
        }
    } else if (m.isAllNotesOff() || m.isAllSoundOff()) {
        engine.allOff();
        std::fill(std::begin(mpeHeld), std::end(mpeHeld), 0);   /* (a lost note-off must not switch MPE on later) */
        clearHeld();
    }
}

void StbProcessor::processBlock(juce::AudioBuffer<float> &buffer, juce::MidiBuffer &midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    float *L = buffer.getWritePointer(0), *R = buffer.getWritePointer(buffer.getNumChannels() > 1 ? 1 : 0);

    /* a whole program (a program change, a project): its sequence and chord, then the parameters below */
    if (pendingSet.exchange(false)) {
        Program p;
        bool got = false;
        {
            juce::SpinLock::ScopedTryLockType lock(progLock);   /* (never wait for the message thread here) */
            if (lock.isLocked()) {
                p = pending;
                got = true;
            }
        }
        if (!got)
            pendingSet.store(true);                              /* busy: the next block */
        else {
            engine.setProgram(p);
            for (int i = 0; i < NPARAM; i++) {
                sent[i] = p.p[i];
                glide.to(i, (float)p.p[i], true);      /* (a whole program: no gliding) */
            }
        }
    }
    /* the parameters, when they change */
    for (int i = 0; i < NPARAM; i++) {
        int v = (int)std::lround(params[i]->convertFrom0to1(params[i]->getValue()));
        if (v != sent[i]) {
            if (!glide.to(i, (float)v))
                engine.setParam(i, (float)v);
            sent[i] = (int16_t)v;
        }
    }
    glide.settle([&](int i, float v) { engine.setParam(i, v); });
    transpose = (int)std::lround(apvts.getRawParameterValue("transpose")->load());
    engine.setQuality(apvts.getRawParameterValue("quality")->load() > 0.5f ? 1 : 0);
    if (apvts.getRawParameterValue("warmup")->load() < 0.5f)
        engine.stopWarmUp();
    warmNow.store(engine.warmUp());
    engine.setTune((int)std::lround(apvts.getRawParameterValue("master_coarse")->load()),
                   (int)std::lround(apvts.getRawParameterValue("master_fine")->load()));

    /* the panel's commands */
    {
        int s1, n1, s2, n2;
        fifo.prepareToRead(fifo.getNumReady(), s1, n1, s2, n2);
        auto run = [&](const Command &c) {
            switch (c.c) {
            case C_RECORD: engine.seqRecord(c.v != 0); break;
            case C_REST: engine.seqRest(); break;
            case C_TIE: engine.seqTie(); break;
            case C_BACK: engine.seqBack(); break;
            case C_HOLD: engine.hold(c.v != 0); break;
            case C_ACCENT: engine.seqAccent(); break;
            case C_STEP: engine.seqToggleStep(c.v); break;
            case C_SETNOTE: engine.seqSetNote(c.v & 255, (c.v >> 8) & 255, (c.v >> 16) & 255); break;
            case C_SETACC: engine.seqToggleAccentAt(c.v); break;
            case C_SETLEN: engine.seqSetLength(c.v); break;
            case C_PANIC: engine.panic(); clearHeld(); break;
            case C_MORPH: engine.captureMorph(c.v); break;
            case C_LOOP: engine.looperPress(); break;
            case C_DRAW: engine.drawSet((c.v >> 16) & 255, (c.v >> 8) & 255, c.v & 255); break;
            case C_DRAWMODE: engine.drawMode(c.v >> 4, c.v & 15); break;
            case C_GEST: engine.gesture((c.v >> 12) & 15, (c.v >> 8) & 15, c.v & 255); break;
            default: break;
            }
        };
        for (int i = 0; i < n1; i++)
            run(cmds[(size_t)(s1 + i)]);
        for (int i = 0; i < n2; i++)
            run(cmds[(size_t)(s2 + i)]);
        fifo.finishedRead(n1 + n2);
    }

    /* the host's tempo and position */
    /* (the standalone keeps its own clock: no host to follow) */
    bool sync = apvts.getRawParameterValue("host_sync")->load() > 0.5f && wrapperType != wrapperType_Standalone;
    double bpm = 120.0, ppq = 0.0;
    bool playing = false;
    if (auto *ph = getPlayHead())
        if (auto pos = ph->getPosition()) {
            if (auto b = pos->getBpm())
                bpm = *b;
            playing = pos->getIsPlaying();
            if (auto q = pos->getPpqPosition())
                ppq = *q;
        }
    engine.host(playing, ppq, bpm, sync);

    uiMidi.removeNextBlockOfMessages(midi, n);

    int done = 0;
    auto render = [&](int from, int len) {
        glide.render(len, [&](int i, float v) { engine.setParam(i, v); },
                     [&](int at, int k) { engine.render(L + from + at, R + from + at, k); });
    };
    for (const auto meta : midi) {
        int at = juce::jlimit(0, n, meta.samplePosition);
        if (at > done) {
            render(done, at - done);
            done = at;
        }
        handleMidi(meta.getMessage());
    }
    if (n > done)
        render(done, n - done);

    /* for the editor: the scope (mono), from the newest rising zero crossing that leaves SCOPE_N samples after it */
    {
        float peak = 0.0f;
        for (int i = 0; i < n; i++) {
            float s = 0.5f * (L[i] + R[i]);
            scopeRing[scopeW] = s;
            scopeW = (scopeW + 1) & 2047;
            peak = std::max(peak, std::fabs(s));
        }
        int start = (scopeW - SCOPE_N - 1) & 2047;
        for (int back = 0; back < 2048 - SCOPE_N - 2; back++) {
            int i = (scopeW - SCOPE_N - 1 - back) & 2047;
            if (scopeRing[i] <= 0.0f && scopeRing[(i + 1) & 2047] > 0.0f) { start = (i + 1) & 2047; break; }
        }
        for (int i = 0; i < SCOPE_N; i++)
            scope[i].store(scopeRing[(start + i) & 2047], std::memory_order_relaxed);
        scopeLevel.store(peak, std::memory_order_relaxed);
        scopeSeq.fetch_add(1, std::memory_order_relaxed);
    }
    for (int v = 0; v < NOSC; v++) {
        voiceLevel[v].store(engine.voiceLevel(v), std::memory_order_relaxed);
        voiceNote[v].store(engine.voiceNote(v), std::memory_order_relaxed);
    }
    for (int b = 0; b < f5::NBALL; b++) {
        ballX[b].store(engine.ballX(b), std::memory_order_relaxed);
        ballY[b].store(engine.ballY(b), std::memory_order_relaxed);
    }
    looperState.store(engine.looperState(), std::memory_order_relaxed);
    for (int l = 0; l < f5::NGEST; l++) {
        gestState[l].store(engine.gestureState(l), std::memory_order_relaxed);
        gestPhase[l].store(engine.gesturePhase(l), std::memory_order_relaxed);
    }
    for (int b = 0; b < f5::NBALL; b++)
        ballHits[b].store(engine.ballHits(b), std::memory_order_relaxed);
    seqStepNow.store(engine.seqStep(), std::memory_order_relaxed);
    recStepNow.store(engine.seqRecStep(), std::memory_order_relaxed);
    seqTransNow.store(engine.seqTransposition(), std::memory_order_relaxed);
    recording.store(engine.seqRecording(), std::memory_order_relaxed);
    beatLed.store(engine.clockBeat(), std::memory_order_relaxed);
    lfoNow[0].store(engine.lfoValue(0), std::memory_order_relaxed);
    bpmNow.store(engine.bpmNow(), std::memory_order_relaxed);
    holdNow.store(engine.holding(), std::memory_order_relaxed);
    overloadNow.store(engine.overload(), std::memory_order_relaxed);
    keysHeld.store(nHeld, std::memory_order_relaxed);
    /* what the engine changed itself: the sequence, the chord */
    {
        const Program &ep = engine.program();
        juce::SpinLock::ScopedTryLockType lock(progLock);
        if (lock.isLocked() && !pendingSet.load()) {
            std::memcpy(&live.seq, &ep.seq, sizeof live.seq);
        }
    }

    float vol = apvts.getRawParameterValue("volume")->load();
    float gain = vol * vol * 2.0f;
    if (lastGain < 0.0f)
        lastGain = gain;
    buffer.applyGainRamp(0, 0, n, lastGain, gain);
    if (buffer.getNumChannels() > 1)
        buffer.applyGainRamp(1, 0, n, lastGain, gain);
    lastGain = gain;
    meter.store(juce::jmax(buffer.getMagnitude(0, 0, n), meter.load() * 0.8f), std::memory_order_relaxed);
    for (int c = 2; c < buffer.getNumChannels(); c++)
        buffer.clear(c, 0, n);
}

/* ------------------------------------------------------------------------------ state --- */
void StbProcessor::getStateInformation(juce::MemoryBlock &destData)
{
    auto state = apvts.copyState();
    state.setProperty("program", program, nullptr);
    state.setProperty("programName", getProgramName(program), nullptr);   /* (found by name if the list changed) */
    state.setProperty("uiScale", (double)uiScale.load(), nullptr);
    state.setProperty("uiScaleSet", uiScaleSet.load(), nullptr);
    state.setProperty("uiView", uiView.load(), nullptr);
    state.setProperty("mpe", mpeOn.load(), nullptr);
    midiLearn.save(state, *this);
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    auto *pg = xml->createNewChildElement("STBPROGRAM");
    programToXml(currentProgram(), *pg);
    copyXmlToBinary(*xml, destData);
}

void StbProcessor::setStateInformation(const void *data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
    if (!xml || !xml->hasTagName(apvts.state.getType()))
        return;
    Program p;
    bool hasProg = false;
    if (auto *pg = xml->getChildByName("STBPROGRAM")) {
        hasProg = programFromXml(*pg, p);
        xml->removeChildElement(pg, true);
    }
    auto state = juce::ValueTree::fromXml(*xml);
    program = juce::jlimit(0, juce::jmax(0, programCount() - 1), (int)state.getProperty("program", 0));
    if (state.hasProperty("programName")) {   /* (a preset added or removed keeps the right one) */
        const auto want = state.getProperty("programName").toString();
        if (getProgramName(program) != want)
            for (int i = 0; i < programCount(); i++)
                if (getProgramName(i) == want) {
                    program = i;
                    break;
                }
    }
    state.removeProperty("programName", nullptr);
    program = juce::jlimit(0, juce::jmax(0, programCount() - 1), program);   /* (never past the list: COMPARE reads it) */
    uiScale = (float)(double)state.getProperty("uiScale", 0.9);
    uiScaleSet = (bool)state.getProperty("uiScaleSet", false);
    uiView = (int)state.getProperty("uiView", 0);
    mpeOn = (bool)state.getProperty("mpe", false);
    midiLearn.load(state, *this);
    apvts.replaceState(state);
    if (hasProg) {
        /* the parameters came with the state; the sequence, chord and name with the program */
        for (int i = 0; i < NPARAM; i++)
            p.p[i] = (int16_t)value(i);
        applyProgram(p, false);
    }
}

juce::AudioProcessorEditor *StbProcessor::createEditor() { return new StbEditor(*this); }

juce::AudioProcessor *JUCE_CALLTYPE createPluginFilter() { return new StbProcessor(); }
