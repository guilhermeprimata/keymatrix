/* KEYMATRIX v1.0.0 - Emerald Key-Bot UI, Live/Step/Arp Recording HUD, INSPIRE & 41-LED Matrix */
#ifndef KMX_UI_HEADER_H
#define KMX_UI_HEADER_H

#include "kmx/engine.h"
#include "kmx_hal.h"
#include <stdbool.h>
#include <stdint.h>

#define KMX_UI_W 240u
#define KMX_UI_H 240u

typedef enum {
    KMX_BTN_OCT_MINUS = 0,
    KMX_BTN_OCT_PLUS  = 1,
    KMX_BTN_FX        = 2,
    KMX_BTN_SEL       = 3,
    KMX_BTN_ENV       = 4,
    KMX_BTN_LFO       = 5,
    KMX_BTN_EDIT      = 6, /* Tap: HELP / Hold 0.7s: Toggle [CHOP] <-> [KEYB LIVE/STEP/ARP] */
    KMX_BTN_GLO       = 7,
    KMX_BTN_HOME      = 8,
    KMX_BTN_SAVE      = 9,
    KMX_BTN_ARP       = 10,
    KMX_BTN_SEQ       = 11,
    KMX_BTN_PLAY      = 12,
    KMX_BTN_REC       = 13,
    KMX_BTN_COUNT     = 14
} kmx_btn_t;

typedef enum {
    KMX_ENC_K1        = 0,
    KMX_ENC_K2        = 1,
    KMX_ENC_K3        = 2,
    KMX_ENC_K4        = 3,
    KMX_ENC_ALGORITHM = 4,
    KMX_ENC_PRESETS   = 5,
    KMX_ENC_SELECT    = 6,
    KMX_ENC_COUNT     = 7
} kmx_enc_t;

#define AN_BG       0x0841u
#define AN_PANEL    0x10A3u
#define AN_PANEL2   0x1925u
#define AN_GRID     0x2967u
#define AN_YEL      0xFFE0u
#define AN_GRN      0x3FE6u
#define AN_EMR      0x0734u /* #00E5A0 Emerald KeyMatrix signature! */
#define AN_MAG      0xF81Bu
#define AN_CYN      0x07FFu
#define AN_ORG      0xFC60u
#define AN_RED      0xF904u
#define AN_WHT      0xFFFFu
#define AN_DIM      0x632Cu
#define AN_TRANSP   0x0001u

typedef struct {
    uint16_t *fb;
    bool      dirty;
    uint16_t  dx0, dy0, dx1, dy1;
} kmx_gfx_t;

void kmx_gfx_init(kmx_gfx_t *g, uint16_t *fb);
void kmx_gfx_clear_dirty(kmx_gfx_t *g);
void kmx_gfx_mark_dirty(kmx_gfx_t *g, uint16_t x, uint16_t y, uint16_t w, uint16_t h);
void kmx_gfx_put_pixel(kmx_gfx_t *g, int x, int y, uint16_t c);
void kmx_gfx_fill_rect(kmx_gfx_t *g, uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t c);
void kmx_gfx_draw_rect(kmx_gfx_t *g, uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t c);
void kmx_gfx_draw_line(kmx_gfx_t *g, int x0, int y0, int x1, int y1, uint16_t c);
void kmx_gfx_fill_circle(kmx_gfx_t *g, int cx, int cy, int r, uint16_t c);
void kmx_gfx_draw_circle(kmx_gfx_t *g, int cx, int cy, int r, uint16_t c);
void kmx_gfx_draw_text(kmx_gfx_t *g, uint16_t x, uint16_t y, const char *s,
                       uint16_t fg, uint16_t bg, uint8_t scale);

void kmx_gfx_acid_knob(kmx_gfx_t *g, int cx, int cy, int r, uint8_t pct,
                       uint16_t col, const char *label, const char *val);
void kmx_gfx_acid_blob(kmx_gfx_t *g, int cx, int cy, int r, float cutoff, float reso,
                       float accent_flash, float slide_amt, float dist_amt,
                       uint8_t bpm, float complexity, float weight, uint32_t anim_ms);
void kmx_gfx_acid_cassette(kmx_gfx_t *g, uint16_t x, uint16_t y, uint16_t w, uint16_t h,
                           const char *label, bool used, bool selected, bool cur_active, uint16_t col);
void kmx_gfx_acid_help_board(kmx_gfx_t *g, uint32_t anim_ms);

typedef enum {
    KMX_SCR_SPLASH = 0,
    KMX_SCR_PARAMS,
    KMX_SCR_PLAY,
    KMX_SCR_KEYB,        /* Dedicated [KEYB] Live Play / Step-Seq / Arp / Rec Control Screen! */
    KMX_SCR_SLOTS,
    KMX_SCR_HELP,
    KMX_SCR_SCREENSAVER,
    KMX_SCR_COUNT
} kmx_screen_t;

typedef enum {
    KMX_FXANIM_NONE = 0,
    KMX_FXANIM_DICE,
    KMX_FXANIM_SLOTMACH,
    KMX_FXANIM_DRUM,
    KMX_FXANIM_NOTES,
    KMX_FXANIM_ALTER_M,
    KMX_FXANIM_ALTER_R,
    KMX_FXANIM_TAPESAVE,
    KMX_FXANIM_INSPIRE
} kmx_fxanim_t;

typedef struct {
    kmx_gfx_t        gfx;
    kmx_screen_t     screen;
    kmx_screen_t     return_screen;

    kmx_param_page_t param_page;
    uint8_t          slot_cursor;
    bool             slot_mode_load;
    bool             slot_confirm_overwrite;
    uint8_t          help_page;

    /* 2-step confirmation timer to prevent accidental overwrite of [USER] recordings! */
    uint16_t         user_overwrite_ms;

    bool             btn_down[KMX_BTN_COUNT];
    uint16_t         btn_hold_ms[KMX_BTN_COUNT];
    bool             btn_hold_fired[KMX_BTN_COUNT];

    uint32_t         splash_ms;
    uint32_t         anim_ms;
    uint32_t         idle_ms;
    uint16_t         beat1_flash_ms;
    kmx_fxanim_t     fxanim;
    uint8_t          fxanim_level;
    uint16_t         fxanim_ms;
    char             toast[30];
    uint16_t         toast_ms;

    bool             flash_save_req;
    uint16_t         save_led_ms;

    bool             needs_redraw;
    uint8_t          last_step;
    bool             last_playing;
} kmx_ui_t;

void    kmx_ui_init(kmx_ui_t *ui, uint16_t *fb);
void    kmx_ui_toast(kmx_ui_t *ui, const char *msg);
void    kmx_ui_service(kmx_ui_t *ui, kmx_engine_t *eng, uint32_t dt_ms);
void    kmx_ui_on_button(kmx_ui_t *ui, kmx_engine_t *eng, uint16_t btn_id, bool pressed);
void    kmx_ui_on_key(kmx_ui_t *ui, kmx_engine_t *eng, uint16_t key_id, bool pressed);
void    kmx_ui_on_encoder(kmx_ui_t *ui, kmx_engine_t *eng, uint16_t enc_id, int16_t delta);
void    kmx_ui_render(kmx_ui_t *ui, const kmx_engine_t *eng);
uint8_t kmx_ui_btn_led(const kmx_ui_t *ui, const kmx_engine_t *eng, uint16_t btn_id);
uint8_t kmx_ui_key_led(const kmx_ui_t *ui, const kmx_engine_t *eng, uint16_t key_id);

#endif
