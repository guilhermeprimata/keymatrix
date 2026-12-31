/* KEYMATRIX v1.0.0 - 4-Voice Polyphonic Keyboard, DX7 Rhodes, 90s House Piano, Dub Stab & Clavinet Engine */
#include "kmx/voice.h"
#include <string.h>

float kmx_sin_tab[256];

void kmx_dsp_tables_init(void)
{
    static bool done = false;
    if (done) return;
    done = true;
    const float k2pi = 6.283185307f;
    for (uint32_t i = 0u; i < 256u; ++i) {
        float a = (float)i * (1.0f / 256.0f) * k2pi;
        float s = 1.0f;
        if (a > 3.14159265f) { a -= 3.14159265f; s = -1.0f; }
        if (a > 1.57079633f) { a = 3.14159265f - a; }
        float a2 = a * a;
        kmx_sin_tab[i] = s * a * (1.0f - a2 * (0.16666667f - a2 * (0.00833333f - a2 * 0.00019841f)));
    }
}

static const int8_t k_voicings[8][KMX_POLY_VOICES] = {
    { 0, 127, 127, 127 }, /* 0: Single note */
    { 0,   3,   7, 127 }, /* 1: Minor Triad */
    { 0,   4,   7, 127 }, /* 2: Major Triad */
    { 0,   3,   7,  10 }, /* 3: Minor 7th */
    { 0,   4,   7,  11 }, /* 4: Major 7th */
    { 0,   3,   7,  14 }, /* 5: Minor add9 */
    { 0,   5,   7,  12 }, /* 6: Sus4 / Quartal Dub Stab */
    { 0,   3,  10,  14 }  /* 7: Rootless Jazz m9 Spread */
};

void kmx_303_init(kmx_303_t *v, float sr)
{
    memset(v, 0, sizeof(*v));
    kmx_dsp_tables_init();
    v->sr = (sr >= 8000.0f) ? sr : 44118.0f;
    v->inv_sr = 1.0f / v->sr;
    v->rng = 0x4B4D5831u;
    v->sm_cut  = 66.0f;
    v->sm_res  = 24.0f;
    v->sm_envm = 56.0f;
    v->sm_dec  = 52.0f;
    v->sm_acc  = 64.0f;
    v->sm_tune = 0.0f;
    kmx_svf_set_g(&v->svf_l1, kmx_g_of(3200.0f, v->inv_sr), 1.414f);
    kmx_svf_set_g(&v->svf_r1, kmx_g_of(3200.0f, v->inv_sr), 1.414f);
    kmx_svf_set_g(&v->svf_l2, kmx_g_of(4200.0f, v->inv_sr), 1.414f);
    kmx_svf_set_g(&v->svf_r2, kmx_g_of(4200.0f, v->inv_sr), 1.414f);
}

void kmx_303_set_speaker(kmx_303_t *v, uint8_t mode) { if (v) v->speaker_mode = mode ? 1u : 0u; }

void kmx_303_all_off(kmx_303_t *v)
{
    if (!v) return;
    for (uint8_t k = 0u; k < KMX_POLY_VOICES; ++k) {
        v->v[k].stage = 0u; v->v[k].env = 0.0f; v->v[k].t_env = 0.0f; v->v[k].f_env = 0.0f;
    }
    v->active_cnt = 0u;
}

void kmx_303_note_off(kmx_303_t *v)
{
    if (!v) return;
    for (uint8_t k = 0u; k < KMX_POLY_VOICES; ++k) {
        if (v->v[k].stage > 0u && v->v[k].stage < 4u) v->v[k].stage = 4u;
    }
}

static void start_voice(kmx_poly_v_t *pv, uint8_t midi, float vel, uint16_t dly_samp)
{
    pv->midi       = (uint8_t)kmx_clampi((int)midi, 36, 96);
    pv->hz         = kmx_midi_hz((float)pv->midi);
    pv->vel        = vel;
    pv->stage      = 1u;
    pv->env        = 0.0f;
    pv->t_env      = 1.0f;
    pv->f_env      = 1.0f;
    pv->delay_samp = dly_samp;
    pv->ph_c = 0.0f; pv->ph_m = 0.0f; pv->ph_s = 0.0f;
}

void kmx_keys_chord_on(kmx_303_t *v, const kmx_track_t *trk, uint8_t root_midi,
                       uint8_t voicing, bool accent, bool strum)
{
    if (!v || !trk) return;
    uint8_t vc = voicing & 7u;
    int rich = kmx_clampi(trk->p[AP_RANGE], 0, 5);
    if (rich == 0) vc = 0u;
    else if (rich == 1 && vc > 2u) vc = (vc & 1u) ? 1u : 2u;

    float vel = accent ? 1.05f : 0.78f;
    uint16_t strum_gap = strum ? (uint16_t)(v->sr * (0.008f + (float)kmx_clampi(trk->p[AP_SLIDE], 0, 100) * 0.00022f)) : 0u;

    v->active_cnt = 0u;
    for (uint8_t k = 0u; k < KMX_POLY_VOICES; ++k) {
        int8_t off = k_voicings[vc][k];
        if (off == 127) {
            if (v->v[k].stage > 0u) v->v[k].stage = 4u;
            continue;
        }
        uint8_t nm = (uint8_t)kmx_clampi((int)root_midi + (int)off, 36, 92);
        start_voice(&v->v[k], nm, vel * (k == 0u ? 1.0f : 0.88f), (uint16_t)(k * strum_gap));
        v->active_midi[v->active_cnt++] = nm;
    }
    if (accent) v->ui_accent_flash = 0.95f;
    if (strum)  v->ui_slide_amt    = 0.85f;
}

void kmx_303_note_on(kmx_303_t *v, uint8_t midi_note, bool accent, bool slide)
{
    kmx_track_t dummy;
    memset(&dummy, 0, sizeof(dummy));
    dummy.p[AP_RANGE] = 3;
    dummy.p[AP_SLIDE] = slide ? 60 : 0;
    kmx_keys_chord_on(v, &dummy, midi_note, 3u, accent, slide);
}

void kmx_keys_live_note(kmx_303_t *v, uint8_t midi_note, bool pressed, bool accent)
{
    if (!v) return;
    if (!pressed) {
        for (uint8_t k = 0u; k < KMX_POLY_VOICES; ++k) {
            if (v->v[k].midi == midi_note && v->v[k].stage > 0u && v->v[k].stage < 4u) v->v[k].stage = 4u;
        }
        return;
    }
    uint8_t slot = v->rr_idx % KMX_POLY_VOICES;
    for (uint8_t k = 0u; k < KMX_POLY_VOICES; ++k) {
        if (v->v[k].stage == 0u || v->v[k].midi == midi_note) { slot = k; break; }
    }
    v->rr_idx = (uint8_t)((slot + 1u) % KMX_POLY_VOICES);
    start_voice(&v->v[slot], midi_note, accent ? 1.0f : 0.82f, 0u);
    v->active_midi[0] = midi_note;
    v->active_cnt = 1u;
    v->ui_accent_flash = accent ? 0.85f : 0.35f;
}

void kmx_keys_render_stereo(kmx_303_t *v, const kmx_track_t *trk, float *out_l, float *out_r, uint32_t n)
{
    if (!v || !trk || !out_l || !out_r || n == 0u) return;

    const float model   = (float)kmx_clampi(trk->p[AP_WAVE],    0, 100) * 0.01f;
    const float tine    = (float)kmx_clampi(trk->p[AP_CONTOUR], 0, 100) * 0.01f;
    const float trem_d  = (float)kmx_clampi(trk->p[AP_WARM],    0, 100) * 0.01f;
    const float amp_sat = (float)kmx_clampi(trk->p[AP_SATUR],   0, 100) * 0.01f;

    const float env_a_s = 0.002f + (float)kmx_clampi(trk->p[AP_ENV_A], 0, 100) * 0.0022f;
    const float env_d_s = 0.055f + ((float)kmx_clampi(trk->p[AP_ENV_D], 0, 100) * 0.01f
                                    * (0.45f + v->sm_dec * 0.011f)) * 0.85f;
    const float env_s   = (float)kmx_clampi(trk->p[AP_ENV_S], 0, 100) * 0.0085f;
    const float env_r_s = 0.045f + (float)kmx_clampi(trk->p[AP_ENV_R], 0, 100) * 0.0075f;

    const float atk_inc  = v->inv_sr / env_a_s;
    const float dec_coef = kmx_exp2((-1.44269504f * v->inv_sr) / env_d_s);
    const float rel_coef = kmx_exp2((-1.44269504f * v->inv_sr) / env_r_s);
    const float tine_dec = kmx_exp2((-1.44269504f * v->inv_sr) / (0.025f + tine * 0.065f));
    const float fenv_dec = kmx_exp2((-1.44269504f * v->inv_sr) / (0.040f + v->sm_dec * 0.0045f));

    float fm_ratio = (model < 0.25f) ? 7.0f : ((model < 0.50f) ? 2.0f : 3.0f);
    float tune_mul = 1.0f;
    float blk_pk   = 0.0f;
    float trem_inc = (3.4f + trem_d * 2.8f) * v->inv_sr;

    for (uint32_t i = 0u; i < n; ++i) {
        if (v->ctrl_left == 0u) {
            v->ctrl_left = KMX_CTRL_BLOCK;
            const float sm = 0.16f;
            v->sm_cut  += ((float)kmx_clampi(trk->p[AP_CUTOFF],  0, 100) - v->sm_cut)  * sm;
            v->sm_res  += ((float)kmx_clampi(trk->p[AP_RESO],    0, 100) - v->sm_res)  * sm;
            v->sm_envm += ((float)kmx_clampi(trk->p[AP_ENVMOD],  0, 100) - v->sm_envm) * sm;
            v->sm_dec  += ((float)kmx_clampi(trk->p[AP_DECAY],   0, 100) - v->sm_dec)  * sm;
            v->sm_acc  += ((float)kmx_clampi(trk->p[AP_ACCENT],  0, 100) - v->sm_acc)  * sm;
            v->sm_tune += ((float)kmx_clampi(trk->p[AP_TUNE],  -12,  12) - v->sm_tune) * sm;
            tune_mul = kmx_exp2(v->sm_tune * (1.0f / 12.0f));

            float max_fe = 0.0f;
            for (uint8_t k = 0u; k < KMX_POLY_VOICES; ++k) {
                if (v->v[k].stage > 0u && v->v[k].f_env > max_fe) max_fe = v->v[k].f_env;
            }
            float cut_n = v->sm_cut * 0.01f;
            float res_n = v->sm_res * 0.01f;
            float em_n  = v->sm_envm * 0.01f;
            float eff_c = kmx_clampf(cut_n + max_fe * em_n * 0.62f + v->ui_accent_flash * 0.15f, 0.05f, 0.98f);
            float fc = 220.0f * kmx_exp2(eff_c * 6.0f);
            float kq = 1.80f - res_n * 1.48f;
            kmx_svf_set_g(&v->svf_l1, kmx_g_of(fc, v->inv_sr), kq);
            kmx_svf_set_g(&v->svf_r1, kmx_g_of(fc * 1.03f, v->inv_sr), kq);
            kmx_svf_set_g(&v->svf_l2, kmx_g_of(fc * 1.35f, v->inv_sr), 1.414f);
            kmx_svf_set_g(&v->svf_r2, kmx_g_of(fc * 1.38f, v->inv_sr), 1.414f);

            v->ui_cutoff_norm  = eff_c;
            v->ui_reso_norm    = res_n;
            v->ui_accent_flash *= 0.90f;
            v->ui_slide_amt    *= 0.88f;
        }
        v->ctrl_left--;

        v->trem_ph += trem_inc;
        if (v->trem_ph >= 1.0f) v->trem_ph -= 1.0f;
        float tr_sin = kmx_sin_phase(v->trem_ph);
        float pan_tr_l = 1.0f - trem_d * 0.34f * (0.5f + 0.5f * tr_sin);
        float pan_tr_r = 1.0f - trem_d * 0.34f * (0.5f - 0.5f * tr_sin);

        float sum_l = 0.0f, sum_r = 0.0f;

        for (uint8_t k = 0u; k < KMX_POLY_VOICES; ++k) {
            kmx_poly_v_t *pv = &v->v[k];
            if (pv->stage == 0u) continue;
            if (pv->delay_samp > 0u) { pv->delay_samp--; continue; }

            if (pv->stage == 1u) {
                pv->env += atk_inc;
                if (pv->env >= 1.0f) { pv->env = 1.0f; pv->stage = 2u; }
            } else if (pv->stage == 2u) {
                pv->env = env_s + (pv->env - env_s) * dec_coef;
                if (kmx_absf(pv->env - env_s) < 0.002f) pv->stage = 3u;
            } else if (pv->stage == 3u) {
                pv->env += (env_s - pv->env) * 0.002f;
            } else if (pv->stage == 4u) {
                pv->env *= rel_coef;
                if (pv->env < 0.0004f) { pv->env = 0.0f; pv->stage = 0u; continue; }
            }
            pv->t_env *= tine_dec;
            pv->f_env *= fenv_dec;

            float f = pv->hz * tune_mul;
            float inc = f * v->inv_sr;
            if (inc > 0.45f) inc = 0.45f;
            pv->ph_c += inc; if (pv->ph_c >= 1.0f) pv->ph_c -= 1.0f;
            pv->ph_m += inc * fm_ratio; if (pv->ph_m >= 1.0f) pv->ph_m -= (float)(int)pv->ph_m;
            float det = (k & 1u) ? 1.0045f : 0.9955f;
            pv->ph_s += inc * det; if (pv->ph_s >= 1.0f) pv->ph_s -= 1.0f;

            float s = 0.0f;
            if (model < 0.50f) {
                float fm_amt = (0.14f + tine * 0.55f * pv->t_env + v->sm_acc * 0.002f) * pv->vel;
                float cp = pv->ph_c + kmx_sin_phase(pv->ph_m) * fm_amt * 0.24f;
                cp -= (float)(int)cp; if (cp < 0.0f) cp += 1.0f;
                float ep = kmx_sin_phase(cp);
                float bark = kmx_tanh((ep + 0.35f * kmx_sin_phase(pv->ph_s)) * (1.2f + model * 2.2f));
                float blend = model * 2.0f;
                s = ep * (1.0f - blend * 0.5f) + bark * (blend * 0.5f);
            } else if (model < 0.75f) {
                float saw = 2.0f * pv->ph_c - 1.0f - kmx_polyblep(pv->ph_c, inc);
                float fm_h = kmx_sin_phase(pv->ph_m) * (0.28f + tine * 0.55f) * pv->t_env;
                s = 0.58f * kmx_sin_phase(pv->ph_c) + 0.42f * saw * (0.35f + 0.65f * pv->f_env) + fm_h * 0.45f;
            } else if (model < 0.90f) {
                float saw1 = 2.0f * pv->ph_c - 1.0f - kmx_polyblep(pv->ph_c, inc);
                float saw2 = 2.0f * pv->ph_s - 1.0f - kmx_polyblep(pv->ph_s, inc * det);
                s = 0.55f * (saw1 + saw2);
            } else {
                float pw = 0.16f + 0.18f * (1.0f - tine);
                float pls = (pv->ph_c < pw ? 1.0f : -1.0f)
                          + kmx_polyblep(pv->ph_c, inc)
                          - kmx_polyblep(pv->ph_c >= pw ? pv->ph_c - pw : pv->ph_c + 1.0f - pw, inc);
                float click = kmx_sin_phase(pv->ph_m) * pv->t_env * 0.40f;
                s = 0.72f * pls + click;
            }

            float voice_out = s * pv->env * pv->vel * 0.56f;
            float pl = (k == 0u) ? 0.54f : ((k == 1u) ? 0.64f : ((k == 2u) ? 0.36f : 0.48f));
            sum_l += voice_out * pl;
            sum_r += voice_out * (1.0f - pl);
        }

        float drv = 1.15f + amp_sat * 1.45f;
        float fl = kmx_tanh(sum_l * drv) * pan_tr_l;
        float fr = kmx_tanh(sum_r * drv) * pan_tr_r;

        kmx_svf_run(&v->svf_l1, fl);
        kmx_svf_run(&v->svf_r1, fr);
        kmx_svf_run(&v->svf_l2, v->svf_l1.lp);
        kmx_svf_run(&v->svf_r2, v->svf_r1.lp);

        float yl = v->svf_l2.lp * 1.65f;
        float yr = v->svf_r2.lp * 1.65f;
        out_l[i] = yl;
        out_r[i] = yr;

        float pk = kmx_absf(yl); float pr = kmx_absf(yr); if (pr > pk) pk = pr;
        if (pk > blk_pk) blk_pk = pk;
        if (++v->scope_div >= 3u) {
            v->scope_div = 0u;
            int sv = (int)(0.5f * (yl + yr) * 115.0f);
            v->scope[v->scope_w & (KMX_SCOPE_LEN - 1u)] = (int8_t)kmx_clampi(sv, -127, 127);
            v->scope_w++;
        }
    }
    v->peak = v->peak * 0.70f + blk_pk * 0.30f;
}

void kmx_303_render(kmx_303_t *v, const kmx_track_t *trk, float *out_mono, uint32_t n)
{
    float tl[KMX_MAX_BLOCK], tr[KMX_MAX_BLOCK];
    uint32_t done = 0u;
    while (done < n) {
        uint32_t sub = n - done;
        if (sub > KMX_MAX_BLOCK) sub = KMX_MAX_BLOCK;
        kmx_keys_render_stereo(v, trk, tl, tr, sub);
        for (uint32_t i = 0u; i < sub; ++i) out_mono[done + i] = 0.5f * (tl[i] + tr[i]);
        done += sub;
    }
}
