/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz */
/* The parameters of STABLO9000, an additive synth in the spirit of the Destiny+ Programma 900 2.0: six harmonic voices
 * (ODD, EVEN, PARTIALS, TILT, TUNE, OCTAVE, MULTIPLY, LINK), two envelopes (each for three voices, a one-shot ADSR or
 * a gate-triggered cycle), the three LOCATIONS (pan of the voice pairs), the spectral MORPH between two captured
 * states, HARMONIC LOCK, the voice assign mode, the DSP core (nine algorithms, three modes each, four parameters,
 * FILTER and MIX) and PHYSICS: five balls in a 250 x 250 square, each one moving a parameter. Every value an integer. */
#pragma once
#include <cstdint>

namespace f5
{
constexpr int NVOICE = 6, NBALL = 5, NALGO = 9;

/* a voice's own parameters, in their order */
enum VoiceParam { VP_ODD, VP_EVEN, VP_PART, VP_TILT, VP_TUNE, VP_OCT, VP_MULT, VP_LINK, NVP };
/* an envelope's: the mode and its four sliders (ADSR, or RATE / SPREAD / FADE / DEPTH in CYCLE) */
enum EnvParam { EP_MODE, EP_1, EP_2, EP_3, EP_4, NEP };
enum EnvMode { EM_ONESHOT, EM_CYCLE, NEMODE };
enum Assign { AS_POLY, AS_ROBIN, AS_CHANNEL, NASSIGN };
enum Algo { AL_DORCRINX, AL_TULIPS, AL_LORAXAGON, AL_PERELMAN, AL_GORBACHEV, AL_VECTOR, AL_PENTAGON, AL_UT88, AL_TWINQ };
/* a ball's own parameters */
enum BallParam { BP_RUN, BP_DEST, BP_DEPTH, BP_XW, BP_XA, BP_XF, BP_XP, BP_YW, BP_YA, BP_YF, BP_YP, BP_MAG, BP_MSTR, BP_MX, BP_MY, NBP };
enum BallWave { BW_SINE, BW_SQUARE, BW_TRI, NBWAVE };

enum Param {
    P_V1 = 0,                                       /* voice v, its parameter k: P_V1 + v * NVP + k */
    P_E1 = P_V1 + NVOICE * NVP,                     /* envelope g (voices 1-3, 4-6): P_E1 + g * NEP + k */
    P_LOC_A = P_E1 + 2 * NEP, P_LOC_B, P_LOC_C,
    P_MORPH, P_MORPH_ON, P_LOCK, P_ASSIGN, P_KEEP_PITCH,
    P_DSP_ON, P_DSP_ALGO, P_DSP_MODE, P_DSP_1, P_DSP_2, P_DSP_3, P_DSP_4, P_DSP_FILTER, P_DSP_MIX,
    P_PHYS_ON, P_PHYS_SPEED,
    P_B1,                                           /* ball b, its parameter k: P_B1 + b * NBP + k */
    P_VOLUME = P_B1 + NBALL * NBP, P_VEL, P_PB_RANGE, P_GLIDE,
    NPARAM
};
constexpr int vp(int v, int k) { return P_V1 + v * NVP + k; }
constexpr int ep(int g, int k) { return P_E1 + g * NEP + k; }
constexpr int bp(int b, int k) { return P_B1 + b * NBP + k; }

/* what a ball can move: the voices' six sliders, then the DSP's four, FILTER, MIX and MORPH (as the Programma app) */
constexpr int NDEST = NVOICE * 6 + 7;
int destParam(int d);                               /* the parameter a destination moves */
const char *destName(int d);                        /* "Odd harmonics 1" ... */

enum Kind : uint8_t {
    K_NUM,      /* a number as it is */
    K_SIGNED,   /* with its sign (+12, -3) */
    K_CHOICE,   /* a name from the list */
    K_ONOFF,
    K_PCT,      /* 0..127 as 0 .. 100 */
    K_PAN,      /* 0..127: L50 .. C .. R50 */
    K_PARTIALS, /* 0..127: the number of sinusoids, 1 .. 580 */
    K_MASK      /* the voices linked: a set of six */
};

struct ParamDef {
    const char *id;           /* the host's id (stable: saved projects) */
    const char *name;         /* the host's and the display's name */
    int lo, hi, def;
    Kind kind;
    const char *const *choice;
};

extern const ParamDef PARAMS[NPARAM];
extern const char *const ALGO_NAME[NALGO];
extern const char *const ALGO_SLIDER[NALGO][4];     /* what P1..P4 do in each algorithm */
extern const char *const ALGO_MODE[NALGO][3];
void paramText(int p, int v, char *out, int n);
int partialsOf(int v);                              /* PARTIALS 0..127 to the count of sinusoids (1 .. 580) */

/* the spectral morph's two captured states (the voices' six sliders) and the MIDI loop: kept in the program as the
 * template's "sequence" (a block of bytes) */
constexpr int SEQ_STEPS = 32;
struct SeqData {
    int16_t morph[2][NVOICE][6];
    uint8_t have[2];          /* (a state captured) */
    uint8_t length;           /* (unused, kept 0: the template's check) */
    uint8_t pad;
};
void seqClear(SeqData &s);

constexpr int NAME_LEN = 20;
struct Program {
    char name[NAME_LEN];
    int16_t p[NPARAM];
    SeqData seq;
};
void programInit(Program &p);                        /* the INIT PATCH */

} // namespace f5
