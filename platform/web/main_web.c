/* KEYMATRIX Emscripten WebAssembly Bridge for Browser Simulator (FM-1_755) */
#include "kmx/engine.h"
#include "kmx/ui.h"
#include <stdint.h>
#include <string.h>

static kmx_engine_t g_eng;
static kmx_ui_t     g_ui;
static uint16_t     g_fb565[KMX_UI_W * KMX_UI_H];
static uint8_t      g_fb_rgba[KMX_UI_W * KMX_UI_H * 4u];

static void convert_fb565_to_rgba(void)
{
    for (uint32_t i = 0u; i < KMX_UI_W * KMX_UI_H; ++i) {
        uint16_t c = g_fb565[i];
        uint8_t r = (uint8_t)(((c >> 11) & 0x1Fu) * 255u / 31u);
        uint8_t g = (uint8_t)(((c >> 5)  & 0x3Fu) * 255u / 63u);
        uint8_t b = (uint8_t)(( c        & 0x1Fu) * 255u / 31u);
        g_fb_rgba[i * 4u + 0u] = r;
        g_fb_rgba[i * 4u + 1u] = g;
        g_fb_rgba[i * 4u + 2u] = b;
        g_fb_rgba[i * 4u + 3u] = 255u;
    }
}

void kmx_web_init(uint32_t sample_rate)
{
    kmx_engine_init(&g_eng, sample_rate ? sample_rate : 44100u);
    kmx_ui_init(&g_ui, g_fb565);
    kmx_ui_render(&g_ui, &g_eng);
    convert_fb565_to_rgba();
    kmx_gfx_clear_dirty(&g_ui.gfx);
}

void kmx_web_process(float *out_lr, uint32_t frames)
{
    kmx_engine_process(&g_eng, out_lr, frames);
}

void kmx_web_service(uint32_t dt_ms)
{
    kmx_ui_service(&g_ui, &g_eng, dt_ms);
}

void kmx_web_render(void)
{
    kmx_ui_render(&g_ui, &g_eng);
    if (g_ui.gfx.dirty) {
        convert_fb565_to_rgba();
        kmx_gfx_clear_dirty(&g_ui.gfx);
    }
}

uint8_t *kmx_web_fb_rgba(void) { return g_fb_rgba; }
void kmx_web_button(uint32_t btn, uint32_t pressed) { kmx_ui_on_button(&g_ui, &g_eng, (uint16_t)btn, pressed != 0u); }
void kmx_web_key(uint32_t key, uint32_t pressed) { kmx_ui_on_key(&g_ui, &g_eng, (uint16_t)key, pressed != 0u); }
void kmx_web_encoder(uint32_t enc, int32_t delta) { kmx_ui_on_encoder(&g_ui, &g_eng, (uint16_t)enc, (int16_t)delta); }
uint32_t kmx_web_btn_led(uint32_t btn) { return kmx_ui_btn_led(&g_ui, &g_eng, (uint16_t)btn); }
uint32_t kmx_web_key_led(uint32_t key) { return kmx_ui_key_led(&g_ui, &g_eng, (uint16_t)key); }

int main(void) { return 0; }
