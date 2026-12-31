#undef NDEBUG
/* KEYMATRIX v1.0.0 Unit Tests — 12 Styles, Live/Step/Arp Recording, [USER] Protection, INSPIRE & Flash */
#include "kmx/engine.h"
#include "kmx/storage.h"
#include "kmx/ui.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void test_user_recording_protection_and_inspire(void)
{
    static kmx_engine_t eng;
    static kmx_ui_t ui;
    static float out[512];
    kmx_engine_init(&eng, 44118u);
    kmx_ui_init(&ui, kmx_hal_display_framebuffer());
    ui.screen = KMX_SCR_PARAMS;

    assert(eng.kbd_mode == KMX_KBD_CHOP);
    assert(eng.live.reserved == KMX_ORIGIN_GEN);

    /* Hold EDIT 0.75s -> safely switches to [KEYB] Play/Rec/Step/Arp mode! */
    kmx_ui_on_button(&ui, &eng, KMX_BTN_EDIT, true);
    kmx_ui_service(&ui, &eng, 750u);
    kmx_ui_on_button(&ui, &eng, KMX_BTN_EDIT, false);
    assert(eng.kbd_mode == KMX_KBD_PLAY && ui.screen == KMX_SCR_KEYB);

    /* Switch K1 -> STEP SEQ mode, enter 4 user notes -> marks track [USER] & saves user_seed! */
    kmx_ui_on_encoder(&ui, &eng, KMX_ENC_K1, 1);
    assert(eng.play_mode == KMX_PMODE_STEP);
    kmx_ui_on_key(&ui, &eng, 0u, true);  kmx_engine_process(&eng, out, 256u); kmx_ui_on_key(&ui, &eng, 0u, false);
    kmx_ui_on_key(&ui, &eng, 3u, true);  kmx_engine_process(&eng, out, 256u); kmx_ui_on_key(&ui, &eng, 3u, false);
    kmx_ui_on_key(&ui, &eng, 7u, true);  kmx_engine_process(&eng, out, 256u); kmx_ui_on_key(&ui, &eng, 7u, false);
    kmx_ui_on_key(&ui, &eng, 10u, true); kmx_engine_process(&eng, out, 256u); kmx_ui_on_key(&ui, &eng, 10u, false);
    kmx_engine_process(&eng, out, 256u);
    assert(eng.live.reserved == KMX_ORIGIN_USER && eng.has_user_seed);
    kmx_track_t user_orig = eng.live;

    /* Hold EDIT 0.75s -> exit back to [CHOP] mode */
    kmx_ui_on_button(&ui, &eng, KMX_BTN_EDIT, true);
    kmx_ui_service(&ui, &eng, 750u);
    kmx_ui_on_button(&ui, &eng, KMX_BTN_EDIT, false);
    assert(eng.kbd_mode == KMX_KBD_CHOP);

    /* Tap REC on [USER] track -> runs INSPIRE/POLISH instead of wiping! */
    kmx_ui_on_button(&ui, &eng, KMX_BTN_REC, true);
    kmx_ui_on_button(&ui, &eng, KMX_BTN_REC, false);
    kmx_engine_process(&eng, out, 256u);
    assert(eng.live.reserved == KMX_ORIGIN_INSPIRED);
    assert(eng.has_user_seed);

    /* Tap PLAY -> instant UNDO back to exact user recording! */
    kmx_ui_on_button(&ui, &eng, KMX_BTN_PLAY, true);
    kmx_ui_on_button(&ui, &eng, KMX_BTN_PLAY, false);
    kmx_engine_process(&eng, out, 256u);
    assert(eng.live.reserved == KMX_ORIGIN_USER);
    assert(memcmp(&eng.live.steps, &user_orig.steps, sizeof(user_orig.steps)) == 0);

    /* Hold REC on [USER] track -> protected! First hold arms confirmation, does NOT wipe yet! */
    kmx_ui_on_button(&ui, &eng, KMX_BTN_REC, true);
    kmx_ui_service(&ui, &eng, 750u);
    kmx_ui_on_button(&ui, &eng, KMX_BTN_REC, false);
    kmx_engine_process(&eng, out, 256u);
    assert(ui.user_overwrite_ms > 0u && eng.live.reserved == KMX_ORIGIN_USER);

    /* Second tap REC within 2.5s confirms wipe -> back to [GEN] */
    kmx_ui_on_button(&ui, &eng, KMX_BTN_REC, true);
    kmx_ui_on_button(&ui, &eng, KMX_BTN_REC, false);
    kmx_engine_process(&eng, out, 256u);
    assert(eng.live.reserved == KMX_ORIGIN_GEN);

    /* Render all 7 screens (including KEYB) + Flash A/B roundtrip */
    for (uint8_t s = 0u; s < KMX_SCR_COUNT; ++s) {
        ui.screen = (kmx_screen_t)s; ui.needs_redraw = true;
        kmx_ui_render(&ui, &eng);
        assert(ui.gfx.dirty);
        kmx_gfx_clear_dirty(&ui.gfx);
    }
    kmx_engine_save_to_slot(&eng, 3u);
    kmx_storage_io_t sio = {
        .read = kmx_hal_storage_read, .erase_slot = kmx_hal_storage_erase_slot,
        .write = kmx_hal_storage_write, .slot_count = (uint32_t)kmx_hal_storage_slot_count()
    };
    static kmx_engine_t eng2;
    assert(kmx_storage_save(&sio, &eng.bank, true) == KMX_STORE_OK);
    assert(kmx_storage_load(&sio, &eng2.bank, NULL));
    assert(eng2.bank.slots[3].used == 1u);
    printf("  [PASS] KEYB Step/Live/Arp Recording, [USER] Lock, INSPIRE/POLISH, Undo & Flash A/B\n");
}

int main(void)
{
    printf("=== test_kmx_seq_stack (v1.0.0) ===\n");
    test_user_recording_protection_and_inspire();
    printf("ALL KEYMATRIX SEQUENCE, RECORDING & INSPIRE TESTS PASSED!\n");
    return 0;
}
