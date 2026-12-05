/* SPDX-License-Identifier: GPL-3.0-only
 * (CS2X) The Yamaha CS2x's XG effect data, from its Data List (Multilingual, 2nd ed.):
 *   - Effect Type List, Reverb Types (p. 21): each type's MSB / LSB;
 *   - Effect Parameter List (p. 21): HALL1 .. PLATE and WHITE ROOM .. BASEMENT, Reverb Parameters 1..16;
 *   - the value tables #3 (EQ / filter frequency), #4 (reverb time), #5 (delay time), #11 (room dimensions) (p. 25, 26);
 *   - Effect Type List, Chorus Types (p. 21); Effect Parameter List (pp. 21, 22): CHORUS1..4 and CELESTE1..4,
 *     FLANGER1..3, SYMPHONIC, ENSEMBLE DETUNE, PHASER 1, their chorus-block parameters;
 *   - the value tables #1 (LFO frequency), #2 (modulation delay offset) (p. 25);
 *   - MIDI Data Table <1-2>, MIDI Parameter Change table (EFFECT 1) (p. 31): Reverb Type at 02 01 00 (2 bytes),
 *     Reverb Parameter 1..10 at 02 01 02..0B, 11..16 at 02 01 10..15; Chorus Type at 02 01 20, its Parameters at
 *     22..2B, 30..35; the native Current Performance Common's Reverb Type at 60 00 40, Chorus Type at 60 00 42.
 * Included by params.c (the formats) and used by cs2x.c (the SysEx). Values are the XG data bytes as sent. */
#ifndef CS2X_XG_H
#define CS2X_XG_H
#if SILLAGE_CS2X

/* a page of FX > CS2X REVERB 1..4, CS2X CHORUS 1..5 (params.c PAGES; its knobs are G_CSR_*, G_CSC_*) */
#define CS2X_PAGE(pg) ((pg)->scope == SC_GLOBAL && (pg)->id[0] >= G_CSR_TYPE && (pg)->id[0] <= G_CSC_RDLY)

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
#endif /* SILLAGE_CS2X */
#endif
