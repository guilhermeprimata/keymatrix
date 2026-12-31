/* KEYMATRIX v1.0.0 - Emerald Key-Bot UI, Live/Step/Arp Recording HUD, User Protection & INSPIRE */
#include "kmx/ui.h"
#include <stdio.h>
#include <string.h>

static const char *const k_page_names[PG_COUNT] = {
    "GLOBAL", "ENVELOPE", "ASPECT", "PATTERN", "AUDIO"
};
static const uint16_t k_page_cols[PG_COUNT] = {
    AN_EMR, AN_GRN, AN_YEL, AN_MAG, AN_ORG
};
static const char *const k_len_names[4] = { "8 STP", "16STP", "32STP", "64STP" };
static const char *const k_pmode_names[KMX_PMODE_COUNT] = {
    "LIVE", "STEP", "ARP^", "ARPv", "ARP<>", "ARPRN"
};
static const char *const k_rate_names[4] = { "1/8", "1/16", "1/16T", "1/32" };

static const kmx_acid_param_t k_page_map[PG_COUNT][4] = {
    { AP_BPM,     AP_SWING,   AP_LENGTH, AP_COMPLEXITY },
    { AP_ENV_A,   AP_ENV_D,   AP_ENV_S,  AP_ENV_R      },
    { AP_WAVE,    AP_CONTOUR, AP_WARM,   AP_SATUR      },
    { AP_DENSITY, AP_RANGE,   AP_SLIDE,  AP_CHAOS      },
    { AP_COMP,    AP_DIST,    AP_REVERB, AP_DELAY      }
};

static void fmt_slot(char *dst, uint8_t s)
{
    s %= KMX_SLOTS;
    dst[0] = (char)('A' + (s / 8u));
    dst[1] = (char)('1' + (s % 8u));
    dst[2] = '\0';
}

static void fmt_val(const kmx_track_t *t, kmx_acid_param_t p, char *buf, size_t cap)
{
    int v = (int)t->p[p];
    switch (p) {
    case AP_BPM:        snprintf(buf, cap, "%d", v); break;
    case AP_SWING:      snprintf(buf, cap, "%d%%", v); break;
    case AP_LENGTH:     snprintf(buf, cap, "%s", k_len_names[kmx_clampi(v, 0, 3)]); break;
    case AP_COMPLEXITY: snprintf(buf, cap, "%.6s", kmx_style_name((uint8_t)kmx_clampi(v, 0, 11))); break;
    case AP_RANGE: {
        static const char *const vn[6] = { "MONO", "TRIAD", "MIN7", "MAJ7", "ADD9", "JAZZ9" };
        snprintf(buf, cap, "%s", vn[kmx_clampi(v, 0, 5)]);
        break;
    }
    case AP_WAVE:
        if (v < 25)      snprintf(buf, cap, "RHOD");
        else if (v < 50) snprintf(buf, cap, "WURL");
        else if (v < 75) snprintf(buf, cap, "90PN");
        else if (v < 90) snprintf(buf, cap, "STAB");
        else             snprintf(buf, cap, "CLAV");
        break;
    case AP_TUNE: snprintf(buf, cap, "%+dST", v); break;
    case AP_COMP: case AP_DIST: case AP_REVERB: case AP_DELAY:
        if (v == 0) snprintf(buf, cap, "OFF"); else snprintf(buf, cap, "%d%%", v);
        break;
    default: snprintf(buf, cap, "%d%%", v); break;
    }
}

static uint8_t param_pct(const kmx_track_t *t, kmx_acid_param_t p)
{
    int lo = kmx_param_info[p].min, hi = kmx_param_info[p].max;
    int span = hi - lo;
    if (span <= 0) return 0u;
    int v = kmx_clampi((int)t->p[p], lo, hi);
    return (uint8_t)(((v - lo) * 100) / span);
}

static void adj_param(kmx_engine_t *eng, kmx_acid_param_t p, int16_t d)
{
    int lo = kmx_param_info[p].min, hi = kmx_param_info[p].max;
    int span = hi - lo;
    int step = (p == AP_BPM || span <= 30) ? 1 : 2;
    eng->live.p[p] = (int16_t)kmx_clampi((int)eng->live.p[p] + (int)d * step, lo, hi);
    eng->dirty_gen++;
}

static uint32_t next_seed(kmx_ui_t *ui, const kmx_engine_t *eng)
{
    return (ui->anim_ms * 2654435761u) ^ ((uint32_t)eng->step << 20) ^ eng->dirty_gen ^ 0x4B4D58A1u;
}

void kmx_ui_init(kmx_ui_t *ui, uint16_t *fb)
{
    if (!ui) return;
    memset(ui, 0, sizeof(*ui));
    kmx_gfx_init(&ui->gfx, fb);
    ui->screen = KMX_SCR_SPLASH;
    ui->return_screen = KMX_SCR_PARAMS;
    ui->needs_redraw = true;
}

void kmx_ui_toast(kmx_ui_t *ui, const char *msg)
{
    if (!ui || !msg) return;
    snprintf(ui->toast, sizeof(ui->toast), "%s", msg);
    ui->toast_ms = 1400u;
    ui->needs_redraw = true;
}

static void trigger_fxanim(kmx_ui_t *ui, kmx_fxanim_t kind, uint8_t level)
{
    ui->fxanim = kind; ui->fxanim_level = level; ui->fxanim_ms = 560u;
    ui->needs_redraw = true;
}

static void open_screen(kmx_ui_t *ui, kmx_screen_t s)
{
    if (ui->screen != s) {
        if (s == KMX_SCR_SLOTS || s == KMX_SCR_HELP) ui->return_screen = ui->screen;
        ui->screen = s;
    }
    ui->needs_redraw = true;
}

void kmx_ui_service(kmx_ui_t *ui, kmx_engine_t *eng, uint32_t dt_ms)
{
    if (!ui || !eng) return;
    ui->anim_ms += dt_ms;
    ui->idle_ms += dt_ms;

    if (ui->screen == KMX_SCR_SPLASH) {
        ui->splash_ms += dt_ms;
        ui->needs_redraw = true;
        if (ui->splash_ms >= 1350u) {
            ui->screen = eng->playing ? KMX_SCR_PLAY : KMX_SCR_PARAMS;
            ui->needs_redraw = true;
        }
    }
    if (ui->toast_ms > 0u) {
        ui->toast_ms = (dt_ms >= ui->toast_ms) ? 0u : (uint16_t)(ui->toast_ms - dt_ms);
        if (ui->toast_ms == 0u) ui->needs_redraw = true;
    }
    if (ui->user_overwrite_ms > 0u) {
        ui->user_overwrite_ms = (dt_ms >= ui->user_overwrite_ms) ? 0u : (uint16_t)(ui->user_overwrite_ms - dt_ms);
    }
    if (ui->fxanim_ms > 0u) {
        ui->fxanim_ms = (dt_ms >= ui->fxanim_ms) ? 0u : (uint16_t)(ui->fxanim_ms - dt_ms);
        if (ui->fxanim_ms == 0u) ui->fxanim = KMX_FXANIM_NONE;
        ui->needs_redraw = true;
    }
    if (ui->beat1_flash_ms > 0u) {
        ui->beat1_flash_ms = (dt_ms >= ui->beat1_flash_ms) ? 0u : (uint16_t)(ui->beat1_flash_ms - dt_ms);
        ui->needs_redraw = true;
    }
    if (ui->save_led_ms > 0u) {
        ui->save_led_ms = (dt_ms >= ui->save_led_ms) ? 0u : (uint16_t)(ui->save_led_ms - dt_ms);
    }

    for (uint16_t b = 0u; b < KMX_BTN_COUNT; ++b) {
        if (!ui->btn_down[b] || ui->btn_hold_fired[b]) continue;
        ui->btn_hold_ms[b] = (uint16_t)(ui->btn_hold_ms[b] + dt_ms);

        if (b == KMX_BTN_EDIT && ui->btn_hold_ms[b] >= 700u) {
            /* Safe 0.7s hold toggles [CHOP] <-> [KEYB PLAY/REC/STEP/ARP] */
            ui->btn_hold_fired[b] = true;
            eng->kbd_mode = (eng->kbd_mode == KMX_KBD_CHOP) ? KMX_KBD_PLAY : KMX_KBD_CHOP;
            eng->key_mask = 0u;
            (void)kmx_engine_post_chop_keys(eng, 0u, 255u, 255u);
            if (eng->kbd_mode == KMX_KBD_PLAY) {
                open_screen(ui, KMX_SCR_KEYB);
                kmx_ui_toast(ui, "KEYS: PLAY/REC/ARP MODE");
            } else {
                eng->rec_arm = false;
                ui->screen = eng->playing ? KMX_SCR_PLAY : KMX_SCR_PARAMS;
                kmx_ui_toast(ui, "KEYS: CHOP FX MODE");
            }
        } else if (b == KMX_BTN_REC && ui->btn_hold_ms[b] >= 700u) {
            ui->btn_hold_fired[b] = true;
            if (eng->kbd_mode == KMX_KBD_PLAY) {
                (void)kmx_engine_post_clear_user(eng);
                kmx_ui_toast(ui, "CLEARED USER CANVAS!");
            } else if (eng->live.reserved != KMX_ORIGIN_GEN && ui->user_overwrite_ms == 0u) {
                ui->user_overwrite_ms = 2600u;
                kmx_ui_toast(ui, "USER LOCK! TAP REC TO WIPE");
            } else {
                ui->user_overwrite_ms = 0u;
                (void)kmx_engine_post_gen(eng, KMX_CMD_GEN_FULL, 1u, next_seed(ui, eng));
                trigger_fxanim(ui, KMX_FXANIM_SLOTMACH, 4u);
                kmx_ui_toast(ui, "JACKPOT! FULL RANDOM KEYS");
            }
        } else if (b == KMX_BTN_GLO && ui->btn_hold_ms[b] >= 700u) {
            ui->btn_hold_fired[b] = true;
            (void)kmx_engine_post_gen(eng, KMX_CMD_GEN_MELODY, 0u, next_seed(ui, eng));
            trigger_fxanim(ui, KMX_FXANIM_NOTES, 4u);
            kmx_ui_toast(ui, "NEW CHORDS (SAME RHYTHM)");
        } else if (b == KMX_BTN_SAVE && ui->btn_hold_ms[b] >= 700u) {
            ui->btn_hold_fired[b] = true;
            ui->slot_cursor = eng->bank.active_slot;
            ui->slot_mode_load = false;
            ui->slot_confirm_overwrite = false;
            open_screen(ui, KMX_SCR_SLOTS);
            kmx_ui_toast(ui, "SELECT SLOT  OCT+:OK");
        } else if (b == KMX_BTN_PLAY && ui->btn_hold_ms[b] >= 750u) {
            ui->btn_hold_fired[b] = true;
            uint8_t nm = eng->bank.speaker_mode ? 0u : 1u;
            (void)kmx_engine_post_speaker(eng, nm);
            kmx_ui_toast(ui, nm ? "OUT: LINE / PHONES" : "OUT: FM1 SPEAKER");
        }
    }

    if (!eng->playing && ui->screen == KMX_SCR_PARAMS && ui->idle_ms >= 30000u) {
        ui->screen = KMX_SCR_SCREENSAVER;
        ui->needs_redraw = true;
    }
    if (eng->step != ui->last_step || eng->playing != ui->last_playing) {
        if (eng->playing && (eng->step % 16u) == 0u && eng->step != ui->last_step) ui->beat1_flash_ms = 110u;
        ui->last_step = eng->step;
        ui->last_playing = eng->playing;
        ui->needs_redraw = true;
    }
    if (ui->screen == KMX_SCR_PLAY || ui->screen == KMX_SCR_KEYB ||
        ui->screen == KMX_SCR_SCREENSAVER || ui->screen == KMX_SCR_HELP) {
        ui->needs_redraw = true;
    }
}

void kmx_ui_on_button(kmx_ui_t *ui, kmx_engine_t *eng, uint16_t btn_id, bool pressed)
{
    if (!ui || !eng || btn_id >= KMX_BTN_COUNT) return;
    ui->idle_ms = 0u;
    if (ui->screen == KMX_SCR_SPLASH && pressed) {
        ui->screen = eng->playing ? KMX_SCR_PLAY : KMX_SCR_PARAMS;
        ui->needs_redraw = true;
    }
    if (ui->screen == KMX_SCR_SCREENSAVER && pressed) {
        ui->screen = eng->playing ? KMX_SCR_PLAY : KMX_SCR_PARAMS;
        ui->needs_redraw = true;
        return;
    }

    if (pressed) {
        ui->btn_down[btn_id] = true;
        ui->btn_hold_ms[btn_id] = 0u;
        ui->btn_hold_fired[btn_id] = false;

        if (ui->screen == KMX_SCR_SLOTS) {
            if (btn_id == KMX_BTN_OCT_PLUS) {
                uint8_t s = ui->slot_cursor % KMX_SLOTS;
                if (ui->slot_mode_load) {
                    if (eng->bank.slots[s].used) {
                        (void)kmx_engine_post_load_slot(eng, s);
                        char sb[4], msg[24]; fmt_slot(sb, s);
                        snprintf(msg, sizeof(msg), "LOADED %s!", sb);
                        kmx_ui_toast(ui, msg);
                        ui->screen = eng->playing ? KMX_SCR_PLAY : KMX_SCR_PARAMS;
                    } else kmx_ui_toast(ui, "SLOT IS EMPTY");
                } else {
                    if (eng->bank.slots[s].used && !ui->slot_confirm_overwrite) {
                        ui->slot_confirm_overwrite = true;
                        char sb[4], msg[26]; fmt_slot(sb, s);
                        snprintf(msg, sizeof(msg), "OVERWRITE %s? OCT+ YES", sb);
                        kmx_ui_toast(ui, msg);
                    } else {
                        kmx_engine_save_to_slot(eng, s);
                        ui->flash_save_req = true; ui->save_led_ms = 650u;
                        trigger_fxanim(ui, KMX_FXANIM_TAPESAVE, 1u);
                        char sb[4], msg[24]; fmt_slot(sb, s);
                        snprintf(msg, sizeof(msg), "SAVED TO %s!", sb);
                        kmx_ui_toast(ui, msg);
                        ui->screen = eng->playing ? KMX_SCR_PLAY : KMX_SCR_PARAMS;
                    }
                }
                ui->needs_redraw = true;
                return;
            }
            if (btn_id == KMX_BTN_OCT_MINUS) {
                ui->screen = (ui->return_screen == KMX_SCR_SLOTS)
                             ? (eng->playing ? KMX_SCR_PLAY : KMX_SCR_PARAMS) : ui->return_screen;
                kmx_ui_toast(ui, "CANCELLED");
                ui->needs_redraw = true;
                return;
            }
        }

        if (btn_id == KMX_BTN_OCT_PLUS) {
            (void)kmx_engine_post_play(eng, true);
            if (ui->screen != KMX_SCR_HELP && ui->screen != KMX_SCR_SLOTS && ui->screen != KMX_SCR_KEYB) {
                ui->screen = KMX_SCR_PLAY;
            }
            ui->needs_redraw = true;
        } else if (btn_id == KMX_BTN_OCT_MINUS) {
            if (eng->kbd_mode == KMX_KBD_PLAY && eng->play_mode == KMX_PMODE_STEP && !eng->playing) {
                /* In Step-Seq while stopped, OCT- inserts a Rest and advances cursor! */
                eng->live.steps[eng->step_cursor % kmx_track_length_steps(&eng->live)].r_flags = 0u;
                eng->step_cursor = (uint8_t)((eng->step_cursor + 1u) % kmx_track_length_steps(&eng->live));
                kmx_ui_toast(ui, "STEP REST");
            } else {
                (void)kmx_engine_post_play(eng, false);
                if (ui->screen == KMX_SCR_PLAY) ui->screen = KMX_SCR_PARAMS;
            }
            ui->needs_redraw = true;
        }
        return;
    }

    bool held = ui->btn_hold_fired[btn_id];
    ui->btn_down[btn_id] = false;
    ui->btn_hold_ms[btn_id] = 0u;
    ui->btn_hold_fired[btn_id] = false;
    if (held) return;

    switch (btn_id) {
    case KMX_BTN_REC:
        if (eng->kbd_mode == KMX_KBD_PLAY) {
            eng->rec_arm = !eng->rec_arm;
            kmx_ui_toast(ui, eng->rec_arm ? "REC ARMED (PLAY KEYS!)" : "REC DISARMED");
        } else if (ui->user_overwrite_ms > 0u) {
            ui->user_overwrite_ms = 0u;
            (void)kmx_engine_post_gen(eng, KMX_CMD_GEN_FULL, 1u, next_seed(ui, eng));
            trigger_fxanim(ui, KMX_FXANIM_SLOTMACH, 4u);
            kmx_ui_toast(ui, "NEW RANDOM TRACK [GEN]");
        } else if (eng->live.reserved == KMX_ORIGIN_USER || eng->live.reserved == KMX_ORIGIN_INSPIRED) {
            (void)kmx_engine_post_gen(eng, KMX_CMD_GEN_INSPIRE, 0u, next_seed(ui, eng));
            trigger_fxanim(ui, KMX_FXANIM_INSPIRE, 4u);
            kmx_ui_toast(ui, "INSPIRE! POLISHED IDEA");
        } else {
            (void)kmx_engine_post_gen(eng, KMX_CMD_GEN_FULL, 0u, next_seed(ui, eng));
            trigger_fxanim(ui, KMX_FXANIM_DICE, 1u);
            kmx_ui_toast(ui, "NEW CHORD TRACK!");
        }
        break;
    case KMX_BTN_GLO:
        (void)kmx_engine_post_gen(eng, KMX_CMD_GEN_RHYTHM, 0u, next_seed(ui, eng));
        trigger_fxanim(ui, KMX_FXANIM_DRUM, 1u);
        kmx_ui_toast(ui, "NEW RHYTHM (SAME CHORDS)");
        break;
    case KMX_BTN_FX: case KMX_BTN_SEL: case KMX_BTN_ENV: case KMX_BTN_LFO: {
        uint8_t lvl = (uint8_t)(btn_id - KMX_BTN_FX + 1u);
        (void)kmx_engine_post_gen(eng, KMX_CMD_ALTER_MELODY, lvl, next_seed(ui, eng));
        trigger_fxanim(ui, KMX_FXANIM_ALTER_M, lvl);
        char msg[24]; snprintf(msg, sizeof(msg), "CHORD MUTATE LVL %u", (unsigned)lvl);
        kmx_ui_toast(ui, msg);
        break;
    }
    case KMX_BTN_SAVE:
        if (ui->screen == KMX_SCR_SLOTS) {
            ui->slot_mode_load = !ui->slot_mode_load;
            ui->slot_confirm_overwrite = false;
            kmx_ui_toast(ui, ui->slot_mode_load ? "MODE: LOAD SLOT" : "MODE: SAVE SLOT");
            break;
        }
        /* FALLTHROUGH */
    case KMX_BTN_HOME: case KMX_BTN_ARP: case KMX_BTN_SEQ: {
        uint8_t lvl = (btn_id == KMX_BTN_HOME) ? 1u : (uint8_t)(btn_id - KMX_BTN_HOME + 1u);
        (void)kmx_engine_post_gen(eng, KMX_CMD_ALTER_RHYTHM, lvl, next_seed(ui, eng));
        trigger_fxanim(ui, KMX_FXANIM_ALTER_R, lvl);
        char msg[24]; snprintf(msg, sizeof(msg), "RHYTHM MUTATE LVL %u", (unsigned)lvl);
        kmx_ui_toast(ui, msg);
        break;
    }
    case KMX_BTN_EDIT:
        if (ui->screen == KMX_SCR_HELP) {
            ui->screen = (ui->return_screen == KMX_SCR_HELP)
                         ? (eng->playing ? KMX_SCR_PLAY : KMX_SCR_PARAMS) : ui->return_screen;
        } else {
            ui->help_page = 0u;
            open_screen(ui, KMX_SCR_HELP);
        }
        ui->needs_redraw = true;
        break;
    case KMX_BTN_PLAY:
        (void)kmx_engine_post_undo(eng);
        kmx_ui_toast(ui, eng->undo_count > 0u ? "UNDO!" : "NOTHING TO UNDO");
        break;
    default: break;
    }
}

void kmx_ui_on_key(kmx_ui_t *ui, kmx_engine_t *eng, uint16_t key_id, bool pressed)
{
    if (!ui || !eng || key_id >= 27u) return;
    ui->idle_ms = 0u;
    if (ui->screen == KMX_SCR_SPLASH || ui->screen == KMX_SCR_SCREENSAVER) {
        ui->screen = (eng->kbd_mode == KMX_KBD_PLAY) ? KMX_SCR_KEYB
                   : (eng->playing ? KMX_SCR_PLAY : KMX_SCR_PARAMS);
    }

    if (pressed) eng->key_mask |= (1u << key_id);
    else         eng->key_mask &= ~(1u << key_id);

    if (eng->kbd_mode == KMX_KBD_PLAY) {
        (void)kmx_engine_post_live_key(eng, (uint8_t)key_id, pressed);
    } else {
        uint8_t w = 255u, b = 255u;
        for (uint16_t k = 0u; k < 27u; ++k) {
            if (!(eng->key_mask & (1u << k))) continue;
            int8_t wi = kmx_key_to_white_idx(k);
            int8_t bi = kmx_key_to_black_idx(k);
            if (wi >= 0) w = (uint8_t)wi;
            if (bi >= 0) b = (uint8_t)bi;
        }
        eng->chop_white = w; eng->chop_black = b;
        (void)kmx_engine_post_chop_keys(eng, eng->key_mask, w, b);
    }
    ui->needs_redraw = true;
}

void kmx_ui_on_encoder(kmx_ui_t *ui, kmx_engine_t *eng, uint16_t enc_id, int16_t delta)
{
    if (!ui || !eng || delta == 0) return;
    ui->idle_ms = 0u;
    if (ui->screen == KMX_SCR_SPLASH || ui->screen == KMX_SCR_SCREENSAVER) {
        ui->screen = eng->playing ? KMX_SCR_PLAY : KMX_SCR_PARAMS;
    }

    if (enc_id == KMX_ENC_SELECT) {
        if (ui->screen == KMX_SCR_SLOTS) {
            ui->slot_cursor = (uint8_t)((ui->slot_cursor + KMX_SLOTS + (delta % (int)KMX_SLOTS)) % KMX_SLOTS);
            ui->slot_confirm_overwrite = false;
        } else if (ui->screen == KMX_SCR_HELP) {
            ui->help_page = (uint8_t)((ui->help_page + 3 + (delta % 3)) % 3);
        } else {
            /* Cycle seamlessly: PLAY <-> KEYB(if KBD_PLAY) <-> 5 param pages */
            int extra = (eng->kbd_mode == KMX_KBD_PLAY) ? 2 : 1;
            int total = (int)PG_COUNT + extra;
            int idx = (ui->screen == KMX_SCR_PLAY) ? 0
                    : ((ui->screen == KMX_SCR_KEYB) ? 1
                    : (extra + (int)(ui->param_page % PG_COUNT)));
            int nxt = (idx + total + (delta % total)) % total;
            if (nxt == 0) ui->screen = eng->playing ? KMX_SCR_PLAY : KMX_SCR_PARAMS;
            else if (eng->kbd_mode == KMX_KBD_PLAY && nxt == 1) ui->screen = KMX_SCR_KEYB;
            else {
                ui->param_page = (kmx_param_page_t)((nxt - extra + (int)PG_COUNT) % (int)PG_COUNT);
                ui->screen = KMX_SCR_PARAMS;
            }
        }
        ui->needs_redraw = true;
        return;
    }

    if (enc_id == KMX_ENC_PRESETS)   { adj_param(eng, AP_TUNE,   delta); ui->needs_redraw = true; return; }
    if (enc_id == KMX_ENC_ALGORITHM) { adj_param(eng, AP_ACCENT, delta); ui->needs_redraw = true; return; }

    if (enc_id < 4u) {
        if (ui->screen == KMX_SCR_KEYB) {
            if (enc_id == 0u)      eng->play_mode = (uint8_t)((eng->play_mode + KMX_PMODE_COUNT + (delta > 0 ? 1 : -1)) % KMX_PMODE_COUNT);
            else if (enc_id == 1u) {
                if (eng->play_mode == KMX_PMODE_STEP) {
                    uint8_t len = kmx_track_length_steps(&eng->live);
                    eng->step_cursor = (uint8_t)((eng->step_cursor + len + (delta > 0 ? 1 : -1)) % len);
                } else {
                    eng->arp_rate = (uint8_t)((eng->arp_rate + 4 + (delta > 0 ? 1 : -1)) % 4);
                }
            } else if (enc_id == 2u) eng->rec_oct = (int8_t)kmx_clampi((int)eng->rec_oct + (delta > 0 ? 1 : -1), -2, 2);
            else if (enc_id == 3u) eng->rec_replace = !eng->rec_replace;
            ui->needs_redraw = true;
            return;
        }
        bool on_param_scr = (ui->screen == KMX_SCR_PARAMS || ui->screen == KMX_SCR_SLOTS || ui->screen == KMX_SCR_HELP);
        bool page_mode = on_param_scr ? !ui->btn_down[KMX_BTN_EDIT] : ui->btn_down[KMX_BTN_EDIT];
        if (page_mode) {
            kmx_acid_param_t p = k_page_map[ui->param_page % PG_COUNT][enc_id];
            adj_param(eng, p, delta);
            if (p == AP_BPM) kmx_engine_sync_hardware(eng);
        } else {
            static const kmx_acid_param_t play_map[4] = { AP_CUTOFF, AP_RESO, AP_ENVMOD, AP_DECAY };
            adj_param(eng, play_map[enc_id], delta);
        }
        ui->needs_redraw = true;
    }
}

/* ==================== EMERALD KEY-BOT RENDERERS (240x240 RGB565) ==================== */

static void draw_origin_badge(kmx_gfx_t *g, const kmx_engine_t *eng, uint32_t anim_ms)
{
    const char *tag = "GEN";
    uint16_t bg = AN_GRN, fg = AN_BG;
    if (eng->rec_arm) {
        tag = "REC"; bg = ((anim_ms / 180u) & 1u) ? AN_RED : AN_ORG; fg = AN_WHT;
    } else if (eng->live.reserved == KMX_ORIGIN_USER) {
        tag = "USR"; bg = AN_CYN; fg = AN_BG;
    } else if (eng->live.reserved == KMX_ORIGIN_INSPIRED) {
        tag = "INS"; bg = AN_MAG; fg = AN_WHT;
    }
    kmx_gfx_fill_rect(g, 108u, 3u, 22u, 12u, bg);
    kmx_gfx_draw_text(g, 110u, 5u, tag, fg, AN_TRANSP, 1u);
}

static void draw_header(kmx_gfx_t *g, const kmx_engine_t *eng, const char *title, uint16_t col, uint32_t anim_ms)
{
    kmx_gfx_fill_rect(g, 0u, 0u, KMX_UI_W, 18u, AN_PANEL2);
    kmx_gfx_fill_rect(g, 0u, 18u, KMX_UI_W, 2u, col);
    kmx_gfx_draw_text(g, 5u, 5u, title, col, AN_TRANSP, 1u);
    draw_origin_badge(g, eng, anim_ms);

    char r[20];
    uint8_t st = (uint8_t)kmx_clampi(eng->live.p[AP_COMPLEXITY], 0, (int)KMX_STYLE_COUNT - 1);
    snprintf(r, sizeof(r), "%-7s%3d", kmx_style_name(st), (int)eng->live.p[AP_BPM]);
    kmx_gfx_draw_text(g, 134u, 5u, r, AN_WHT, AN_TRANSP, 1u);
}

static void draw_rec_frame_if_armed(kmx_ui_t *ui, const kmx_engine_t *eng)
{
    if (!eng->rec_arm) return;
    uint16_t rc = ((ui->anim_ms / 180u) & 1u) ? AN_RED : AN_ORG;
    kmx_gfx_draw_rect(&ui->gfx, 0u, 0u, KMX_UI_W, KMX_UI_H, rc);
    kmx_gfx_draw_rect(&ui->gfx, 1u, 1u, KMX_UI_W - 2u, KMX_UI_H - 2u, rc);
}

static void draw_footer_or_toast(kmx_ui_t *ui, const kmx_engine_t *eng)
{
    kmx_gfx_t *g = &ui->gfx;
    if (eng->kbd_mode == KMX_KBD_CHOP && (eng->chop_white < 16u || eng->chop_black < 11u)) {
        uint16_t bg = ((ui->anim_ms / 80u) & 1u) ? AN_ORG : AN_MAG;
        kmx_gfx_fill_rect(g, 0u, 214u, KMX_UI_W, 26u, bg);
        char msg[32];
        const char *wn = (eng->chop_white < 16u) ? kmx_chop_white_name(eng->chop_white) : "";
        const char *bn = (eng->chop_black < 11u) ? kmx_chop_black_name(eng->chop_black) : "";
        snprintf(msg, sizeof(msg), "CHOP: %s %s", wn, bn);
        kmx_gfx_draw_text(g, 8u, 222u, msg, AN_BG, AN_TRANSP, 2u);
        return;
    }
    if (ui->toast_ms > 0u) {
        kmx_gfx_fill_rect(g, 0u, 220u, KMX_UI_W, 20u, AN_YEL);
        kmx_gfx_draw_text(g, 6u, 226u, ui->toast, AN_BG, AN_TRANSP, 1u);
        return;
    }
    kmx_gfx_fill_rect(g, 0u, 220u, KMX_UI_W, 20u, AN_PANEL);
    kmx_gfx_fill_rect(g, 0u, 219u, KMX_UI_W, 1u, AN_GRID);
    char sb[4], line[44];
    fmt_slot(sb, eng->bank.active_slot);
    snprintf(line, sizeof(line), "%s %s S%02u/%02u %s",
             eng->playing ? "PLAY" : "STOP", sb,
             (unsigned)(eng->step + 1u), (unsigned)kmx_track_length_steps(&eng->live),
             (eng->kbd_mode == KMX_KBD_PLAY) ? "KEYS:PLAY" : "EDIT*:KEYB");
    kmx_gfx_draw_text(g, 6u, 226u, line, eng->playing ? AN_EMR : AN_CYN, AN_TRANSP, 1u);
}

static void draw_fxanim_overlay(kmx_ui_t *ui)
{
    if (ui->fxanim == KMX_FXANIM_NONE || ui->fxanim_ms == 0u) return;
    kmx_gfx_t *g = &ui->gfx;
    kmx_gfx_fill_rect(g, 38u, 86u, 164u, 46u, AN_BG);
    uint16_t col = (ui->fxanim == KMX_FXANIM_INSPIRE) ? AN_MAG
                 : ((ui->fxanim == KMX_FXANIM_ALTER_R) ? AN_CYN : AN_EMR);
    kmx_gfx_draw_rect(g, 38u, 86u, 164u, 46u, col);
    kmx_gfx_draw_rect(g, 40u, 88u, 160u, 42u, AN_WHT);
    const char *txt = (ui->fxanim == KMX_FXANIM_INSPIRE) ? "INSPIRE POLISH!"
                    : ((ui->fxanim == KMX_FXANIM_SLOTMACH) ? "777 RANDOM ALL!"
                    : ((ui->fxanim == KMX_FXANIM_TAPESAVE) ? "FLASH SAVED!" : "NEW CHORD GROOVE"));
    kmx_gfx_draw_text(g, 52u, 105u, txt, col, AN_TRANSP, 1u);
}

static void render_splash(kmx_ui_t *ui)
{
    kmx_gfx_t *g = &ui->gfx;
    kmx_gfx_fill_rect(g, 0u, 0u, KMX_UI_W, KMX_UI_H, AN_BG);
    kmx_gfx_acid_blob(g, 120, 94, 34, 0.78f, 0.40f, 0.5f, 0.2f, 0.0f, 122u, 0.60f, 0.65f, ui->splash_ms);
    kmx_gfx_draw_text(g, 38u, 152u, "KEYMATRIX", AN_EMR, AN_TRANSP, 3u);
    kmx_gfx_draw_text(g, 18u, 186u, "CHORDS, STABS & DX7 KEYBOARDS", AN_CYN, AN_TRANSP, 1u);
    kmx_gfx_draw_text(g, 44u, 202u, "PROJETO PRIMATA // V1.0", AN_YEL, AN_TRANSP, 1u);
}

static void render_play(kmx_ui_t *ui, const kmx_engine_t *eng)
{
    kmx_gfx_t *g = &ui->gfx;
    uint16_t bg = (ui->beat1_flash_ms > 0u) ? 0x0904u : AN_BG;
    kmx_gfx_fill_rect(g, 0u, 0u, KMX_UI_W, KMX_UI_H, bg);
    draw_header(g, eng, "KEYS LIVE", AN_EMR, ui->anim_ms);

    kmx_gfx_fill_rect(g, 4u, 23u, 232u, 28u, AN_PANEL);
    kmx_gfx_draw_rect(g, 4u, 23u, 232u, 28u, AN_GRID);
    static const kmx_acid_param_t k6[6] = { AP_TUNE, AP_CUTOFF, AP_RESO, AP_ENVMOD, AP_DECAY, AP_ACCENT };
    static const char *const k6l[6] = { "TUN", "CUT", "RES", "BIT", "DEC", "ACC" };
    static const uint16_t k6c[6] = { AN_CYN, AN_EMR, AN_GRN, AN_MAG, AN_ORG, AN_YEL };
    for (int i = 0; i < 6; ++i) {
        uint16_t bx = (uint16_t)(8u + i * 38u);
        uint8_t pct = param_pct(&eng->live, k6[i]);
        kmx_gfx_draw_text(g, bx, 26u, k6l[i], AN_WHT, AN_TRANSP, 1u);
        kmx_gfx_fill_rect(g, bx, 36u, 32u, 6u, AN_BG);
        kmx_gfx_fill_rect(g, bx, 36u, (uint16_t)((pct * 32u) / 100u), 6u, k6c[i]);
        char vb[8]; snprintf(vb, sizeof(vb), "%d", (int)eng->live.p[k6[i]]);
        kmx_gfx_draw_text(g, bx, 43u, vb, k6c[i], AN_TRANSP, 1u);
    }

    const uint8_t len = kmx_track_length_steps(&eng->live);
    uint8_t page_base = (uint8_t)((eng->step / 16u) * 16u);
    static const int8_t rx[16] = {  0,  25,  46,  60,  64,  60,  46,  25,   0, -25, -46, -60, -64, -60, -46, -25 };
    static const int8_t ry[16] = { -58, -54, -41, -22,   0,  22,  41,  54,  58,  54,  41,  22,   0, -22, -41, -54 };
    for (uint8_t i = 0u; i < 16u; ++i) {
        uint8_t si = (uint8_t)(page_base + i);
        if (si >= len) break;
        const kmx_step_t *st = &eng->live.steps[si];
        bool cur = eng->playing && (eng->step == si);
        uint16_t lc = cur ? AN_WHT
                    : ((st->r_flags & KMX_RF_ACCENT) ? AN_YEL
                    : ((st->m_flags & KMX_MF_SLIDE)  ? AN_CYN
                    : ((st->r_flags & KMX_RF_ON)     ? AN_EMR : AN_GRID)));
        kmx_gfx_fill_circle(g, 120 + rx[i], 114 + ry[i], cur ? 6 : 4, lc);
    }

    float dist_n = (float)eng->live.p[AP_DIST] * 0.01f;
    float weight_n = kmx_clampf(eng->voice.peak * 0.70f + dist_n * 0.25f, 0.0f, 1.0f);
    kmx_gfx_acid_blob(g, 120, 114, 30,
                      eng->voice.ui_cutoff_norm, eng->voice.ui_reso_norm,
                      eng->voice.ui_accent_flash, eng->voice.ui_slide_amt,
                      dist_n, (uint8_t)eng->live.p[AP_BPM], 0.55f, weight_n, ui->anim_ms);

    kmx_gfx_fill_rect(g, 6u, 178u, 228u, 36u, AN_PANEL);
    kmx_gfx_draw_rect(g, 6u, 178u, 228u, 36u, AN_EMR);
    uint32_t r0 = eng->voice.scope_w;
    int py = 196;
    for (uint32_t x = 0u; x < 220u; x += 2u) {
        uint32_t idx = (r0 + (x * KMX_SCOPE_LEN) / 220u) % KMX_SCOPE_LEN;
        int y = 196 - ((int)eng->voice.scope[idx] * 15) / 127;
        if (y < 180) y = 180;
        if (y > 211) y = 211;
        uint16_t wc = (x & 8u) ? AN_EMR : AN_CYN;
        if (x > 0u) kmx_gfx_draw_line(g, (int)(10u + x - 2u), py, (int)(10u + x), y, wc);
        py = y;
    }

    draw_fxanim_overlay(ui);
    draw_footer_or_toast(ui, eng);
    draw_rec_frame_if_armed(ui, eng);
}

static void render_keyb(kmx_ui_t *ui, const kmx_engine_t *eng)
{
    kmx_gfx_t *g = &ui->gfx;
    kmx_gfx_fill_rect(g, 0u, 0u, KMX_UI_W, KMX_UI_H, AN_BG);
    draw_header(g, eng, "KEYB / REC", eng->rec_arm ? AN_RED : AN_CYN, ui->anim_ms);

    /* 4 Live K1..K4 Keyboard/Rec Boxes */
    char v0[10], v1[10], v2[10], v3[10];
    snprintf(v0, sizeof(v0), "%s", k_pmode_names[eng->play_mode % KMX_PMODE_COUNT]);
    if (eng->play_mode == KMX_PMODE_STEP) snprintf(v1, sizeof(v1), "S%02u", (unsigned)(eng->step_cursor + 1u));
    else                                  snprintf(v1, sizeof(v1), "%s", k_rate_names[eng->arp_rate & 3u]);
    snprintf(v2, sizeof(v2), "%+d OCT", (int)eng->rec_oct);
    snprintf(v3, sizeof(v3), "%s", eng->rec_replace ? "REPL" : "OVDB");

    const char *lbls[4] = { "K1 MODE", (eng->play_mode == KMX_PMODE_STEP) ? "K2 STEP" : "K2 RATE", "K3 OCT", "K4 REC" };
    const char *vals[4] = { v0, v1, v2, v3 };
    for (int k = 0; k < 4; ++k) {
        uint16_t bx = (uint16_t)(6u + k * 58u);
        kmx_gfx_fill_rect(g, bx, 26u, 54u, 42u, AN_PANEL2);
        kmx_gfx_draw_rect(g, bx, 26u, 54u, 42u, (k == 0) ? AN_EMR : AN_CYN);
        kmx_gfx_draw_text(g, (uint16_t)(bx + 4u), 32u, lbls[k], AN_DIM, AN_TRANSP, 1u);
        kmx_gfx_draw_text(g, (uint16_t)(bx + 4u), 48u, vals[k], AN_WHT, AN_TRANSP, 1u);
    }

    /* Interactive Step Grid (16 steps) */
    uint8_t len = kmx_track_length_steps(&eng->live);
    for (uint8_t s = 0u; s < 16u && s < len; ++s) {
        uint16_t sx = (uint16_t)(8u + s * 14u);
        bool on = (eng->live.steps[s].r_flags & KMX_RF_ON) != 0u;
        bool cur = (eng->play_mode == KMX_PMODE_STEP) ? (eng->step_cursor == s) : (eng->playing && (eng->step % 16u) == s);
        uint16_t c = cur ? AN_WHT : (on ? AN_EMR : AN_GRID);
        kmx_gfx_fill_rect(g, sx, 78u, 11u, 16u, c);
    }

    /* Live 16-White-Key Mini Piano Visualizer */
    for (uint16_t w = 0u; w < 16u; ++w) {
        uint16_t kx = (uint16_t)(8u + w * 14u);
        bool lit = false;
        for (uint16_t k = 0u; k < 27u; ++k) {
            if ((eng->key_mask & (1u << k)) && kmx_key_to_white_idx(k) == (int8_t)w) lit = true;
        }
        kmx_gfx_fill_rect(g, kx, 108u, 12u, 62u, lit ? AN_EMR : AN_WHT);
        kmx_gfx_draw_rect(g, kx, 108u, 12u, 62u, AN_BG);
    }
    kmx_gfx_draw_text(g, 8u, 180u, "REC TAP:ARM  HOLD:CLEAR CANVAS", AN_YEL, AN_TRANSP, 1u);
    kmx_gfx_draw_text(g, 8u, 194u, "EDIT HOLD:EXIT TO CHOP/INSPIRE", AN_CYN, AN_TRANSP, 1u);

    draw_footer_or_toast(ui, eng);
    draw_rec_frame_if_armed(ui, eng);
}

static void render_params(kmx_ui_t *ui, const kmx_engine_t *eng)
{
    kmx_gfx_t *g = &ui->gfx;
    kmx_gfx_fill_rect(g, 0u, 0u, KMX_UI_W, KMX_UI_H, AN_BG);
    uint8_t pg = ui->param_page % PG_COUNT;
    uint16_t col = k_page_cols[pg];
    draw_header(g, eng, eng->playing ? "EDIT LIVE" : "KEYMATRIX", col, ui->anim_ms);

    for (uint8_t i = 0u; i < PG_COUNT; ++i) {
        uint16_t tx = (uint16_t)(4u + i * 47u);
        bool sel = (i == pg);
        kmx_gfx_fill_rect(g, tx, 23u, 45u, 15u, sel ? k_page_cols[i] : AN_PANEL);
        kmx_gfx_draw_rect(g, tx, 23u, 45u, 15u, k_page_cols[i]);
        char lbl[5]; snprintf(lbl, sizeof(lbl), "%.4s", k_page_names[i]);
        kmx_gfx_draw_text(g, (uint16_t)(tx + 10u), 27u, lbl, sel ? AN_BG : k_page_cols[i], AN_TRANSP, 1u);
    }

    kmx_gfx_fill_rect(g, 6u, 42u, 228u, 28u, AN_PANEL);
    kmx_gfx_draw_rect(g, 6u, 42u, 228u, 28u, col);
    char banner[36];
    snprintf(banner, sizeof(banner), "%s  TUN:%+d ACC:%d%%",
             k_page_names[pg], (int)eng->live.p[AP_TUNE], (int)eng->live.p[AP_ACCENT]);
    kmx_gfx_draw_text(g, 12u, 47u, banner, col, AN_TRANSP, 1u);

    uint8_t len = kmx_track_length_steps(&eng->live);
    for (uint8_t s = 0u; s < 32u && s < len; ++s) {
        const kmx_step_t *st = &eng->live.steps[s];
        uint16_t dx = (uint16_t)(12u + s * 6u);
        bool is_play = eng->playing && ((eng->step % 32u) == s);
        uint16_t dc = is_play ? AN_WHT : ((st->r_flags & KMX_RF_ON) ? AN_EMR : AN_GRID);
        kmx_gfx_fill_rect(g, dx, 60u, 4u, 6u, dc);
    }

    const kmx_acid_param_t *map = k_page_map[pg];
    static const int kx[4] = { 62, 178, 62, 178 };
    static const int ky[4] = { 108, 108, 178, 178 };
    for (int k = 0; k < 4; ++k) {
        char vb[12]; fmt_val(&eng->live, map[k], vb, sizeof(vb));
        kmx_gfx_acid_knob(g, kx[k], ky[k], 17, param_pct(&eng->live, map[k]), col,
                          kmx_param_info[map[k]].name, vb);
    }

    draw_fxanim_overlay(ui);
    draw_footer_or_toast(ui, eng);
    draw_rec_frame_if_armed(ui, eng);
}

static void render_slots(kmx_ui_t *ui, const kmx_engine_t *eng)
{
    kmx_gfx_t *g = &ui->gfx;
    kmx_gfx_fill_rect(g, 0u, 0u, KMX_UI_W, KMX_UI_H, AN_BG);
    draw_header(g, eng, ui->slot_mode_load ? "LOAD TAPE" : "SAVE TAPE",
                ui->slot_mode_load ? AN_CYN : AN_EMR, ui->anim_ms);

    static const uint16_t bcols[4] = { AN_EMR, AN_GRN, AN_MAG, AN_CYN };
    for (uint8_t r = 0u; r < 4u; ++r) {
        for (uint8_t c = 0u; c < 8u; ++c) {
            uint8_t s = (uint8_t)(r * 8u + c);
            uint16_t x = (uint16_t)(6u + c * 29u);
            uint16_t y = (uint16_t)(26u + r * 36u);
            bool sel = (ui->slot_cursor == s);
            if (sel && ((ui->anim_ms / 150u) & 1u)) y -= 2u;
            char lb[4]; fmt_slot(lb, s);
            kmx_gfx_acid_cassette(g, x, y, 26u, 30u, lb,
                                  eng->bank.slots[s].used != 0u, sel,
                                  eng->bank.active_slot == s, bcols[r]);
        }
    }
    kmx_gfx_fill_rect(g, 6u, 174u, 228u, 42u, AN_PANEL);
    kmx_gfx_draw_rect(g, 6u, 174u, 228u, 42u, AN_EMR);
    kmx_gfx_draw_text(g, 12u, 182u, "SEL:PICK  SAVE:MODE  OCT+:OK", AN_EMR, AN_TRANSP, 1u);
    kmx_gfx_draw_text(g, 12u, 198u, "PRESERVES [USER] & [GEN] SONGS!", AN_WHT, AN_TRANSP, 1u);
    draw_footer_or_toast(ui, eng);
}

static void render_help(kmx_ui_t *ui, const kmx_engine_t *eng)
{
    kmx_gfx_t *g = &ui->gfx;
    kmx_gfx_fill_rect(g, 0u, 0u, KMX_UI_W, KMX_UI_H, AN_BG);
    char hdr[20]; snprintf(hdr, sizeof(hdr), "HELP %u/3", (unsigned)(ui->help_page + 1u));
    draw_header(g, eng, hdr, AN_CYN, ui->anim_ms);
    kmx_gfx_acid_help_board(g, ui->anim_ms);

    kmx_gfx_fill_rect(g, 6u, 146u, 228u, 70u, AN_PANEL2);
    kmx_gfx_draw_rect(g, 6u, 146u, 228u, 70u, AN_CYN);
    if (ui->help_page == 0u) {
        kmx_gfx_draw_text(g, 10u, 152u, "OCT+:PLAY  OCT-:STOP  PLAY:UNDO", AN_EMR, AN_TRANSP, 1u);
        kmx_gfx_draw_text(g, 10u, 166u, "EDIT HOLD(0.7S): KEYB/REC/ARP!", AN_YEL, AN_TRANSP, 1u);
        kmx_gfx_draw_text(g, 10u, 180u, "USER REC + REC TAP = INSPIRE!", AN_MAG, AN_TRANSP, 1u);
        kmx_gfx_draw_text(g, 10u, 194u, "GLO TAP:RHYTHM  HOLD:NEW CHORDS", AN_CYN, AN_TRANSP, 1u);
    } else if (ui->help_page == 1u) {
        kmx_gfx_draw_text(g, 10u, 152u, "MUTATE CHORDS (WEAK -> STRONG):", AN_MAG, AN_TRANSP, 1u);
        kmx_gfx_draw_text(g, 10u, 164u, " FX(1)  SEL(2)  ENV(3)  LFO(4)", AN_WHT, AN_TRANSP, 1u);
        kmx_gfx_draw_text(g, 10u, 178u, "MUTATE RHYTHM (WEAK -> STRONG):", AN_CYN, AN_TRANSP, 1u);
        kmx_gfx_draw_text(g, 10u, 190u, " HOME(1) SAVE(2) ARP(3) SEQ(4)", AN_WHT, AN_TRANSP, 1u);
    } else {
        kmx_gfx_draw_text(g, 10u, 152u, "LIVE K1..4: CUT/RES/BITE/DECAY", AN_EMR, AN_TRANSP, 1u);
        kmx_gfx_draw_text(g, 10u, 166u, "KEYB K1..4: MODE/RATE/OCT/OVDB", AN_CYN, AN_TRANSP, 1u);
        kmx_gfx_draw_text(g, 10u, 180u, "SAVE HOLD: 32 FLASH SLOTS A1-D8", AN_ORG, AN_TRANSP, 1u);
        kmx_gfx_draw_text(g, 10u, 194u, "SELECT:NEXT PAGE   EDIT:EXIT", AN_DIM, AN_TRANSP, 1u);
    }
    draw_footer_or_toast(ui, eng);
}

static void render_screensaver(kmx_ui_t *ui)
{
    kmx_gfx_t *g = &ui->gfx;
    kmx_gfx_fill_rect(g, 0u, 0u, KMX_UI_W, KMX_UI_H, AN_BG);
    for (int y = 136; y < 240; y += 12) kmx_gfx_fill_rect(g, 0u, (uint16_t)y, KMX_UI_W, 1u, AN_EMR);
    int fx = 120 + (int)(kmx_sin_phase((float)(ui->anim_ms % 3200u) / 3200.0f) * 56.0f);
    int fy = 78  + (int)(kmx_sin_phase((float)(ui->anim_ms % 1900u) / 1900.0f) * 18.0f);
    kmx_gfx_acid_blob(g, fx, fy, 26, 0.65f, 0.35f, 0.2f, 0.0f, 0.0f, 122u, 0.5f, 0.5f, ui->anim_ms);
    kmx_gfx_draw_text(g, 62u, 218u, "KEYMATRIX KEYS", AN_EMR, AN_BG, 1u);
}

void kmx_ui_render(kmx_ui_t *ui, const kmx_engine_t *eng)
{
    if (!ui || !eng || !ui->gfx.fb || !ui->needs_redraw) return;
    ui->needs_redraw = false;
    switch (ui->screen) {
    case KMX_SCR_SPLASH:      render_splash(ui); break;
    case KMX_SCR_PLAY:        render_play(ui, eng); break;
    case KMX_SCR_KEYB:        render_keyb(ui, eng); break;
    case KMX_SCR_PARAMS:      render_params(ui, eng); break;
    case KMX_SCR_SLOTS:       render_slots(ui, eng); break;
    case KMX_SCR_HELP:        render_help(ui, eng); break;
    case KMX_SCR_SCREENSAVER: render_screensaver(ui); break;
    default:                  render_params(ui, eng); break;
    }
}

uint8_t kmx_ui_btn_led(const kmx_ui_t *ui, const kmx_engine_t *eng, uint16_t btn_id)
{
    if (!ui || !eng) return 0u;
    bool blink = ((ui->anim_ms / 180u) & 1u) != 0u;
    switch (btn_id) {
    case KMX_BTN_OCT_PLUS:  return eng->playing ? (((eng->step & 3u) == 0u) ? 3u : 1u) : 0u;
    case KMX_BTN_OCT_MINUS: return eng->playing ? 0u : 2u;
    case KMX_BTN_FX:  return 1u;
    case KMX_BTN_SEL: return 1u;
    case KMX_BTN_ENV: return 2u;
    case KMX_BTN_LFO: return 3u;
    case KMX_BTN_HOME: return 1u;
    case KMX_BTN_SAVE: return (ui->save_led_ms > 0u) ? (blink ? 3u : 0u) : 1u;
    case KMX_BTN_ARP:  return 2u;
    case KMX_BTN_SEQ:  return 3u;
    case KMX_BTN_EDIT: return (eng->kbd_mode == KMX_KBD_PLAY) ? (blink ? 3u : 2u) : ((ui->screen == KMX_SCR_HELP) ? 3u : 1u);
    case KMX_BTN_PLAY: return (eng->undo_count > 0u) ? 2u : 0u;
    case KMX_BTN_GLO:  return 2u;
    case KMX_BTN_REC:  return eng->rec_arm ? (blink ? 3u : 1u) : 2u;
    default: return 0u;
    }
}

uint8_t kmx_ui_key_led(const kmx_ui_t *ui, const kmx_engine_t *eng, uint16_t key_id)
{
    if (!ui || !eng || key_id >= 27u) return 0u;
    if (eng->key_mask & (1u << key_id)) return 3u;
    if (eng->playing && eng->gate_open && eng->voice.active_cnt > 0u) {
        for (uint8_t c = 0u; c < eng->voice.active_cnt; ++c) {
            int note = (int)eng->voice.active_midi[c] + (int)eng->live.p[AP_TUNE];
            int pc = ((note % 12) + 12) % 12;
            if (key_id == (uint16_t)(7 + pc)) return (c == 0u) ? 3u : 2u;
        }
    }
    return 0u;
}
