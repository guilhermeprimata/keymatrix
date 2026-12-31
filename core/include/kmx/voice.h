/* KEYMATRIX v1.0.0 - 4-Voice Polyphonic Chord/Stab/DX7-EP Engine & 12-Style Generator */
#ifndef KMX_VOICE_H
#define KMX_VOICE_H

#include "kmx/dsp.h"

#define KMX_SCOPE_LEN 128u

typedef struct {
    float    ph_c, ph_m, ph_s;
    float    env, t_env, f_env;
    float    hz, vel;
    uint8_t  stage;
    uint8_t  midi;
    uint16_t delay_samp;
} kmx_poly_v_t;

typedef struct {
    float        sr, inv_sr;
    uint8_t      speaker_mode;
    uint32_t     rng;
    kmx_poly_v_t v[KMX_POLY_VOICES];
    uint8_t      rr_idx;
    float        trem_ph;

    kmx_svf_t    svf_l1, svf_r1, svf_l2, svf_r2;

    float        sm_cut, sm_res, sm_envm, sm_dec, sm_acc, sm_tune;
    uint32_t     ctrl_left;

    uint8_t      active_midi[KMX_POLY_VOICES];
    uint8_t      active_cnt;
    float        ui_cutoff_norm;
    float        ui_reso_norm;
    float        ui_accent_flash;
    float        ui_slide_amt;
    float        peak;
    int8_t       scope[KMX_SCOPE_LEN];
    uint32_t     scope_w, scope_div;
} kmx_303_t;

void kmx_303_init(kmx_303_t *v, float sr);
void kmx_303_set_speaker(kmx_303_t *v, uint8_t mode);
void kmx_303_note_on(kmx_303_t *v, uint8_t midi_note, bool accent, bool slide);
void kmx_keys_chord_on(kmx_303_t *v, const kmx_track_t *trk, uint8_t root_midi,
                       uint8_t voicing, bool accent, bool strum);
void kmx_keys_live_note(kmx_303_t *v, uint8_t midi_note, bool pressed, bool accent);
void kmx_303_note_off(kmx_303_t *v);
void kmx_303_all_off(kmx_303_t *v);
void kmx_303_render(kmx_303_t *v, const kmx_track_t *trk, float *out_mono, uint32_t n);
void kmx_keys_render_stereo(kmx_303_t *v, const kmx_track_t *trk, float *out_l, float *out_r, uint32_t n);

uint8_t     kmx_track_length_steps(const kmx_track_t *t);
uint8_t     kmx_step_to_midi(const kmx_track_t *t, const kmx_step_t *st);
const char *kmx_scale_name(uint8_t style_or_scale);
const char *kmx_style_name(uint8_t style);
void        kmx_track_init_default(kmx_track_t *t, uint32_t *rng);

void kmx_gen_randomize_params(kmx_track_t *t, uint32_t *rng);
void kmx_gen_full(kmx_track_t *t, uint32_t *rng);
void kmx_gen_rhythm(kmx_track_t *t, uint32_t *rng);
void kmx_gen_melody(kmx_track_t *t, uint32_t *rng);
void kmx_gen_inspire(kmx_track_t *t, const kmx_track_t *user_src, uint32_t *rng);
void kmx_alter_melody(kmx_track_t *t, uint8_t level_1_4, uint32_t *rng);
void kmx_alter_rhythm(kmx_track_t *t, uint8_t level_1_4, uint32_t *rng);

#endif
