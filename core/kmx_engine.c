/* KEYMATRIX v1.0.0 - Top-level Audio Engine with Live/Step/Arp Recording, User Protection & INSPIRE */
#include "kmx/engine.h"
#include <string.h>

#define KMX_NONE_U32 0xFFFFFFFFu

static void midi_tx_push(kmx_engine_t *eng, uint8_t b)
{
    uint8_t next = (uint8_t)((eng->midi_tx_w + 1u) & 31u);
    if (next != eng->midi_tx_r) {
        eng->midi_tx_buf[eng->midi_tx_w] = b;
        eng->midi_tx_w = next;
    }
}

void kmx_engine_push_undo(kmx_engine_t *eng)
{
    if (!eng) return;
    eng->undo_ring[eng->undo_head] = eng->live;
    eng->undo_head = (uint8_t)((eng->undo_head + 1u) % KMX_UNDO_MAX);
    if (eng->undo_count < KMX_UNDO_MAX) eng->undo_count++;
}

bool kmx_engine_pop_undo(kmx_engine_t *eng)
{
    if (!eng || eng->undo_count == 0u) return false;
    eng->undo_head = (uint8_t)((eng->undo_head + KMX_UNDO_MAX - 1u) % KMX_UNDO_MAX);
    eng->undo_count--;
    eng->live = eng->undo_ring[eng->undo_head];
    uint8_t len = kmx_track_length_steps(&eng->live);
    if (eng->step >= len) eng->step = 0u;
    kmx_engine_sync_hardware(eng);
    eng->dirty_gen++;
    return true;
}

uint32_t kmx_engine_step_len_for(const kmx_engine_t *eng, uint8_t s)
{
    float bpm  = (float)kmx_clampi(eng->live.p[AP_BPM], 70, 165);
    float base = (float)eng->sr * 60.0f / (bpm * 4.0f);
    float sw   = (float)kmx_clampi(eng->live.p[AP_SWING], 50, 75) * 0.01f;
    float len  = (s & 1u) ? base * 2.0f * (1.0f - sw) : base * 2.0f * sw;
    return (len < 16.0f) ? 16u : (uint32_t)len;
}

void kmx_engine_sync_hardware(kmx_engine_t *eng)
{
    if (!eng) return;
    kmx_303_set_speaker(&eng->voice, eng->bank.speaker_mode);
    kmx_fx_set_speaker(&eng->fx, eng->bank.speaker_mode);
    kmx_fx_set_tempo(&eng->fx, (float)kmx_clampi(eng->live.p[AP_BPM], 70, 165));
}

void kmx_engine_init(kmx_engine_t *eng, uint32_t sample_rate)
{
    if (!eng) return;
    memset(eng, 0, sizeof(*eng));
    kmx_dsp_tables_init();
    eng->sr = (sample_rate >= 8000u && sample_rate <= 96000u) ? sample_rate : 44118u;
    eng->rng = 0x4B4D5855u;
    eng->gate_off_at = KMX_NONE_U32;
    eng->chop_white = 255u;
    eng->chop_black = 255u;
    eng->arp_rate = 1u; /* 1/16 default */
    eng->arp_dir  = 1;

    kmx_spsc_init(&eng->cmd_q);
    eng->bank.magic = KMX_MAGIC;
    eng->bank.speaker_mode = 0u;
    eng->bank.midi_ch = 0u;
    kmx_track_init_default(&eng->live, &eng->rng);

    float sr = (float)eng->sr;
    kmx_303_init(&eng->voice, sr);
    kmx_fx_init(&eng->fx, sr);
    kmx_chop_init(&eng->chop, sr);
    eng->step_len = kmx_engine_step_len_for(eng, 0u);
    kmx_engine_sync_hardware(eng);
}

void kmx_engine_save_to_slot(kmx_engine_t *eng, uint8_t slot)
{
    if (!eng) return;
    slot %= KMX_SLOTS;
    eng->bank.slots[slot] = eng->live;
    eng->bank.slots[slot].used = 1u;
    eng->bank.active_slot = slot;
    eng->dirty_gen++;
}

void kmx_engine_load_from_slot(kmx_engine_t *eng, uint8_t slot)
{
    if (!eng) return;
    slot %= KMX_SLOTS;
    if (eng->bank.slots[slot].used) {
        kmx_engine_push_undo(eng);
        eng->live = eng->bank.slots[slot];
        eng->bank.active_slot = slot;
        if (eng->live.reserved == KMX_ORIGIN_USER) {
            eng->user_seed = eng->live;
            eng->has_user_seed = true;
        }
        uint8_t len = kmx_track_length_steps(&eng->live);
        if (eng->step >= len) eng->step = 0u;
        kmx_engine_sync_hardware(eng);
        eng->dirty_gen++;
    }
}

static void record_note_at_step(kmx_engine_t *eng, uint8_t step_idx, uint8_t midi, bool accent)
{
    if (!eng) return;
    uint8_t len = kmx_track_length_steps(&eng->live);
    step_idx %= len;
    if (eng->live.reserved != KMX_ORIGIN_USER) {
        kmx_engine_push_undo(eng);
        if (eng->rec_replace) {
            for (uint8_t s = 0u; s < KMX_STEPS; ++s) eng->live.steps[s].r_flags = 0u;
        }
    }
    kmx_step_t *st = &eng->live.steps[step_idx];
    uint8_t vc = (uint8_t)kmx_clampi(eng->live.p[AP_RANGE], 0, 5);
    st->r_flags = (uint8_t)(KMX_RF_ON | (accent ? KMX_RF_ACCENT : 0u));
    st->gate    = 75u;
    st->oct     = (int8_t)kmx_clampi((int)midi, 36, 92);
    st->degree  = 0;
    st->m_flags = (uint8_t)(KMX_MF_RAW_MIDI | ((vc & 7u) << KMX_MF_VOICING_SH));
    eng->live.reserved = KMX_ORIGIN_USER;
    eng->user_seed     = eng->live;
    eng->has_user_seed = true;
    eng->dirty_gen++;
}

static void handle_live_key(kmx_engine_t *eng, uint8_t key_id, bool pressed)
{
    if (!eng || key_id >= 27u) return;
    int midi_i = 53 + (int)key_id + (int)eng->rec_oct * 12; /* Key 0 = F3 (53) .. Key 26 = G5 (79) */
    uint8_t midi = (uint8_t)kmx_clampi(midi_i, 36, 92);

    if (pressed) {
        eng->cur_midi = midi;
        if (eng->play_mode == KMX_PMODE_LIVE) {
            uint8_t vc = (uint8_t)kmx_clampi(eng->live.p[AP_RANGE], 0, 5);
            if (vc == 0u) kmx_keys_live_note(&eng->voice, midi, true, false);
            else          kmx_keys_chord_on(&eng->voice, &eng->live, midi, vc, false, false);
            if (eng->rec_arm && eng->playing) {
                uint8_t target_s = eng->step;
                /* Quantize to nearest 16th step if past midpoint */
                if (eng->sample_in_step > eng->step_len / 2u) {
                    target_s = (uint8_t)((target_s + 1u) % kmx_track_length_steps(&eng->live));
                }
                record_note_at_step(eng, target_s, midi, false);
            }
        } else if (eng->play_mode == KMX_PMODE_STEP) {
            uint8_t vc = (uint8_t)kmx_clampi(eng->live.p[AP_RANGE], 0, 5);
            if (vc == 0u) kmx_keys_live_note(&eng->voice, midi, true, false);
            else          kmx_keys_chord_on(&eng->voice, &eng->live, midi, vc, false, false);
            record_note_at_step(eng, eng->step_cursor, midi, false);
            eng->step_cursor = (uint8_t)((eng->step_cursor + 1u) % kmx_track_length_steps(&eng->live));
        } else {
            /* Arpeggiator modes: live audition on first key press */
            if ((eng->key_mask & ~(1u << key_id)) == 0u) {
                eng->arp_sample_acc = 0u;
                eng->arp_idx = 0u;
                eng->arp_dir = 1;
            }
        }
    } else {
        if (eng->play_mode == KMX_PMODE_LIVE || eng->play_mode == KMX_PMODE_STEP) {
            kmx_keys_live_note(&eng->voice, midi, false, false);
        }
    }
}

static void tick_arpeggiator(kmx_engine_t *eng, uint32_t sub)
{
    if (eng->kbd_mode != KMX_KBD_PLAY || eng->play_mode < KMX_PMODE_ARP_UP) return;
    if (eng->key_mask == 0u) return;

    uint8_t notes[27];
    uint8_t ncnt = 0u;
    for (uint8_t k = 0u; k < 27u; ++k) {
        if (eng->key_mask & (1u << k)) notes[ncnt++] = k;
    }
    if (ncnt == 0u) return;

    static const float k_div[4] = { 2.0f, 4.0f, 6.0f, 8.0f }; /* 1/8, 1/16, 1/16T, 1/32 */
    float bpm = (float)kmx_clampi(eng->live.p[AP_BPM], 70, 165);
    uint32_t period = (uint32_t)((float)eng->sr * 60.0f / (bpm * k_div[eng->arp_rate & 3u]));
    if (period < 512u) period = 512u;

    if (eng->arp_sample_acc == 0u) {
        uint8_t pick = 0u;
        if (eng->play_mode == KMX_PMODE_ARP_UP) {
            pick = eng->arp_idx % ncnt;
            eng->arp_idx = (uint8_t)((eng->arp_idx + 1u) % ncnt);
        } else if (eng->play_mode == KMX_PMODE_ARP_DN) {
            pick = (uint8_t)((ncnt - 1u) - (eng->arp_idx % ncnt));
            eng->arp_idx = (uint8_t)((eng->arp_idx + 1u) % ncnt);
        } else if (eng->play_mode == KMX_PMODE_ARP_UD) {
            if (eng->arp_idx >= ncnt) eng->arp_idx = (uint8_t)(ncnt - 1u);
            pick = eng->arp_idx;
            if (ncnt > 1u) {
                int nxt = (int)eng->arp_idx + (int)eng->arp_dir;
                if (nxt >= (int)ncnt) { nxt = (int)ncnt - 2; eng->arp_dir = -1; }
                else if (nxt < 0)     { nxt = 1;             eng->arp_dir =  1; }
                eng->arp_idx = (uint8_t)kmx_clampi(nxt, 0, (int)ncnt - 1);
            }
        } else {
            pick = (uint8_t)kmx_rng_range(&eng->rng, ncnt);
        }

        uint8_t midi = (uint8_t)kmx_clampi(53 + (int)notes[pick] + (int)eng->rec_oct * 12, 36, 92);
        eng->cur_midi = midi;
        kmx_keys_live_note(&eng->voice, midi, true, (pick == 0u));
        if (eng->rec_arm && eng->playing) {
            record_note_at_step(eng, eng->step, midi, (pick == 0u));
        }
    }
    eng->arp_sample_acc += sub;
    if (eng->arp_sample_acc >= period) eng->arp_sample_acc = 0u;
}

static void apply_track_op(kmx_engine_t *eng, uint8_t op, uint8_t arg, uint32_t seed)
{
    uint32_t rng = seed ? seed : (eng->rng ^ 0x4B4D1234u);
    kmx_engine_push_undo(eng);
    switch (op) {
    case KMX_OP_GEN_FULL_PARAMS: kmx_gen_full(&eng->live, &rng); break;
    case KMX_OP_GEN_FULL_RAND:   kmx_gen_randomize_params(&eng->live, &rng); kmx_gen_full(&eng->live, &rng); break;
    case KMX_OP_GEN_RHYTHM:      kmx_gen_rhythm(&eng->live, &rng); break;
    case KMX_OP_GEN_MELODY:      kmx_gen_melody(&eng->live, &rng); break;
    case KMX_OP_GEN_INSPIRE: {
        const kmx_track_t *src = eng->has_user_seed ? &eng->user_seed : &eng->live;
        kmx_gen_inspire(&eng->live, src, &rng);
        break;
    }
    case KMX_OP_ALT_MELODY:      kmx_alter_melody(&eng->live, arg, &rng); break;
    case KMX_OP_ALT_RHYTHM:      kmx_alter_rhythm(&eng->live, arg, &rng); break;
    case KMX_OP_LOAD_SLOT:       kmx_engine_load_from_slot(eng, arg); break;
    default: break;
    }
    eng->rng = rng;
    kmx_engine_sync_hardware(eng);
    eng->dirty_gen++;
}

static void seq_start(kmx_engine_t *eng)
{
    eng->step = 0u;
    eng->sample_in_step = 0u;
    eng->fired = false;
    eng->gate_open = false;
    eng->gate_off_at = KMX_NONE_U32;
    eng->step_len = kmx_engine_step_len_for(eng, 0u);
    eng->playing = true;
}

static void seq_stop(kmx_engine_t *eng)
{
    if (eng->gate_open) kmx_303_note_off(&eng->voice);
    eng->gate_open = false;
    eng->playing = false;
    eng->gate_off_at = KMX_NONE_U32;
    eng->pending_op = KMX_OP_NONE;
}

static void fire_step(kmx_engine_t *eng)
{
    const uint8_t len = kmx_track_length_steps(&eng->live);
    const kmx_step_t *st = &eng->live.steps[eng->step];
    eng->step_len = kmx_engine_step_len_for(eng, eng->step);

    if (!(st->r_flags & KMX_RF_ON)) {
        if (eng->gate_open) {
            kmx_303_note_off(&eng->voice);
            eng->gate_open = false;
        }
        eng->gate_off_at = KMX_NONE_U32;
        return;
    }

    uint8_t midi = kmx_step_to_midi(&eng->live, st);
    eng->cur_midi = midi;
    bool acc   = (st->r_flags & KMX_RF_ACCENT) != 0u;
    bool strum = (st->m_flags & KMX_MF_SLIDE) != 0u;
    uint8_t vc = (uint8_t)((st->m_flags >> KMX_MF_VOICING_SH) & 7u);

    if (!(st->r_flags & KMX_RF_TIE) || !eng->gate_open) {
        kmx_keys_chord_on(&eng->voice, &eng->live, midi, vc, acc, strum);
    }
    eng->gate_open = true;

    uint8_t nxt = (uint8_t)((eng->step + 1u) % len);
    bool hold = (eng->live.steps[nxt].r_flags & KMX_RF_ON) &&
                (eng->live.steps[nxt].r_flags & KMX_RF_TIE) && len > 1u;
    if (hold || st->gate >= 100u) {
        eng->gate_off_at = KMX_NONE_U32;
    } else {
        uint32_t g = (eng->step_len * (uint32_t)kmx_clampi(st->gate, 20, 99)) / 100u;
        if (g < 8u) g = 8u;
        eng->gate_off_at = g;
    }
}

static void handle_midi_byte(kmx_engine_t *eng, uint8_t b)
{
    if (b >= 0xF8u) {
        if (b == 0xFAu) seq_start(eng);
        else if (b == 0xFCu) seq_stop(eng);
        else if (b == 0xFBu) eng->playing = true;
        return;
    }
    if (b & 0x80u) {
        if (b >= 0xF0u) { eng->midi_status = 0u; eng->midi_need = 0u; return; }
        eng->midi_status = b;
        uint8_t hi = (uint8_t)(b & 0xF0u);
        eng->midi_need = (hi == 0xC0u || hi == 0xD0u) ? 1u : 2u;
        return;
    }
    if (eng->midi_status == 0u || eng->midi_need == 0u) return;
    if (eng->midi_need == 2u) { eng->midi_d0 = b; eng->midi_need = 1u; return; }

    uint8_t ch = (uint8_t)(eng->midi_status & 0x0Fu);
    uint8_t hi = (uint8_t)(eng->midi_status & 0xF0u);
    eng->midi_need = (hi == 0xC0u || hi == 0xD0u) ? 1u : 2u;
    if (ch != eng->bank.midi_ch) return;

    if (hi == 0x90u && b > 0u) {
        kmx_keys_live_note(&eng->voice, eng->midi_d0, true, b > 100u);
        if (eng->rec_arm && eng->playing) record_note_at_step(eng, eng->step, eng->midi_d0, b > 100u);
    } else if (hi == 0x80u || (hi == 0x90u && b == 0u)) {
        kmx_keys_live_note(&eng->voice, eng->midi_d0, false, false);
    } else if (hi == 0xB0u) {
        uint8_t cc = eng->midi_d0;
        int16_t val = (int16_t)((b * 100u) / 127u);
        if (cc == 74u)      eng->live.p[AP_CUTOFF] = val;
        else if (cc == 71u) eng->live.p[AP_RESO]   = val;
        else if (cc == 73u) eng->live.p[AP_ENVMOD] = val;
        else if (cc == 72u) eng->live.p[AP_DECAY]  = val;
    }
}

static void queue_or_apply(kmx_engine_t *eng, uint8_t op, uint8_t arg, uint32_t seed)
{
    if (eng->playing) {
        eng->pending_op   = op;
        eng->pending_arg  = arg;
        eng->pending_seed = seed;
    } else {
        apply_track_op(eng, op, arg, seed);
    }
}

static void drain_commands(kmx_engine_t *eng)
{
    kmx_msg_t msg;
    while (kmx_spsc_pop(&eng->cmd_q, &msg)) {
        switch (msg.type) {
        case KMX_CMD_PLAY:
            if (!eng->playing) { seq_start(eng); midi_tx_push(eng, 0xFAu); }
            break;
        case KMX_CMD_STOP:
            if (eng->playing) { seq_stop(eng); midi_tx_push(eng, 0xFCu); }
            break;
        case KMX_CMD_GEN_FULL:
            queue_or_apply(eng, msg.a ? KMX_OP_GEN_FULL_RAND : KMX_OP_GEN_FULL_PARAMS, 0u, (uint32_t)msg.i32);
            break;
        case KMX_CMD_GEN_RHYTHM:
            queue_or_apply(eng, KMX_OP_GEN_RHYTHM, 0u, (uint32_t)msg.i32);
            break;
        case KMX_CMD_GEN_MELODY:
            queue_or_apply(eng, KMX_OP_GEN_MELODY, 0u, (uint32_t)msg.i32);
            break;
        case KMX_CMD_GEN_INSPIRE:
            queue_or_apply(eng, KMX_OP_GEN_INSPIRE, 0u, (uint32_t)msg.i32);
            break;
        case KMX_CMD_ALTER_MELODY:
            queue_or_apply(eng, KMX_OP_ALT_MELODY, msg.a, (uint32_t)msg.i32);
            break;
        case KMX_CMD_ALTER_RHYTHM:
            queue_or_apply(eng, KMX_OP_ALT_RHYTHM, msg.a, (uint32_t)msg.i32);
            break;
        case KMX_CMD_UNDO:
            (void)kmx_engine_pop_undo(eng);
            break;
        case KMX_CMD_LOAD_SLOT:
            queue_or_apply(eng, KMX_OP_LOAD_SLOT, msg.a, 0u);
            break;
        case KMX_CMD_CHOP_KEYS:
            eng->key_mask   = (uint32_t)msg.i32;
            eng->chop_white = msg.a;
            eng->chop_black = msg.b;
            kmx_chop_set_keys(&eng->chop, eng->key_mask, eng->chop_white, eng->chop_black);
            break;
        case KMX_CMD_LIVE_KEY:
            handle_live_key(eng, msg.a, msg.b != 0u);
            break;
        case KMX_CMD_CLEAR_USER:
            kmx_engine_push_undo(eng);
            for (uint8_t s = 0u; s < KMX_STEPS; ++s) eng->live.steps[s].r_flags = 0u;
            eng->live.reserved = KMX_ORIGIN_USER;
            eng->user_seed     = eng->live;
            eng->has_user_seed = true;
            eng->step_cursor   = 0u;
            eng->dirty_gen++;
            break;
        case KMX_CMD_MIDI_BYTE:
            handle_midi_byte(eng, msg.a);
            break;
        case KMX_CMD_SET_SPEAKER:
            eng->bank.speaker_mode = msg.a ? 1u : 0u;
            kmx_engine_sync_hardware(eng);
            break;
        case KMX_CMD_PANIC:
            seq_stop(eng);
            kmx_303_all_off(&eng->voice);
            kmx_fx_reset(&eng->fx);
            kmx_chop_set_keys(&eng->chop, 0u, 255u, 255u);
            break;
        default: break;
        }
    }
}

void kmx_engine_process(kmx_engine_t *eng, float *out_lr, uint32_t frames)
{
    if (!eng || !out_lr || frames == 0u) return;
    drain_commands(eng);

    float bpm = (float)kmx_clampi(eng->live.p[AP_BPM], 70, 165);
    kmx_fx_set_tempo(&eng->fx, bpm);

    uint32_t done = 0u;
    while (done < frames) {
        uint32_t sub = frames - done;
        if (sub > KMX_MAX_BLOCK) sub = KMX_MAX_BLOCK;

        tick_arpeggiator(eng, sub);

        if (eng->playing) {
            if (!eng->fired && eng->sample_in_step == 0u) {
                fire_step(eng);
                eng->fired = true;
            }
            if (eng->gate_off_at != KMX_NONE_U32 && eng->sample_in_step >= eng->gate_off_at) {
                if (eng->gate_open) { kmx_303_note_off(&eng->voice); eng->gate_open = false; }
                eng->gate_off_at = KMX_NONE_U32;
            }
            uint32_t dist = (eng->step_len > eng->sample_in_step) ? (eng->step_len - eng->sample_in_step) : 1u;
            if (eng->gate_off_at != KMX_NONE_U32 && eng->gate_off_at > eng->sample_in_step) {
                uint32_t gd = eng->gate_off_at - eng->sample_in_step;
                if (gd < dist) dist = gd;
            }
            if (dist < sub) sub = dist ? dist : 1u;
        }

        kmx_keys_render_stereo(&eng->voice, &eng->live, eng->buf_l, eng->buf_r, sub);
        kmx_fx_pre_chop(&eng->fx, &eng->live, NULL, eng->buf_l, eng->buf_r, sub);
        kmx_chop_process(&eng->chop, eng->buf_l, eng->buf_r, sub, bpm);
        kmx_fx_post_chop(&eng->fx, &eng->live, eng->buf_l, eng->buf_r, &out_lr[done * 2u], sub);

        if (eng->playing) {
            eng->sample_in_step += sub;
            if (eng->sample_in_step >= eng->step_len) {
                eng->sample_in_step = 0u;
                eng->fired = false;
                eng->step++;
                uint8_t len = kmx_track_length_steps(&eng->live);
                bool bar_boundary = ((eng->step % 16u) == 0u) || (eng->step >= len);
                if (eng->step >= len) {
                    eng->step = 0u;
                    eng->wraps++;
                }
                if (bar_boundary && eng->pending_op != KMX_OP_NONE) {
                    uint8_t op = eng->pending_op, arg = eng->pending_arg;
                    uint32_t seed = eng->pending_seed;
                    eng->pending_op = KMX_OP_NONE;
                    apply_track_op(eng, op, arg, seed);
                }
                eng->step_len = kmx_engine_step_len_for(eng, eng->step);
            }
        }
        done += sub;
    }
}

bool kmx_engine_post_play(kmx_engine_t *eng, bool start)
{
    if (!eng) return false;
    kmx_msg_t m = { .type = (uint8_t)(start ? KMX_CMD_PLAY : KMX_CMD_STOP) };
    return kmx_spsc_push(&eng->cmd_q, &m);
}
bool kmx_engine_post_gen(kmx_engine_t *eng, uint8_t cmd_type, uint8_t arg, uint32_t seed)
{
    if (!eng) return false;
    kmx_msg_t m = { .type = cmd_type, .a = arg, .i32 = (int32_t)seed };
    return kmx_spsc_push(&eng->cmd_q, &m);
}
bool kmx_engine_post_undo(kmx_engine_t *eng)
{
    if (!eng) return false;
    kmx_msg_t m = { .type = KMX_CMD_UNDO };
    return kmx_spsc_push(&eng->cmd_q, &m);
}
bool kmx_engine_post_chop_keys(kmx_engine_t *eng, uint32_t key_mask, uint8_t white_idx, uint8_t black_idx)
{
    if (!eng) return false;
    kmx_msg_t m = { .type = KMX_CMD_CHOP_KEYS, .a = white_idx, .b = black_idx, .i32 = (int32_t)key_mask };
    return kmx_spsc_push(&eng->cmd_q, &m);
}
bool kmx_engine_post_live_key(kmx_engine_t *eng, uint8_t key_id, bool pressed)
{
    if (!eng) return false;
    kmx_msg_t m = { .type = KMX_CMD_LIVE_KEY, .a = key_id, .b = pressed ? 1u : 0u };
    return kmx_spsc_push(&eng->cmd_q, &m);
}
bool kmx_engine_post_clear_user(kmx_engine_t *eng)
{
    if (!eng) return false;
    kmx_msg_t m = { .type = KMX_CMD_CLEAR_USER };
    return kmx_spsc_push(&eng->cmd_q, &m);
}
bool kmx_engine_post_load_slot(kmx_engine_t *eng, uint8_t slot)
{
    if (!eng) return false;
    kmx_msg_t m = { .type = KMX_CMD_LOAD_SLOT, .a = slot };
    return kmx_spsc_push(&eng->cmd_q, &m);
}
bool kmx_engine_post_midi_byte(kmx_engine_t *eng, uint8_t byte)
{
    if (!eng) return false;
    kmx_msg_t m = { .type = KMX_CMD_MIDI_BYTE, .a = byte };
    return kmx_spsc_push(&eng->cmd_q, &m);
}
bool kmx_engine_post_panic(kmx_engine_t *eng)
{
    if (!eng) return false;
    kmx_msg_t m = { .type = KMX_CMD_PANIC };
    return kmx_spsc_push(&eng->cmd_q, &m);
}
bool kmx_engine_post_speaker(kmx_engine_t *eng, uint8_t mode)
{
    if (!eng) return false;
    kmx_msg_t m = { .type = KMX_CMD_SET_SPEAKER, .a = mode };
    return kmx_spsc_push(&eng->cmd_q, &m);
}
size_t kmx_engine_pop_midi_tx(kmx_engine_t *eng, uint8_t *dst, size_t max_len)
{
    if (!eng || !dst || max_len == 0u) return 0u;
    size_t n = 0u;
    while (n < max_len && eng->midi_tx_r != eng->midi_tx_w) {
        dst[n++] = eng->midi_tx_buf[eng->midi_tx_r];
        eng->midi_tx_r = (uint8_t)((eng->midi_tx_r + 1u) & 31u);
    }
    return n;
}
