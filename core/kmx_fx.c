/* KEYMATRIX v1.0.0 - Vintage Comp, Tube Drive, Synced Dub Delay, Studio Plate Reverb & Auto-Level Limiter */
#include "kmx/fx.h"
#include <string.h>

static const uint16_t k_rev_len[KMX_REV_LINES] = { 887u, 1277u, 1667u, 2081u };

static void set_fx_filters(kmx_fx_t *f)
{
    const float k = 1.4142f;
    kmx_svf_set_g(&f->hp34, kmx_g_of(f->speaker == 0u ? 68.0f : 35.0f, f->inv_sr), k);
    for (int i = 0; i < 2; ++i) {
        kmx_svf_set_g(&f->dly_hp[i], kmx_g_of(240.0f, f->inv_sr), k);
        kmx_svf_set_g(&f->rev_hp[i], kmx_g_of(260.0f, f->inv_sr), k);
    }
}

void kmx_fx_set_tempo(kmx_fx_t *f, float bpm) { f->bpm = kmx_clampf(bpm, 55.0f, 200.0f); }
void kmx_fx_set_speaker(kmx_fx_t *f, uint8_t mode) { f->speaker = mode ? 1u : 0u; set_fx_filters(f); }

void kmx_fx_reset(kmx_fx_t *f)
{
    memset(f->dly_buf, 0, sizeof(f->dly_buf));
    memset(f->rev_buf, 0, sizeof(f->rev_buf));
    memset(f->rev_lp,  0, sizeof(f->rev_lp));
    f->dist_lp = 0.0f; f->comp_env = 0.0f;
    f->dly_lp[0] = f->dly_lp[1] = 0.0f;
    kmx_svf_reset(&f->hp34);
    for (int i = 0; i < 2; ++i) {
        kmx_svf_reset(&f->dly_hp[i]);
        kmx_svf_reset(&f->rev_hp[i]);
    }
    f->lim_gain = 1.0f; f->auto_env = 0.0f; f->auto_gain = 1.0f;
    f->dc_x[0] = f->dc_x[1] = f->dc_y[0] = f->dc_y[1] = 0.0f;
}

void kmx_fx_init(kmx_fx_t *f, float sr)
{
    memset(f, 0, sizeof(*f));
    f->sr = (sr >= 8000.0f) ? sr : 44118.0f;
    f->inv_sr = 1.0f / f->sr;
    f->bpm = 122.0f;
    f->dly_len_cur = 12000.0f;
    kmx_fx_reset(f);
    set_fx_filters(f);
}

static inline float dly_read(const int16_t *buf, float pos)
{
    int32_t i0 = (int32_t)pos;
    float fr = pos - (float)i0;
    float a = (float)buf[(uint32_t)i0 & (KMX_DLY_LEN - 1u)];
    float b = (float)buf[(uint32_t)(i0 + 1) & (KMX_DLY_LEN - 1u)];
    return (a + (b - a) * fr) * (1.0f / 32768.0f);
}

static inline int16_t to_i16(float x)
{
    float v = x * 32000.0f;
    if (v >  32760.0f) v =  32760.0f;
    if (v < -32760.0f) v = -32760.0f;
    return (int16_t)v;
}

void kmx_fx_pre_chop(kmx_fx_t *f, const kmx_track_t *trk, const float *mono_in, float *out_l, float *out_r, uint32_t n)
{
    const float comp_amt = (float)kmx_clampi(trk->p[AP_COMP], 0, 100) * 0.01f;
    const float dist_amt = (float)kmx_clampi(trk->p[AP_DIST], 0, 100) * 0.01f;
    const float drive    = 1.0f + dist_amt * 2.6f;
    const float att_c    = 1.0f - kmx_exp2((-1.44269504f * f->inv_sr) / 0.010f);
    const float rel_c    = 1.0f - kmx_exp2((-1.44269504f * f->inv_sr) / 0.090f);

    for (uint32_t i = 0u; i < n; ++i) {
        float l = out_l[i], r = out_r[i];
        if (mono_in) { l = mono_in[i]; r = mono_in[i]; }

        if (comp_amt > 0.001f) {
            float pk = kmx_absf(l); float pr = kmx_absf(r); if (pr > pk) pk = pr;
            f->comp_env += (pk - f->comp_env) * (pk > f->comp_env ? att_c : rel_c);
            float thr = 0.55f - comp_amt * 0.30f;
            float g = (f->comp_env > thr) ? (thr + (f->comp_env - thr) / (1.0f + comp_amt * 3.0f)) / (f->comp_env + 1e-6f) : 1.0f;
            float mk = 1.0f + comp_amt * 0.55f;
            l *= g * mk; r *= g * mk;
        }
        if (dist_amt > 0.001f) {
            l = kmx_tanh(l * drive) / (1.0f + dist_amt * 0.35f);
            r = kmx_tanh(r * drive) / (1.0f + dist_amt * 0.35f);
        }
        kmx_svf_run(&f->hp34, 0.5f * (l + r));
        float sub_cut = 0.5f * (l + r) - f->hp34.hp;
        out_l[i] = (l - sub_cut) * 1.15f;
        out_r[i] = (r - sub_cut) * 1.15f;
    }
}

void kmx_fx_post_chop(kmx_fx_t *f, const kmx_track_t *trk, float *io_l, float *io_r, float *out_lr, uint32_t n)
{
    const float dly_amt = (float)kmx_clampi(trk->p[AP_DELAY],  0, 100) * 0.01f;
    const float rev_amt = (float)kmx_clampi(trk->p[AP_REVERB], 0, 100) * 0.01f;

    float dly_target = f->sr * 60.0f / f->bpm * 0.75f;
    while (dly_target > (float)(KMX_DLY_LEN - 8u)) dly_target *= 0.5f;
    const float dly_mix = dly_amt * 0.50f;
    const float dly_fb  = 0.28f + dly_amt * 0.44f;
    const float dly_lpa = kmx_onepole_a(4200.0f, f->inv_sr);

    const float rev_mix  = rev_amt * 0.48f;
    const float rev_fb   = 0.50f + rev_amt * 0.34f;
    const float rev_damp = 0.36f;
    const float lim_rel  = 1.0f - kmx_exp2((-1.44269504f * f->inv_sr) / 0.065f);

    for (uint32_t i = 0u; i < n; ++i) {
        float l = io_l[i], r = io_r[i];

        if (dly_amt > 0.001f) {
            f->dly_len_cur += (dly_target - f->dly_len_cur) * 0.002f;
            float rp_l = (float)f->dly_w - f->dly_len_cur;
            float rp_r = (float)f->dly_w - f->dly_len_cur * 0.667f;
            if (rp_l < 0.0f) rp_l += (float)KMX_DLY_LEN;
            if (rp_r < 0.0f) rp_r += (float)KMX_DLY_LEN;

            float dl = dly_read(f->dly_buf[0], rp_l);
            float dr = dly_read(f->dly_buf[1], rp_r);
            kmx_svf_run(&f->dly_hp[0], dl); dl = f->dly_hp[0].hp;
            kmx_svf_run(&f->dly_hp[1], dr); dr = f->dly_hp[1].hp;
            f->dly_lp[0] += dly_lpa * (dl - f->dly_lp[0]);
            f->dly_lp[1] += dly_lpa * (dr - f->dly_lp[1]);
            dl = f->dly_lp[0]; dr = f->dly_lp[1];

            f->dly_buf[0][f->dly_w] = to_i16(kmx_tanh(l + dr * dly_fb));
            f->dly_buf[1][f->dly_w] = to_i16(kmx_tanh(r + dl * dly_fb));
            f->dly_w = (f->dly_w + 1u) & (KMX_DLY_LEN - 1u);

            l += dl * dly_mix;
            r += dr * dly_mix;
        }

        if (rev_amt > 0.001f) {
            float s[4];
            for (int k = 0; k < 4; ++k) {
                float raw = (float)f->rev_buf[k][f->rev_w[k]] * (1.0f / 32768.0f);
                f->rev_lp[k] += rev_damp * (raw - f->rev_lp[k]);
                s[k] = f->rev_lp[k];
            }
            float h0 = 0.5f * ( s[0] + s[1] + s[2] + s[3]);
            float h1 = 0.5f * ( s[0] - s[1] + s[2] - s[3]);
            float h2 = 0.5f * ( s[0] + s[1] - s[2] - s[3]);
            float h3 = 0.5f * ( s[0] - s[1] - s[2] + s[3]);
            float in_m = 0.35f * (l + r);
            float fb_in[4] = {
                kmx_tanh(h0 * rev_fb + in_m),
                kmx_tanh(h1 * rev_fb + l * 0.45f),
                kmx_tanh(h2 * rev_fb + r * 0.45f),
                kmx_tanh(h3 * rev_fb - in_m * 0.5f)
            };
            for (int k = 0; k < 4; ++k) {
                f->rev_buf[k][f->rev_w[k]] = to_i16(fb_in[k]);
                if (++f->rev_w[k] >= k_rev_len[k]) f->rev_w[k] = 0u;
            }
            kmx_svf_run(&f->rev_hp[0], 0.5f * (s[0] + s[2]));
            kmx_svf_run(&f->rev_hp[1], 0.5f * (s[1] + s[3]));
            l += f->rev_hp[0].hp * rev_mix;
            r += f->rev_hp[1].hp * rev_mix;
        }

        float pk = kmx_absf(l); float pr = kmx_absf(r); if (pr > pk) pk = pr;
        f->auto_env += (pk - f->auto_env) * (pk > f->auto_env ? 0.0018f : 0.00032f);
        float target_ag = (f->auto_env > 0.02f) ? kmx_clampf(0.68f / f->auto_env, 0.55f, 3.20f) : 1.50f;
        f->auto_gain += (target_ag - f->auto_gain) * 0.0014f;
        l *= f->auto_gain; r *= f->auto_gain;

        float lpk = kmx_absf(l); float rpk = kmx_absf(r); if (rpk > lpk) lpk = rpk;
        float g_lim = (lpk > 0.90f) ? (0.90f / lpk) : 1.0f;
        if (g_lim < f->lim_gain) f->lim_gain = g_lim;
        else f->lim_gain += (g_lim - f->lim_gain) * lim_rel;

        l = kmx_tanh(l * f->lim_gain * 1.03f);
        r = kmx_tanh(r * f->lim_gain * 1.03f);
        float y0 = l - f->dc_x[0] + 0.995f * f->dc_y[0]; f->dc_x[0] = l; f->dc_y[0] = y0; l = y0;
        float y1 = r - f->dc_x[1] + 0.995f * f->dc_y[1]; f->dc_x[1] = r; f->dc_y[1] = y1; r = y1;
        l = kmx_clampf(l, -0.97f, 0.97f);
        r = kmx_clampf(r, -0.97f, 0.97f);
        if (!(l == l)) l = 0.0f;
        if (!(r == r)) r = 0.0f;

        out_lr[i * 2u]      = l;
        out_lr[i * 2u + 1u] = r;
    }
}
