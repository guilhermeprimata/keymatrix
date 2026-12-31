/* KEYMATRIX v1.0.0 - Top-level Polyphonic Chord/Stab Engine + Live/Step/Arp Recording & INSPIRE */
#ifndef KMX_ENGINE_H
#define KMX_ENGINE_H

#include "kmx/types.h"
#include "kmx/spsc.h"
#include "kmx/voice.h"
#include "kmx/fx.h"
#include "kmx/chop.h"

typedef enum {
    KMX_CMD_NONE = 0,
    KMX_CMD_PLAY,
    KMX_CMD_STOP,
    KMX_CMD_GEN_FULL,
    KMX_CMD_GEN_RHYTHM,
    KMX_CMD_GEN_MELODY,
    KMX_CMD_GEN_INSPIRE,
    KMX_CMD_ALTER_MELODY,
    KMX_CMD_ALTER_RHYTHM,
    KMX_CMD_UNDO,
    KMX_CMD_CHOP_KEYS,
    KMX_CMD_LIVE_KEY,
    KMX_CMD_CLEAR_USER,
    KMX_CMD_LOAD_SLOT,
    KMX_CMD_MIDI_BYTE,
    KMX_CMD_PANIC,
    KMX_CMD_SET_SPEAKER
} kmx_cmd_type_t;

typedef enum {
    KMX_OP_NONE = 0,
    KMX_OP_GEN_FULL_PARAMS,
    KMX_OP_GEN_FULL_RAND,
    KMX_OP_GEN_RHYTHM,
    KMX_OP_GEN_MELODY,
    KMX_OP_GEN_INSPIRE,
    KMX_OP_ALT_MELODY,
    KMX_OP_ALT_RHYTHM,
    KMX_OP_LOAD_SLOT
} kmx_pending_op_t;

typedef struct {
    uint32_t     sr;
    uint32_t     rng;
    uint32_t     dirty_gen;
    bool         flash_ok;
    uint32_t     flash_saves;

    kmx_track_t  live;
    kmx_track_t  user_seed;         /* Protected pristine copy of user's last recorded idea! */
    bool         has_user_seed;
    kmx_save_t   bank;

    kmx_track_t  undo_ring[KMX_UNDO_MAX];
    uint8_t      undo_head;
    uint8_t      undo_count;

    bool         playing;
    uint8_t      step;
    uint32_t     sample_in_step;
    uint32_t     step_len;
    uint32_t     gate_off_at;
    bool         fired;
    bool         gate_open;
    uint8_t      cur_midi;
    uint32_t     wraps;

    /* Live Play / Step-Seq / Arpeggiator / Recording state */
    uint8_t      kbd_mode;          /* KMX_KBD_CHOP (0) or KMX_KBD_PLAY (1) */
    uint8_t      play_mode;         /* kmx_play_mode_t: LIVE, STEP, ARP_UP..ARP_RND */
    uint8_t      arp_rate;          /* 0=1/8, 1=1/16, 2=1/16T, 3=1/32 */
    int8_t       rec_oct;           /* -2..+2 octave shift for 27-key keyboard */
    bool         rec_arm;           /* Live loop recording armed (red screen frame!) */
    bool         rec_replace;       /* false=Overdub, true=Replace step on write */
    uint8_t      step_cursor;       /* Step-sequencer write cursor (0..len-1) */
    uint32_t     arp_sample_acc;
    uint8_t      arp_idx;
    int8_t       arp_dir;

    uint8_t      pending_op;
    uint8_t      pending_arg;
    uint32_t     pending_seed;

    kmx_303_t    voice;
    kmx_fx_t     fx;
    kmx_chop_t   chop;
    kmx_spsc_t   cmd_q;

    uint32_t     key_mask;
    uint8_t      chop_white;
    uint8_t      chop_black;

    uint8_t      midi_status;
    uint8_t      midi_d0;
    uint8_t      midi_need;
    uint8_t      midi_tx_buf[32];
    uint8_t      midi_tx_r;
    uint8_t      midi_tx_w;

    float        mono_buf[KMX_MAX_BLOCK];
    float        buf_l[KMX_MAX_BLOCK];
    float        buf_r[KMX_MAX_BLOCK];
} kmx_engine_t;

void     kmx_engine_init(kmx_engine_t *eng, uint32_t sample_rate);
void     kmx_engine_sync_hardware(kmx_engine_t *eng);
void     kmx_engine_process(kmx_engine_t *eng, float *out_lr, uint32_t frames);

bool     kmx_engine_post_play(kmx_engine_t *eng, bool start);
bool     kmx_engine_post_gen(kmx_engine_t *eng, uint8_t cmd_type, uint8_t arg, uint32_t seed);
bool     kmx_engine_post_undo(kmx_engine_t *eng);
bool     kmx_engine_post_chop_keys(kmx_engine_t *eng, uint32_t key_mask, uint8_t white_idx, uint8_t black_idx);
bool     kmx_engine_post_live_key(kmx_engine_t *eng, uint8_t key_id, bool pressed);
bool     kmx_engine_post_clear_user(kmx_engine_t *eng);
bool     kmx_engine_post_load_slot(kmx_engine_t *eng, uint8_t slot);
bool     kmx_engine_post_midi_byte(kmx_engine_t *eng, uint8_t byte);
bool     kmx_engine_post_panic(kmx_engine_t *eng);
bool     kmx_engine_post_speaker(kmx_engine_t *eng, uint8_t mode);
size_t   kmx_engine_pop_midi_tx(kmx_engine_t *eng, uint8_t *dst, size_t max_len);

void     kmx_engine_push_undo(kmx_engine_t *eng);
bool     kmx_engine_pop_undo(kmx_engine_t *eng);
void     kmx_engine_save_to_slot(kmx_engine_t *eng, uint8_t slot);
void     kmx_engine_load_from_slot(kmx_engine_t *eng, uint8_t slot);
uint32_t kmx_engine_step_len_for(const kmx_engine_t *eng, uint8_t s);

#endif
