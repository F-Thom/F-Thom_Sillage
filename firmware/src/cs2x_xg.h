/* SPDX-License-Identifier: GPL-3.0-only
 * (CS2X) The Yamaha CS2x's XG effect data, from its Data List (Multilingual, 2nd ed.):
 *   - Effect Type List, Reverb Types (p. 21): each type's MSB / LSB;
 *   - Effect Parameter List (p. 21): HALL1 .. PLATE and WHITE ROOM .. BASEMENT, Reverb Parameters 1..16;
 *   - the value tables #3 (EQ / filter frequency), #4 (reverb time), #5 (delay time), #11 (room dimensions) (p. 25, 26);
 *   - Effect Type List, Chorus Types (p. 21); Effect Parameter List (pp. 21, 22): CHORUS1..4 and CELESTE1..4,
 *     FLANGER1..3, SYMPHONIC, ENSEMBLE DETUNE, PHASER 1, their chorus-block parameters;
 *   - the value tables #1 (LFO frequency), #2 (modulation delay offset) (p. 25);
 *   - Variation Types (p. 21) and the Effect Parameter List's variation-block tables (pp. 21..24), the value tables
 *     #6 .. #10 (room size, delay, compressor attack, release, ratio) (pp. 25, 26); MIDI Data Table <1-2>: Variation
 *     Type at 02 01 40, Parameter 1..10 at 42..55 (two bytes each), 11..16 at 70..75, Return .. Part at 56..5B; the
 *     Current Performance Common's Vari. Type at 60 00 44, Vari. Param 1..5, 10 at 46..51;
 *   - MIDI Data Table <1-2>, MIDI Parameter Change table (EFFECT 1) (p. 31): Reverb Type at 02 01 00 (2 bytes),
 *     Reverb Parameter 1..10 at 02 01 02..0B, 11..16 at 02 01 10..15; Chorus Type at 02 01 20, its Parameters at
 *     22..2B, 30..35; the native Current Performance Common's Reverb Type at 60 00 40, Chorus Type at 60 00 42.
 * Included by params.c (the formats) and used by cs2x.c (the SysEx). Values are the XG data bytes as sent. */
#ifndef CS2X_XG_H
#define CS2X_XG_H
#if SILLAGE_CS2X

/* a page of FX > CS2X REVERB 1..4, CHORUS 1..5, VARI 1..6 (params.c PAGES; its knobs are G_CSR_*, G_CSC_*, G_CSV_*) */
#define CS2X_PAGE(pg) ((pg)->scope == SC_GLOBAL && (pg)->id[0] >= G_CSR_TYPE && (pg)->id[0] <= G_CSV_P16)
static const char *const N_CSMONO[] = {"MONO", "STEREO", 0};   /* CHORUS's INPUT, PHASER's DIFFUSE .. */

/* FX > CS2X REVERB 1's TYPE: 0 "--" (Sillage sends nothing), then the CS2x's 13 Reverb Types in the Data List's order */
#define CSR_TYPES 14u
static const char *const N_CSRTYPE[CSR_TYPES + 1u] = {"--", "NO FX", "HALL 1", "HALL 2", "ROOM 1", "ROOM 2", "ROOM 3",
                                                      "STAGE 1", "STAGE 2", "PLATE", "WHITE", "TUNNEL", "CANYON",
                                                      "BASEMNT", 0};
/* .. each one's Reverb Type MSB << 8 | LSB (index 0: unused) */
static const uint16_t CSR_TYPE_ML[CSR_TYPES] = {0, 0x0000, 0x0100, 0x0101, 0x0200, 0x0201, 0x0202,
                                                0x0300, 0x0301, 0x0400, 0x1000, 0x1100, 0x1200, 0x1300};
#define CSR_NONE 0
#define CSR_NOFX 1
#define CSR_WHITE 10                   /* WHITE ROOM, TUNNEL, CANYON, BASEMENT: Parameters 6..9 (Width .. Wall Vary) too */
static int csr_room(int32_t type) { return type >= CSR_WHITE && type < (int32_t)CSR_TYPES; }

/* FX > CS2X CHORUS 1's TYPE: 0 "--" (Sillage sends nothing), then the CS2x's 15 Chorus Types in the Data List's order
 * (7 letters at most: params.c param_format) */
#define CSC_TYPES 16u
static const char *const N_CSCTYPE[CSC_TYPES + 1u] = {"--", "NO FX", "CHORUS1", "CHORUS2", "CHORUS3", "CHORUS4",
                                                      "CELEST1", "CELEST2", "CELEST3", "CELEST4", "FLANGE1",
                                                      "FLANGE2", "FLANGE3", "SYMPHON", "ENS DET", "PHASER", 0};
static const uint16_t CSC_TYPE_ML[CSC_TYPES] = {0, 0x0000, 0x4100, 0x4101, 0x4102, 0x4108, 0x4200, 0x4201, 0x4202,
                                                0x4208, 0x4300, 0x4301, 0x4308, 0x4400, 0x5700, 0x4800};
/* the types' families, which share a parameter list; "--" and NO FX: CHORUS's (their cards stay live) */
enum { CSF_CHO, CSF_FLG, CSF_SYM, CSF_ENS, CSF_PHA };   /* CHORUS and CELESTE, FLANGER, SYMPHONIC, ENS. DETUNE, PHASER */
static uint32_t csc_family(int32_t t) { return t < 10 ? CSF_CHO : t < 13 ? CSF_FLG : t == 13 ? CSF_SYM : t == 14 ? CSF_ENS : CSF_PHA; }
/* each CHORUS card's Chorus Parameter number, by family (0: the family lacks it), in G_CSC_LFOF .. G_CSC_RDLY's order.
 * Chorus-block parameters only (11..13 of CHORUS .. SYMPHONIC, the EQ of ENSEMBLE DETUNE: the variation block's) */
static const uint8_t CSC_PARAM[17][5] = {
    /*             CHO FLG SYM ENS PHA */
    /* LFO FREQ */ {1, 1, 1, 0, 1},
    /* DEPTH    */ {2, 2, 2, 0, 2},
    /* DRY/WET  */ {10, 10, 10, 10, 10},
    /* FEEDBACK */ {3, 3, 0, 0, 4},
    /* DLY OFS  */ {4, 4, 3, 0, 0},
    /* INPUT    */ {15, 0, 0, 0, 0},                  /* Input Mode mono / stereo */
    /* PH DIFF  */ {0, 14, 0, 0, 0},                  /* LFO Phase Difference */
    /* EQ LO F  */ {6, 6, 6, 0, 6},
    /* EQ LO G  */ {7, 7, 7, 0, 7},
    /* EQ HI F  */ {8, 8, 8, 0, 8},
    /* EQ HI G  */ {9, 9, 9, 0, 9},
    /* PH OFS   */ {0, 0, 0, 0, 3},                   /* Phase Shift Offset */
    /* STAGE    */ {0, 0, 0, 0, 11},
    /* DIFFUSE  */ {0, 0, 0, 0, 12},                  /* Diffusion mono / stereo */
    /* DETUNE   */ {0, 0, 0, 1, 0},
    /* L DELAY  */ {0, 0, 0, 2, 0},                   /* Lch Init Delay */
    /* R DELAY  */ {0, 0, 0, 3, 0},                   /* Rch Init Delay */
};

/* FX > CS2X VARI 1's TYPE: 0 "--" (Sillage sends nothing), then the CS2x's 64 Variation Types in the Data List's order
 * (Effect Type List, Variation Types, p. 21; 7 letters at most) */
#define CSV_TYPES 65u
static const char *const N_CSVTYPE[CSV_TYPES + 1u] = {
    "--", "NO FX", "HALL 1", "HALL 2", "ROOM 1", "ROOM 2", "ROOM 3", "STAGE 1", "STAGE 2", "PLATE", "WHITE", "TUNNEL",
    "CANYON", "BASEMNT", "DLY LCR", "DLY LR", "ECHO", "X DELAY", "ER 1", "ER 2", "GATE RV", "REV GT", "KARAOK1",
    "KARAOK2", "KARAOK3", "CHORUS1", "CHORUS2", "CHORUS3", "CHORUS4", "CELEST1", "CELEST2", "CELEST3", "CELEST4",
    "FLANGE1", "FLANGE2", "FLANGE3", "SYMPHON", "ENS DET", "AMBIENC", "ROTARY", "2WAY RT", "TREMOLO", "AUTOPAN",
    "PHASER1", "PHASER2", "DISTORT", "CMP+DST", "OVERDRV", "AMP SIM", "3BD EQ", "2BD EQ", "AUTOWAH", "AWAH+DS",
    "AWAH+OD", "T.WAH 1", "T.WAH 2", "TWAH+DS", "TWAH+OD", "PITCH 1", "PITCH 2", "ENHANCR", "COMPRSR", "N.GATE",
    "V.CANCL", "THRU", 0};
static const uint16_t CSV_TYPE_ML[CSV_TYPES] = {
    0, 0x0000, 0x0100, 0x0101, 0x0200, 0x0201, 0x0202, 0x0300, 0x0301, 0x0400, 0x1000, 0x1100,
    0x1200, 0x1300, 0x0500, 0x0600, 0x0700, 0x0800, 0x0900, 0x0901, 0x0A00, 0x0B00, 0x1400,
    0x1401, 0x1402, 0x4100, 0x4101, 0x4102, 0x4108, 0x4200, 0x4201, 0x4202, 0x4208,
    0x4300, 0x4301, 0x4308, 0x4400, 0x5700, 0x5800, 0x4500, 0x5600, 0x4600, 0x4700,
    0x4800, 0x4808, 0x4900, 0x4901, 0x4A00, 0x4B00, 0x4C00, 0x4D00, 0x4E00, 0x4E01,
    0x4E02, 0x5200, 0x5201, 0x5202, 0x5208, 0x5000, 0x5001, 0x5100, 0x5300, 0x5400,
    0x5500, 0x4000};

/* the routing's values */
static const char *const N_CSVCONN[] = {"INSERT", "SYSTEM", 0};   /* Vari. Connection 0 insertion, 1 system */
static const char *const N_CSVPART[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15",
                                        "16", "OFF", 0};     /* Vari. Part 0..15, OFF (sent as 127) */
#define CSV_PART_OFF 16
/* the parameters' named values */
static const char *const N_CSVINSEL[] = {"L", "R", "L+R", 0};                                    /* X DELAY's Input */
static const char *const N_CSVER[] = {"S-H", "L-H", "RANDOM", "REVERSE", "PLATE", "SPRING", 0};   /* ER's Type */
static const char *const N_CSVGATE[] = {"TYPE A", "TYPE B", 0};
static const char *const N_CSVPHASE[] = {"NORMAL", "INVERSE", 0};                                /* AMBIENCE */
static const char *const N_CSVPDIR[] = {"L-R", "L TO R", "R TO L", "L TURN", "R TURN", "L/R", 0}; /* AUTO PAN */
static const char *const N_CSVAMP[] = {"OFF", "STACK", "COMBO", "TUBE", 0};

/* a Variation Parameter's kind: its label, unit, range and default (Sillage's), as the Effect Parameter List gives
 * them (pp. 21..24); several families share one */
enum {
    VK_NONE,
    VK_RTIME, VK_DIFF, VK_IDLY, VK_HPF, VK_LPF, VK_WIDTH, VK_HEIGHT, VK_RDEPTH, VK_WALL, VK_WET, VK_RDLY, VK_DENS,
    VK_ERREV, VK_DAMP, VK_FB,
    VK_LD14, VK_RD14, VK_CD14, VK_FD14, VK_FD14A, VK_FD14B, VK_DFB, VK_CLVL,
    VK_LD1, VK_LFB, VK_RD1, VK_RFB, VK_LD2, VK_RD2, VK_D2LV, VK_LRDLY, VK_RLDLY, VK_INSEL,
    VK_EQLF, VK_EQLF8, VK_EQLG, VK_EQHF, VK_EQHG, VK_EQMF, VK_EQMG, VK_EQMW,
    VK_ERTYPE, VK_ERSIZE, VK_LIVE, VK_DENS3, VK_GTYPE, VK_GSIZE, VK_KDLY,
    VK_LFO, VK_LDEP, VK_DOFS, VK_INPUT, VK_PHDIF, VK_DETUNE, VK_ELD, VK_ERD, VK_ADLY, VK_OPHASE,
    VK_SPEED, VK_DRVL, VK_DRVH, VK_LOHI, VK_XOVER, VK_MIC, VK_AMD, VK_PMD, VK_LRDEP, VK_FRDEP, VK_PDIR,
    VK_PHOFS, VK_STG12, VK_DIFFM, VK_STG6,
    VK_DRIVE, VK_OUT, VK_EDGE, VK_DLPF, VK_AMPT, VK_ATK, VK_REL, VK_CTHR, VK_RATIO, VK_GTHR,
    VK_CUT, VK_RESO, VK_SENS, VK_DLOG, VK_DMIDG,
    VK_PITCH, VK_PIDLY, VK_FINE1H, VK_FINE2H, VK_FINE1C, VK_FINE2C, VK_PAN1, VK_OUT1, VK_PAN2, VK_OUT2,
    VK_HEHPF, VK_MIX, VK_VCLO, VK_VCHI,
    VK_COUNT
};
static const param_desc_t CSV_KIND[VK_COUNT] = {
    [VK_RTIME] = PD("TIME", F_XG_RT, 0, 69, 18),         /* the reverbs (HALL .. BASEMENT): as CS2X REVERB's */
    [VK_DIFF] = PD("DIFFUSE", F_INT, 0, 10, 10),
    [VK_IDLY] = PD("INIT DLY", F_XG_MS, 0, 63, 8),
    [VK_HPF] = PD("HPF", F_XG_HZ, 0, 52, 0),
    [VK_LPF] = PD("LPF", F_XG_HZ, 34, 60, 60),
    [VK_WIDTH] = PD("WIDTH", F_XG_M, 0, 37, 20),
    [VK_HEIGHT] = PD("HEIGHT", F_XG_M, 0, 73, 20),
    [VK_RDEPTH] = PD("DEPTH", F_XG_M, 0, 104, 20),
    [VK_WALL] = PD("WALL", F_INT, 0, 30, 0),
    [VK_WET] = {"DRY/WET", 0, 1, 127, 127, F_XG_BAL, 0},
    [VK_RDLY] = PD("REV DLY", F_XG_MS, 0, 63, 0),
    [VK_DENS] = PD("DENSITY", F_INT, 0, 4, 3),
    [VK_ERREV] = PD("ER/REV", F_XG_ER, 1, 127, 64),
    [VK_DAMP] = PD("HI DAMP", F_XG_DAMP, 1, 10, 10),
    [VK_FB] = PD("FEEDBACK", F_XG_FB, 1, 127, 64),
    [VK_LD14] = PD("L DLY", F_XG_D14, 1, 14860, 2500),  /* DELAY L,C,R and L,R: 0.1 .. 1486.0 ms */
    [VK_RD14] = PD("R DLY", F_XG_D14, 1, 14860, 3750),
    [VK_CD14] = PD("C DLY", F_XG_D14, 1, 14860, 5000),
    [VK_FD14] = PD("FB DLY", F_XG_D14, 1, 14860, 5000),
    [VK_FD14A] = PD("FB DLY 1", F_XG_D14, 1, 14860, 2500),
    [VK_FD14B] = PD("FB DLY 2", F_XG_D14, 1, 14860, 3750),
    [VK_DFB] = PD("FEEDBACK", F_XG_FB, 1, 127, 84),      /* (the delays': +20) */
    [VK_CLVL] = PD("C LEVEL", F_INT, 0, 127, 64),
    [VK_LD1] = PD("L DLY 1", F_XG_D14, 1, 7430, 2500),  /* ECHO, CROSS DELAY: 0.1 .. 743.0 ms */
    [VK_LFB] = PD("L FB", F_XG_FB, 1, 127, 84),
    [VK_RD1] = PD("R DLY 1", F_XG_D14, 1, 7430, 3750),
    [VK_RFB] = PD("R FB", F_XG_FB, 1, 127, 84),
    [VK_LD2] = PD("L DLY 2", F_XG_D14, 1, 7430, 5000),
    [VK_RD2] = PD("R DLY 2", F_XG_D14, 1, 7430, 6250),
    [VK_D2LV] = PD("DLY2 LVL", F_INT, 0, 127, 64),
    [VK_LRDLY] = PD("L-R DLY", F_XG_D14, 1, 7430, 2500),
    [VK_RLDLY] = PD("R-L DLY", F_XG_D14, 1, 7430, 3750),
    [VK_INSEL] = PE("INPUT", N_CSVINSEL, 2),
    [VK_EQLF] = PD("EQ LO F", F_XG_HZ, 4, 40, 8),       /* the EQs: table #3, -12 .. +12 dB */
    [VK_EQLF8] = PD("EQ LO F", F_XG_HZ, 8, 40, 8),      /* (3BAND EQ: from 50 Hz) */
    [VK_EQLG] = PD("EQ LO G", F_XG_DB, 52, 76, 64),
    [VK_EQHF] = PD("EQ HI F", F_XG_HZ, 28, 58, 54),
    [VK_EQHG] = PD("EQ HI G", F_XG_DB, 52, 76, 64),
    [VK_EQMF] = PD("EQ MID F", F_XG_HZ, 14, 54, 34),
    [VK_EQMG] = PD("EQ MID G", F_XG_DB, 52, 76, 64),
    [VK_EQMW] = PD("EQ MID W", F_XG_X10, 10, 120, 30),
    [VK_ERTYPE] = PE("ER TYPE", N_CSVER, 0),             /* EARLY REF, GATE REVERB, REVERSE GATE */
    [VK_ERSIZE] = PD("ROOM SZ", F_XG_RSZ, 0, 44, 20),
    [VK_LIVE] = PD("LIVENESS", F_INT, 0, 10, 5),
    [VK_DENS3] = PD("DENSITY", F_INT, 0, 3, 3),
    [VK_GTYPE] = PE("GATE TYP", N_CSVGATE, 0),
    [VK_GSIZE] = PD("ROOM SZ", F_XG_RSZ, 0, 127, 40),
    [VK_KDLY] = PD("DLY TIME", F_XG_T7, 0, 127, 40),     /* KARAOKE: table #7 */
    [VK_LFO] = PD("LFO FREQ", F_XG_LFO, 0, 127, 12),    /* the modulations: as CS2X CHORUS's */
    [VK_LDEP] = PD("DEPTH", F_INT, 0, 127, 64),
    [VK_DOFS] = PD("DLY OFS", F_XG_DOFS, 0, 127, 50),
    [VK_INPUT] = PE("INPUT", N_CSMONO, 1),
    [VK_PHDIF] = PD("PH DIFF", F_XG_DEG, 4, 124, 64),
    [VK_DETUNE] = {"DETUNE", 0, 14, 114, 74, F_XG_FB, U_CT},
    [VK_ELD] = PD("L DELAY", F_XG_DOFS, 0, 127, 30),
    [VK_ERD] = PD("R DELAY", F_XG_DOFS, 0, 127, 50),
    [VK_ADLY] = PD("DLY TIME", F_XG_DOFS, 0, 127, 50),  /* AMBIENCE: table #2 */
    [VK_OPHASE] = PE("PHASE", N_CSVPHASE, 0),
    [VK_SPEED] = PD("SPEED", F_XG_LFO, 0, 127, 40),     /* 2WAY ROTARY SPEAKER: Rotor Speed, table #1 */
    [VK_DRVL] = PD("DRIVE LO", F_INT, 0, 127, 32),
    [VK_DRVH] = PD("DRIVE HI", F_INT, 0, 127, 32),
    [VK_LOHI] = PD("LO/HI", F_XG_LH, 1, 127, 64),
    [VK_XOVER] = PD("XOVER", F_XG_HZ, 14, 54, 34),
    [VK_MIC] = PD("MIC ANG", F_XG_ANG, 0, 60, 30),
    [VK_AMD] = PD("AM DEPTH", F_INT, 0, 127, 64),       /* TREMOLO */
    [VK_PMD] = PD("PM DEPTH", F_INT, 0, 127, 0),
    [VK_LRDEP] = PD("L/R DPTH", F_INT, 0, 127, 127),    /* AUTO PAN */
    [VK_FRDEP] = PD("F/R DPTH", F_INT, 0, 127, 0),
    [VK_PDIR] = PE("PAN DIR", N_CSVPDIR, 0),
    [VK_PHOFS] = PD("PH OFS", F_INT, 0, 127, 64),        /* PHASER 1, 2 */
    [VK_STG12] = PD("STAGE", F_INT, 4, 12, 6),
    [VK_DIFFM] = PE("DIFFUSE", N_CSMONO, 1),
    [VK_STG6] = PD("STAGE", F_INT, 3, 6, 6),
    [VK_DRIVE] = PD("DRIVE", F_INT, 0, 127, 64),         /* DISTORTION, OVERDRIVE, AMP SIMULATOR, COMP+DIST */
    [VK_OUT] = PD("OUT LVL", F_INT, 0, 127, 100),
    [VK_EDGE] = PD("EDGE", F_INT, 0, 127, 64),
    [VK_DLPF] = PD("LPF", F_XG_HZ, 34, 60, 52),
    [VK_AMPT] = PE("AMP TYPE", N_CSVAMP, 1),
    [VK_ATK] = PD("ATTACK", F_XG_ATK, 0, 19, 9),         /* .. and COMPRESSOR, NOISE GATE: tables #8, #9, #10 */
    [VK_REL] = PD("RELEASE", F_XG_REL, 0, 15, 9),
    [VK_CTHR] = PD("THRESH", F_XG_THR, 79, 121, 106),   /* -48 .. -6 dB */
    [VK_RATIO] = PD("RATIO", F_XG_RAT, 0, 7, 4),
    [VK_GTHR] = PD("THRESH", F_XG_THR, 55, 97, 76),     /* -72 .. -30 dB */
    [VK_CUT] = PD("CUTOFF", F_INT, 0, 127, 64),          /* AUTO WAH, TOUCH WAH */
    [VK_RESO] = PD("RESO", F_XG_X10, 10, 120, 50),
    [VK_SENS] = PD("SENS", F_INT, 0, 127, 64),
    [VK_DLOG] = PD("DIST LO", F_XG_DB, 52, 76, 64),
    [VK_DMIDG] = PD("DIST MID", F_XG_DB, 52, 76, 64),
    [VK_PITCH] = {"PITCH", 0, 40, 88, 64, F_XG_FB, U_ST},   /* PITCH CHANGE 1, 2: -24 .. +24 semitones */
    [VK_PIDLY] = PD("INIT DLY", F_XG_T7, 0, 127, 0),
    [VK_FINE1H] = {"FINE 1", 0, 14, 114, 64, F_XG_FB, U_HZ},   /* (1: "-50Hz~+50Hz", as printed) */
    [VK_FINE2H] = {"FINE 2", 0, 14, 114, 64, F_XG_FB, U_HZ},
    [VK_FINE1C] = {"FINE 1", 0, 14, 114, 64, F_XG_FB, U_CT},   /* (2: cents) */
    [VK_FINE2C] = {"FINE 2", 0, 14, 114, 64, F_XG_FB, U_CT},
    [VK_PAN1] = PD("PAN 1", F_XG_PAN, 1, 127, 64),
    [VK_OUT1] = PD("OUT LVL1", F_INT, 0, 127, 100),
    [VK_PAN2] = PD("PAN 2", F_XG_PAN, 1, 127, 64),
    [VK_OUT2] = PD("OUT LVL2", F_INT, 0, 127, 100),
    [VK_HEHPF] = PD("HPF", F_XG_HZ, 28, 58, 46),         /* HARMONIC ENHANCER */
    [VK_MIX] = PD("MIX LVL", F_INT, 0, 127, 64),
    [VK_VCLO] = PD("LOW ADJ", F_INT, 0, 26, 13),         /* VOICE CANCEL */
    [VK_VCHI] = PD("HIGH ADJ", F_INT, 0, 26, 13),
};

/* the families: the types that share a parameter list, each one's Parameters 1..16 by kind (VK_NONE: not there).
 * Variation-block parameters, the Effect Parameter List's (pp. 21..24) */
enum {
    VF_NONE, VF_REV, VF_REV2, VF_DLCR, VF_DLR, VF_ECHO, VF_XDLY, VF_ER, VF_GATE, VF_KARA, VF_CHO, VF_FLG, VF_SYM,
    VF_ENS, VF_AMB, VF_ROT, VF_ROT2, VF_TREM, VF_APAN, VF_PHA1, VF_PHA2, VF_DIST, VF_CDIST, VF_AMP, VF_EQ3, VF_EQ2,
    VF_AWAH, VF_AWAHD, VF_TWAH, VF_TWAHD, VF_PC1, VF_PC2, VF_HE, VF_COMP, VF_NGATE, VF_VC,
    VF_COUNT
};
static const uint8_t CSV_FAM[VF_COUNT][16] = {
    [VF_REV] = {VK_RTIME, VK_DIFF, VK_IDLY, VK_HPF, VK_LPF, 0, 0, 0, 0, VK_WET, VK_RDLY, VK_DENS, VK_ERREV, VK_DAMP,
                VK_FB, 0},                              /* HALL1 .. PLATE */
    [VF_REV2] = {VK_RTIME, VK_DIFF, VK_IDLY, VK_HPF, VK_LPF, VK_WIDTH, VK_HEIGHT, VK_RDEPTH, VK_WALL, VK_WET, VK_RDLY,
                 VK_DENS, VK_ERREV, VK_DAMP, VK_FB, 0},  /* WHITE ROOM .. BASEMENT */
    [VF_DLCR] = {VK_LD14, VK_RD14, VK_CD14, VK_FD14, VK_DFB, VK_CLVL, VK_DAMP, 0, 0, VK_WET, 0, 0, VK_EQLF, VK_EQLG,
                 VK_EQHF, VK_EQHG},
    [VF_DLR] = {VK_LD14, VK_RD14, VK_FD14A, VK_FD14B, VK_DFB, VK_DAMP, 0, 0, 0, VK_WET, 0, 0, VK_EQLF, VK_EQLG,
                VK_EQHF, VK_EQHG},
    [VF_ECHO] = {VK_LD1, VK_LFB, VK_RD1, VK_RFB, VK_DAMP, VK_LD2, VK_RD2, VK_D2LV, 0, VK_WET, 0, 0, VK_EQLF, VK_EQLG,
                 VK_EQHF, VK_EQHG},
    [VF_XDLY] = {VK_LRDLY, VK_RLDLY, VK_DFB, VK_INSEL, VK_DAMP, 0, 0, 0, 0, VK_WET, 0, 0, VK_EQLF, VK_EQLG, VK_EQHF,
                 VK_EQHG},
    [VF_ER] = {VK_ERTYPE, VK_ERSIZE, VK_DIFF, VK_IDLY, VK_FB, VK_HPF, VK_LPF, 0, 0, VK_WET, VK_LIVE, VK_DENS3, VK_DAMP,
               0, 0, 0},
    [VF_GATE] = {VK_GTYPE, VK_GSIZE, VK_DIFF, VK_IDLY, VK_FB, VK_HPF, VK_LPF, 0, 0, VK_WET, VK_LIVE, VK_DENS3,
                 VK_DAMP, 0, 0, 0},
    [VF_KARA] = {VK_KDLY, VK_FB, VK_HPF, VK_LPF, 0, 0, 0, 0, 0, VK_WET, 0, 0, 0, 0, 0, 0},
    [VF_CHO] = {VK_LFO, VK_LDEP, VK_FB, VK_DOFS, 0, VK_EQLF, VK_EQLG, VK_EQHF, VK_EQHG, VK_WET, VK_EQMF, VK_EQMG,
                VK_EQMW, 0, VK_INPUT, 0},               /* CHORUS1..4, CELESTE1..4 */
    [VF_FLG] = {VK_LFO, VK_LDEP, VK_FB, VK_DOFS, 0, VK_EQLF, VK_EQLG, VK_EQHF, VK_EQHG, VK_WET, VK_EQMF, VK_EQMG,
                VK_EQMW, VK_PHDIF, 0, 0},
    [VF_SYM] = {VK_LFO, VK_LDEP, VK_DOFS, 0, 0, VK_EQLF, VK_EQLG, VK_EQHF, VK_EQHG, VK_WET, VK_EQMF, VK_EQMG, VK_EQMW,
                0, 0, 0},
    [VF_ENS] = {VK_DETUNE, VK_ELD, VK_ERD, 0, 0, 0, 0, 0, 0, VK_WET, VK_EQLF, VK_EQLG, VK_EQHF, VK_EQHG, 0, 0},
    [VF_AMB] = {VK_ADLY, VK_OPHASE, 0, 0, 0, VK_EQLF, VK_EQLG, VK_EQHF, VK_EQHG, VK_WET, 0, 0, 0, 0, 0, 0},   /* (3, 4:
                                                         * printed without their names: not offered) */
    [VF_ROT] = {VK_LFO, VK_LDEP, 0, 0, 0, VK_EQLF, VK_EQLG, VK_EQHF, VK_EQHG, VK_WET, VK_EQMF, VK_EQMG, VK_EQMW, 0, 0,
                0},
    [VF_ROT2] = {VK_SPEED, VK_DRVL, VK_DRVH, VK_LOHI, 0, VK_EQLF, VK_EQLG, VK_EQHF, VK_EQHG, 0, VK_XOVER, VK_MIC, 0, 0,
                 0, 0},
    [VF_TREM] = {VK_LFO, VK_AMD, VK_PMD, 0, 0, VK_EQLF, VK_EQLG, VK_EQHF, VK_EQHG, 0, VK_EQMF, VK_EQMG, VK_EQMW,
                 VK_PHDIF, VK_INPUT, 0},
    [VF_APAN] = {VK_LFO, VK_LRDEP, VK_FRDEP, VK_PDIR, 0, VK_EQLF, VK_EQLG, VK_EQHF, VK_EQHG, 0, VK_EQMF, VK_EQMG,
                 VK_EQMW, 0, 0, 0},
    [VF_PHA1] = {VK_LFO, VK_LDEP, VK_PHOFS, VK_FB, 0, VK_EQLF, VK_EQLG, VK_EQHF, VK_EQHG, VK_WET, VK_STG12, VK_DIFFM,
                 0, 0, 0, 0},
    [VF_PHA2] = {VK_LFO, VK_LDEP, VK_PHOFS, VK_FB, 0, VK_EQLF, VK_EQLG, VK_EQHF, VK_EQHG, VK_WET, VK_STG6, 0, VK_PHDIF,
                 0, 0, 0},
    [VF_DIST] = {VK_DRIVE, VK_EQLF, VK_EQLG, VK_DLPF, VK_OUT, 0, VK_EQMF, VK_EQMG, VK_EQMW, VK_WET, VK_EDGE, 0, 0, 0,
                 0, 0},                                 /* DISTORTION, OVERDRIVE */
    [VF_CDIST] = {VK_DRIVE, VK_EQLF, VK_EQLG, VK_DLPF, VK_OUT, 0, VK_EQMF, VK_EQMG, VK_EQMW, VK_WET, VK_EDGE, VK_ATK,
                  VK_REL, VK_CTHR, VK_RATIO, 0},
    [VF_AMP] = {VK_DRIVE, VK_AMPT, VK_DLPF, VK_OUT, 0, 0, 0, 0, 0, VK_WET, VK_EDGE, 0, 0, 0, 0, 0},
    [VF_EQ3] = {VK_EQLG, VK_EQMF, VK_EQMG, VK_EQMW, VK_EQHG, VK_EQLF8, VK_EQHF, 0, 0, 0, 0, 0, 0, 0, VK_INPUT, 0},
    [VF_EQ2] = {VK_EQLF, VK_EQLG, VK_EQHF, VK_EQHG, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    [VF_AWAH] = {VK_LFO, VK_LDEP, VK_CUT, VK_RESO, 0, VK_EQLF, VK_EQLG, VK_EQHF, VK_EQHG, VK_WET, VK_DRIVE, 0, 0, 0, 0,
                 0},
    [VF_AWAHD] = {VK_LFO, VK_LDEP, VK_CUT, VK_RESO, 0, VK_EQLF, VK_EQLG, VK_EQHF, VK_EQHG, VK_WET, VK_DRIVE, VK_DLOG,
                  VK_DMIDG, VK_DLPF, VK_OUT, 0},        /* AUTO WAH+DIST, +ODRV */
    [VF_TWAH] = {VK_SENS, VK_CUT, VK_RESO, 0, 0, VK_EQLF, VK_EQLG, VK_EQHF, VK_EQHG, VK_WET, VK_DRIVE, 0, 0, 0, 0, 0},
    /* TOUCH WAH 1, TOUCH WAH+DIST (so printed) */
    [VF_TWAHD] = {VK_SENS, VK_CUT, VK_RESO, 0, 0, VK_EQLF, VK_EQLG, VK_EQHF, VK_EQHG, VK_WET, VK_DRIVE, VK_DLOG,
                  VK_DMIDG, VK_DLPF, VK_OUT, 0},        /* TOUCH WAH 2, TOUCH WAH+ODRV (so printed) */
    [VF_PC1] = {VK_PITCH, VK_PIDLY, VK_FINE1H, VK_FINE2H, VK_FB, 0, 0, 0, 0, VK_WET, VK_PAN1, VK_OUT1, VK_PAN2, VK_OUT2,
                0, 0},
    [VF_PC2] = {VK_PITCH, VK_PIDLY, VK_FINE1C, VK_FINE2C, VK_FB, 0, 0, 0, 0, VK_WET, VK_PAN1, VK_OUT1, VK_PAN2, VK_OUT2,
                0, 0},
    [VF_HE] = {VK_HEHPF, VK_DRIVE, VK_MIX, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    [VF_COMP] = {VK_ATK, VK_REL, VK_CTHR, VK_RATIO, VK_OUT, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    [VF_NGATE] = {VK_ATK, VK_REL, VK_GTHR, VK_OUT, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    [VF_VC] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, VK_VCLO, VK_VCHI, 0, 0, 0, 0},
};
/* each type's family ("--", NO FX, THRU: none) */
static const uint8_t CSV_TYPE_FAM[CSV_TYPES] = {
    VF_NONE, VF_NONE, VF_REV, VF_REV, VF_REV, VF_REV, VF_REV, VF_REV, VF_REV, VF_REV, VF_REV2, VF_REV2,
    VF_REV2, VF_REV2, VF_DLCR, VF_DLR, VF_ECHO, VF_XDLY, VF_ER, VF_ER, VF_GATE, VF_GATE, VF_KARA,
    VF_KARA, VF_KARA, VF_CHO, VF_CHO, VF_CHO, VF_CHO, VF_CHO, VF_CHO, VF_CHO, VF_CHO,
    VF_FLG, VF_FLG, VF_FLG, VF_SYM, VF_ENS, VF_AMB, VF_ROT, VF_ROT2, VF_TREM, VF_APAN,
    VF_PHA1, VF_PHA2, VF_DIST, VF_CDIST, VF_DIST, VF_AMP, VF_EQ3, VF_EQ2, VF_AWAH, VF_AWAHD,
    VF_AWAHD, VF_TWAH, VF_TWAHD, VF_TWAH, VF_TWAHD, VF_PC1, VF_PC2, VF_HE, VF_COMP, VF_NGATE,
    VF_VC, VF_NONE};
/* Parameter k (1..16)'s kind with type t (VK_NONE: that type has no Parameter k) */
static uint32_t csv_kind(int32_t t, uint32_t k)
{
    return t >= 0 && t < (int32_t)CSV_TYPES && k >= 1u && k <= 16u ? CSV_FAM[CSV_TYPE_FAM[t]][k - 1u] : VK_NONE;
}
/* the cards of the Parameters a type lacks: grey, "--" */
static const param_desc_t CSV_ABSENT[16] = {
    PD("PARAM 1", F_INT, 0, 127, 0), PD("PARAM 2", F_INT, 0, 127, 0), PD("PARAM 3", F_INT, 0, 127, 0),
    PD("PARAM 4", F_INT, 0, 127, 0), PD("PARAM 5", F_INT, 0, 127, 0), PD("PARAM 6", F_INT, 0, 127, 0),
    PD("PARAM 7", F_INT, 0, 127, 0), PD("PARAM 8", F_INT, 0, 127, 0), PD("PARAM 9", F_INT, 0, 127, 0),
    PD("PARAM 10", F_INT, 0, 127, 0), PD("PARAM 11", F_INT, 0, 127, 0), PD("PARAM 12", F_INT, 0, 127, 0),
    PD("PARAM 13", F_INT, 0, 127, 0), PD("PARAM 14", F_INT, 0, 127, 0), PD("PARAM 15", F_INT, 0, 127, 0),
    PD("PARAM 16", F_INT, 0, 127, 0)};
/* Parameter k (1..16)'s descriptor with type t: its kind's, or its "--" card's */
static const param_desc_t *csv_desc_of(int32_t t, uint32_t k)
{
    uint32_t v = csv_kind(t, k);
    return v ? &CSV_KIND[v] : &CSV_ABSENT[(k - 1u) & 15u];
}

/* Table #4, reverb time: tenths of a second (0.3 .. 30.0 s), data 0..69 */
static const uint16_t XG_T4[70] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26,
                                   27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48,
                                   49, 50, 55, 60, 65, 70, 75, 80, 85, 90, 95, 100, 110, 120, 130, 140, 150, 160, 170,
                                   180, 190, 200, 250, 300};
/* Table #3, frequency: Hz, 0 for THRU (data 0: the HPF's, data 60: the LPF's), data 0..60 */
static const uint16_t XG_T3[61] = {0, 22, 25, 28, 32, 36, 40, 45, 50, 56, 63, 70, 80, 90, 100, 110, 125, 140, 160, 180,
                                   200, 225, 250, 280, 315, 355, 400, 450, 500, 560, 630, 700, 800, 900, 1000, 1100, 1200,
                                   1400, 1600, 1800, 2000, 2200, 2500, 2800, 3200, 3600, 4000, 4500, 5000, 5600, 6300,
                                   7000, 8000, 9000, 10000, 11000, 12000, 14000, 16000, 18000, 0};
/* Table #5, delay time: tenths of a ms (0.1 .. 99.3 ms), data 0..63 */
static const uint16_t XG_T5[64] = {1, 17, 32, 48, 64, 80, 95, 111, 127, 143, 158, 174, 190, 206, 221, 237, 253, 269, 284,
                                   300, 316, 332, 347, 363, 379, 395, 410, 426, 442, 457, 473, 489, 505, 520, 536, 552,
                                   568, 583, 599, 615, 631, 646, 662, 678, 694, 709, 725, 741, 757, 772, 788, 804, 819,
                                   835, 851, 867, 882, 898, 914, 930, 945, 961, 977, 993};
/* Table #11, reverb width, height, depth: tenths of a metre (0.5 .. 30.2 m), data 0..104 */
static const uint16_t XG_T11[105] = {5, 8, 10, 13, 15, 18, 20, 23, 26, 28, 31, 33, 36, 39, 41, 44, 46, 49, 52, 54, 57, 59,
                                     62, 65, 67, 70, 72, 75, 78, 80, 83, 86, 88, 91, 94, 96, 99, 102, 104, 107, 110, 112,
                                     115, 118, 121, 123, 126, 129, 131, 134, 137, 140, 142, 145, 148, 151, 154, 156, 159,
                                     162, 165, 168, 171, 173, 176, 179, 182, 185, 188, 191, 194, 197, 200, 202, 205, 208,
                                     211, 214, 217, 220, 224, 227, 230, 233, 236, 239, 242, 245, 249, 252, 255, 258, 261,
                                     265, 268, 271, 275, 278, 281, 285, 288, 292, 295, 299, 302};
/* Table #1, LFO frequency: hundredths of a Hz (0.00 .. 39.70 Hz), data 0..127 */
static const uint16_t XG_T1[128] = {0, 4, 8, 13, 17, 21, 25, 29, 34, 38, 42, 46, 51, 55, 59, 63, 67, 72, 76, 80,
                                    84, 88, 93, 97, 101, 105, 109, 114, 118, 122, 126, 130, 135, 139, 143, 147,
                                    151, 156, 160, 164, 168, 172, 177, 181, 185, 189, 194, 198, 202, 206, 210, 215,
                                    219, 223, 227, 231, 236, 240, 244, 248, 252, 257, 261, 265, 269, 278, 286, 294,
                                    303, 311, 320, 328, 337, 345, 353, 362, 370, 387, 404, 421, 437, 454, 471, 488,
                                    505, 522, 538, 555, 572, 606, 639, 673, 707, 740, 774, 808, 841, 875, 908, 942,
                                    976, 1010, 1080, 1140, 1210, 1280, 1350, 1410, 1480, 1550, 1620, 1680, 1750,
                                    1820, 1950, 2090, 2220, 2360, 2490, 2620, 2760, 2890, 3030, 3160, 3300, 3430,
                                    3700, 3970};
/* Table #2, modulation delay offset: tenths of a ms (0.0 .. 50.0 ms), data 0..127 */
static const uint16_t XG_T2[128] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21,
                                    22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41,
                                    42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58, 59, 60, 61,
                                    62, 63, 64, 65, 66, 67, 68, 69, 70, 71, 72, 73, 74, 75, 76, 77, 78, 79, 80, 81,
                                    82, 83, 84, 85, 86, 87, 88, 89, 90, 91, 92, 93, 94, 95, 96, 97, 98, 99, 100,
                                    111, 122, 133, 144, 155, 171, 186, 202, 218, 233, 249, 265, 280, 296, 312, 328,
                                    343, 359, 375, 390, 406, 422, 437, 453, 469, 484, 500};
/* Table #6, room size: tenths (0.1 .. 20.0), data 0..127 (printed 0..44; the rest on its line, 0.1 + 6.9 / 44 a step) */
static const uint16_t XG_T6[128] = {1, 3, 4, 6, 7, 9, 10, 12, 14, 15, 17, 18, 20, 21, 23, 25, 26, 28, 29, 31, 32,
                                    34, 35, 37, 39, 40, 42, 43, 45, 46, 48, 50, 51, 53, 54, 56, 57, 59, 61, 62, 64,
                                    65, 67, 68, 70, 72, 73, 75, 76, 78, 79, 81, 83, 84, 86, 87, 89, 90, 92, 94, 95,
                                    97, 98, 100, 101, 103, 105, 106, 108, 109, 111, 112, 114, 115, 117, 119, 120,
                                    122, 123, 125, 126, 128, 130, 131, 133, 134, 136, 137, 139, 141, 142, 144, 145,
                                    147, 148, 150, 152, 153, 155, 156, 158, 159, 161, 163, 164, 166, 167, 169, 170,
                                    172, 174, 175, 177, 178, 180, 181, 183, 184, 186, 188, 189, 191, 192, 194, 195,
                                    197, 199, 200};
/* Table #7, delay time: tenths of a ms (0.1 .. 400.0 ms), data 0..127 */
static const uint16_t XG_T7[128] = {1, 32, 64, 95, 127, 158, 190, 221, 253, 284, 316, 347, 379, 410, 442, 473, 505,
                                    536, 568, 599, 631, 662, 694, 725, 757, 788, 820, 851, 883, 914, 946, 977,
                                    1009, 1040, 1072, 1103, 1135, 1166, 1198, 1229, 1261, 1292, 1324, 1355, 1386,
                                    1418, 1449, 1481, 1512, 1544, 1575, 1607, 1638, 1670, 1701, 1733, 1764, 1796,
                                    1827, 1859, 1890, 1922, 1953, 1985, 2016, 2048, 2079, 2111, 2142, 2174, 2205,
                                    2237, 2268, 2300, 2331, 2363, 2394, 2426, 2457, 2489, 2520, 2552, 2583, 2615,
                                    2646, 2677, 2709, 2740, 2772, 2803, 2835, 2866, 2898, 2929, 2961, 2992, 3024,
                                    3055, 3087, 3118, 3150, 3181, 3213, 3244, 3276, 3307, 3339, 3370, 3402, 3433,
                                    3465, 3496, 3528, 3559, 3591, 3622, 3654, 3685, 3717, 3748, 3780, 3811, 3843,
                                    3874, 3906, 3937, 3969, 4000};
/* Table #8, compressor attack: ms, data 0..19 */
static const uint8_t XG_T8[20] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 12, 14, 16, 18, 20, 23, 26, 30, 35, 40};
/* Table #9, compressor release: ms, data 0..15 */
static const uint16_t XG_T9[16] = {10, 15, 25, 35, 45, 55, 65, 75, 85, 100, 115, 140, 170, 230, 340, 680};
/* Table #10, compressor ratio: tenths, data 0..7 */
static const uint8_t XG_T10[8] = {10, 15, 20, 30, 50, 70, 100, 200};
#endif /* SILLAGE_CS2X */
#endif
