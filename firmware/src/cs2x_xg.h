/* SPDX-License-Identifier: GPL-3.0-only
 * (CS2X) The Yamaha CS2x's XG effect data, from its Data List (Multilingual, 2nd ed.):
 *   - Effect Type List, Reverb Types (p. 21): each type's MSB / LSB;
 *   - Effect Parameter List (p. 21): HALL1 .. PLATE and WHITE ROOM .. BASEMENT, Reverb Parameters 1..16;
 *   - the value tables #3 (EQ / filter frequency), #4 (reverb time), #5 (delay time), #11 (room dimensions) (p. 25, 26);
 *   - MIDI Data Table <1-2>, MIDI Parameter Change table (EFFECT 1) (p. 31): Reverb Type at 02 01 00 (2 bytes),
 *     Reverb Parameter 1..10 at 02 01 02..0B, 11..16 at 02 01 10..15.
 * Included by params.c (the formats) and used by cs2x.c (the SysEx). Values are the XG data bytes as sent. */
#ifndef CS2X_XG_H
#define CS2X_XG_H
#if SILLAGE_CS2X

/* a page of FX > CS2X REVERB 1..4 (params.c PAGES; its knobs are G_CSR_*) */
#define CSR_PAGE(pg) ((pg)->scope == SC_GLOBAL && (pg)->id[0] >= G_CSR_TYPE && (pg)->id[0] <= G_CSR_P15)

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
#endif /* SILLAGE_CS2X */
#endif
