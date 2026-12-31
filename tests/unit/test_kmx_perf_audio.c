#undef NDEBUG
/* KEYMATRIX v2.0.0 Unit Tests â€” 10-Minute Endurance Stress, All FX + CHOP + UI & Performance Benchmark */
#include "kmx/engine.h"
#include "kmx/ui.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <time.h>

int main(void)
{
    printf("=== test_kmx_perf_audio (v2.0.0) ===\n");
    static kmx_engine_t eng;
    static kmx_ui_t ui;
    static float out[KMX_MAX_BLOCK * 2u];

    kmx_engine_init(&eng, 44118u);
    kmx_ui_init(&ui, kmx_hal_display_framebuffer());

    /* Crank all 4 Audio FX macros to stress full DSP + CHOP + UI simultaneously */
    eng.live.p[AP_COMP]   = 65;
    eng.live.p[AP_DIST]   = 55;
    eng.live.p[AP_REVERB] = 45;
    eng.live.p[AP_DELAY]  = 50;
    eng.live.p[AP_RESO]   = 82;
    eng.live.p[AP_ENVMOD] = 75;
    assert(kmx_engine_post_play(&eng, true));

    const uint32_t total_blocks = 103400u; /* 10 minutes @ 44.118 kHz */
    float max_peak = 0.0f;
    double sq_sum = 0.0;
    clock_t t0 = clock();

    for (uint32_t b = 0u; b < total_blocks; ++b) {
        if ((b % 688u) == 0u && b > 0u) {
            /* Alternate REC hold (full random), GLO tap/hold, and CHOP keys every ~4s */
            uint32_t step = (b / 688u) & 3u;
            if (step == 0u) kmx_gen_randomize_params(&eng.live, &eng.rng), kmx_gen_full(&eng.live, &eng.rng);
            else if (step == 1u) kmx_gen_rhythm(&eng.live, &eng.rng);
            else if (step == 2u) kmx_alter_melody(&eng.live, 3u, &eng.rng);
            else                 kmx_alter_rhythm(&eng.live, 3u, &eng.rng);
            eng.live.p[AP_COMP] = 55; eng.live.p[AP_DIST] = 45;
            eng.live.p[AP_REVERB] = 35; eng.live.p[AP_DELAY] = 40;
            kmx_chop_set_keys(&eng.chop, ((b & 1024u) ? (1u << 4) : 0u), ((b & 1024u) ? 2u : 255u), 255u);
        }
        if ((b % 500u) == 0u) {
            ui.screen = (kmx_screen_t)(1u + ((b / 500u) % (KMX_SCR_COUNT - 1u)));
            ui.needs_redraw = true;
            kmx_ui_render(&ui, &eng);
        }
        kmx_engine_process(&eng, out, KMX_MAX_BLOCK);
        for (uint32_t i = 0u; i < KMX_MAX_BLOCK * 2u; ++i) {
            float s = out[i];
            assert(isfinite(s));
            float a = fabsf(s);
            if (a > max_peak) max_peak = a;
            sq_sum += (double)s * (double)s;
        }
    }
    clock_t t1 = clock();
    double elapsed_ms = (double)(t1 - t0) * 1000.0 / (double)CLOCKS_PER_SEC;
    double us_per_block = (elapsed_ms * 1000.0) / (double)total_blocks;
    double rms_db = 20.0 * log10(sqrt(sq_sum / ((double)total_blocks * (double)KMX_MAX_BLOCK * 2.0)) + 1e-12);

    printf("  10-min Stress (4-Layer Pads + ALL FX + CHOP + Gens + UI): %.1f ms (%.2f us/blk), peak=%.4f, rms=%.2f dBFS\n",
           elapsed_ms, us_per_block, max_peak, rms_db);
    fflush(stdout);

    assert(max_peak <= 0.985f);
    assert(rms_db >= -14.0 && rms_db <= -5.5);
    printf("  [PASS] 10-min stress test 0 NaNs & speaker-safe ceiling!\n");
    return 0;
}
