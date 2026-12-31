#undef NDEBUG
/* KEYMATRIX v1.0.0 Unit Tests — 4-Voice Polyphonic Keyboards/Stabs, Live Notes & 27-Key CHOP */
#include "kmx/engine.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

static void test_all_5_keyboard_models(void)
{
    static kmx_303_t v;
    static kmx_track_t trk;
    static float bl[256], br[256];
    uint32_t rng = 0x4B4D58u;
    kmx_track_init_default(&trk, &rng);
    kmx_303_init(&v, 44118.0f);

    for (int m = 0; m <= 100; m += 25) {
        trk.p[AP_WAVE]    = (int16_t)m;
        trk.p[AP_CONTOUR] = 75;
        trk.p[AP_WARM]    = 60;
        trk.p[AP_SATUR]   = 60;
        trk.p[AP_RANGE]   = 4;
        kmx_keys_chord_on(&v, &trk, 57u, 5u, true, true);
        double pk = 0.0;
        for (int b = 0; b < 24; ++b) {
            kmx_keys_render_stereo(&v, &trk, bl, br, 256u);
            for (uint32_t i = 0u; i < 256u; ++i) {
                assert(isfinite(bl[i]) && isfinite(br[i]));
                double a = fmax(fabs(bl[i]), fabs(br[i]));
                if (a > pk) pk = a;
            }
        }
        assert(pk > 0.08 && pk < 8.0);
    }
    printf("  [PASS] All 5 Keyboard/Stab models (Rhodes/Wurli/90sPno/DubStab/Clav) finite\n");
}

static void test_chop_all_27_keys(void)
{
    static kmx_engine_t eng;
    static float out[512];
    kmx_engine_init(&eng, 44118u);
    assert(kmx_engine_post_play(&eng, true));
    for (int b = 0; b < 180; ++b) kmx_engine_process(&eng, out, 256u);

    for (uint16_t k = 0u; k < 27u; ++k) {
        int8_t wi = kmx_key_to_white_idx(k);
        int8_t bi = kmx_key_to_black_idx(k);
        assert(wi >= 0 || bi >= 0);
        kmx_chop_set_keys(&eng.chop, (1u << k), (wi >= 0) ? (uint8_t)wi : 255u, (bi >= 0) ? (uint8_t)bi : 255u);
        for (int b = 0; b < 35; ++b) {
            kmx_engine_process(&eng, out, 256u);
            for (uint32_t i = 0u; i < 512u; ++i) {
                assert(isfinite(out[i]));
                assert(fabsf(out[i]) <= 0.985f);
            }
        }
    }
    printf("  [PASS] All 27 CHOP keys finite & peak <= 0.985\n");
}

int main(void)
{
    printf("=== test_kmx_dsp_synth (v1.0.0 Keyboards/Stabs & CHOP) ===\n");
    test_all_5_keyboard_models();
    test_chop_all_27_keys();
    printf("ALL KEYMATRIX DSP TESTS PASSED!\n");
    return 0;
}
