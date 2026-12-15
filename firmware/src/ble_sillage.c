/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kerem Kilic (Ellic Studio): mel_ble_flash_read, mel_ble_radio_start (melodee 73b54d4, main.c)
 * Copyright (C) 2026 F-Thom (Sillage fork, midi-expansion): the rest */
/* (midi-expansion) Bluetooth MIDI's glue to Sillage (SILLAGE_BLE; the stack: midi_ble.c, ble/; the rows: menu_items.c).
 * Included after project.c: the flash reads, the radio's start, and the main loop's part. */

/* the stock VM's calibration records, read only: nothing here erases or writes a flash sector (ble_vm.c scans them) */
static int mel_ble_flash_read(void *ctx, uint32_t off, uint8_t *dst, uint32_t n)
{
    (void)ctx;
    if (off > 0x100000u || n > 0x100000u - off)
        return -1;
    return st_read(off, dst, n);
}

#if FELUCCA_CPU2
static uint8_t ble_c1_held;                             /* the radio's start held the second core (said once, below) */
#endif
/* the radio's start (rf_init, the calibration: ~160 ms) with the interrupts off, the audio buffer silent (as a flash
 * erase: storage_hw.c); no render runs then and the idle core 1 never fetches from the flash. The caller made sure
 * nothing plays (menu_items.c ble_quiet) */
static void mel_ble_radio_start(const struct ble_rf_trims *t)
{
    uint32_t f = irq_save();
    audio_silence();
#if FELUCCA_CPU2
    /* (hardware test, 61ba20c: SKIFF CRASH, DBG 0x400, core 0 in rf_init) the second core leaves its RAM waiting loop
     * while the radio starts (the misreads of hal/fm1_cpu1.h, under the start's bus load) and the PC limits stop the
     * unit. So it is held first: one core till the next power-on, as when it fails (fm1_cpu1_wait); no job runs now,
     * the audio interrupt (the only one that hands it work) is off */
    if (fm1_c1_on) {
        fm1_cpu1_hold();
        ble_c1_held = 1;
    }
#endif
    ble_hw_wl82_start(t);
    irq_restore(f);
}

/* main loop, every pass: the radio left on at power-off starts at the first quiet moment; the link's own work
 * (scan table, connecting out, relink); the scan while MENU > MIDI's cursor is on BT DEVICE or BT CONNECT; a change of
 * what is saved (address, mode, pairings, last device) asks for a settings save (settings_poll: stopped only); a
 * pairing code is said once in the header, wherever the user is */
static void ble_main_poll(void)
{
    static uint8_t scan_on, checked;
    static uint32_t scan_gen, code_said = BLE_NO_PASSKEY;
    uint32_t want, code;
    if (!checked) {                                     /* (the first pass: a start the watchdog ended, menu_items.c) */
        checked = 1;
        if (ble_start_mark == BLE_START_MARK) {
            ble_start_mark = 0;
            (void)mel_ble_set(0);                       /* (no start; BLUETOOTH saved OFF: no try at every other boot) */
            ui_message("BT: LAST START FAILED");
        }
    }
    if (mb.boot && ble_quiet())
        (void)ble_set_marked(1);
    mel_ble_poll();
#if FELUCCA_CPU2
    if (ble_c1_held == 1u) {
        ble_c1_held = 2;
        ui_message("BT ON: 1 CORE TILL RESTART");
    }
#endif
    want = ui.menu == 1u && (ui.menu_sel == MI_BLEDEV || ui.menu_sel == MI_BLECON) && mb.on;
    if (want != scan_on || (want && scan_gen != mb.generation)) {   /* (again after a link ends: the scan stops for it) */
        scan_on = (uint8_t)want;
        scan_gen = mb.generation;
        mel_ble_scan((int)want);
    }
#if FELUCCA_FLASH
    if (mb_revision != mb_committed && !persist_pending)
        persist_pending = 1;
#endif
    code = mel_ble_code();
    if (code != code_said && code != BLE_NO_PASSKEY) {
        char b[12] = "000000";
        uint32_t i, c = code;
        for (i = 0; i < 6u; i++, c /= 10u)
            b[5u - i] = (char)('0' + c % 10u);
        ui_say("BT PIN ", b);
    }
    code_said = code;
}
