/* KEYMATRIX v1.0.0 - 12-Style Chord/Stab Generator, 4+4 Mutators & Musical INSPIRE/POLISH Engine */
#include "kmx/voice.h"
#include <string.h>

const kmx_param_info_t kmx_param_info[AP_COUNT] = {
    { "BPM",      70, 165, 122 },
    { "SWING",    50,  75,  55 },
    { "LENGTH",    0,   3,   2 },
    { "STYLE",     0,  11,   0 },
    { "ATTACK",    0, 100,   6 },
    { "DECAY",     0, 100,  54 },
    { "SUSTAIN",   0, 100,  34 },
    { "RELEASE",   0, 100,  38 },
    { "MODEL",     0, 100,  12 },
    { "TINE",      0, 100,  62 },
    { "TREMOLO",   0, 100,  42 },
    { "WARMTH",    0, 100,  38 },
    { "DENSITY",  15, 100,  58 },
    { "VOICING",   0,   5,   3 },
    { "STRUM",     0, 100,  32 },
    { "CHAOS",     0, 100,  28 },
    { "COMP",      0, 100,  42 },
    { "DRIVE",     0, 100,  22 },
    { "REVERB",    0, 100,  36 },
    { "DELAY",     0, 100,  34 },
    { "CUTOFF",    0, 100,  66 },
    { "RESO",      0, 100,  24 },
    { "BITE",      0, 100,  56 },
    { "DECAY",     0, 100,  52 },
    { "TUNING",  -12,  12,   0 },
    { "ACCENT",    0, 100,  64 }
};

static const char *const k_style_names[KMX_STYLE_COUNT] = {
    "DEEPHSE", "90S PNO", "DUBSTAB", "SKANK",
    "NEOSOUL", "LOFI JZ", "UKG 2ST", "FUNKCLV",
    "SYNTHWV", "DETROIT", "AMBPLK",  "RAVESTB"
};

static const uint8_t k_scales[KMX_SC_COUNT][7] = {
    { 0u, 2u, 3u, 5u, 7u,  8u, 10u },
    { 0u, 2u, 3u, 5u, 7u,  9u, 10u },
    { 0u, 2u, 4u, 5u, 7u,  9u, 11u },
    { 0u, 1u, 3u, 5u, 7u,  8u, 10u },
    { 0u, 2u, 4u, 7u, 9u, 12u, 14u },
    { 0u, 3u, 5u, 7u, 10u, 12u, 15u }
};

typedef struct {
    uint16_t mask, acc_mask;
    uint8_t  def_bpm, def_model, def_scale, def_voicing, def_gate;
} kmx_style_def_t;

static const kmx_style_def_t k_styles[KMX_STYLE_COUNT] = {
    { 0x4449u, 0x0409u, 122u, 15u, 1u, 3u, 62u },
    { 0x4949u, 0x0909u, 126u, 60u, 1u, 5u, 55u },
    { 0x2404u, 0x0404u, 124u, 82u, 0u, 3u, 38u },
    { 0x4444u, 0x4040u,  80u, 38u, 0u, 1u, 35u },
    { 0x0481u, 0x0081u,  92u, 10u, 1u, 7u, 88u },
    { 0x1041u, 0x0001u,  82u, 14u, 2u, 4u, 85u },
    { 0x4889u, 0x0809u, 132u, 20u, 1u, 3u, 48u },
    { 0x94A5u, 0x1021u, 110u, 94u, 1u, 6u, 42u },
    { 0x5555u, 0x1111u, 116u, 78u, 0u, 5u, 68u },
    { 0x1409u, 0x1001u, 128u, 80u, 1u, 3u, 52u },
    { 0x0821u, 0x0001u,  96u,  8u, 4u, 6u, 92u },
    { 0x5249u, 0x1049u, 138u, 84u, 3u, 1u, 45u }
};

static const int8_t k_chord_progs[8][4] = {
    { 0, 5, 3, 4 }, { 0, 3, 5, 4 }, { 1, 4, 0, 5 }, { 0, 6, 5, 6 },
    { 0, 0, 3, 4 }, { 0, 2, 5, 3 }, { 3, 4, 0, 0 }, { 0, 5, 1, 4 }
};

uint8_t kmx_track_length_steps(const kmx_track_t *t)
{
    static const uint8_t k_lens[4] = { 8u, 16u, 32u, 64u };
    int idx = t ? kmx_clampi(t->p[AP_LENGTH], 0, 3) : 2;
    return k_lens[idx];
}

const char *kmx_style_name(uint8_t style) { return k_style_names[style % KMX_STYLE_COUNT]; }
const char *kmx_scale_name(uint8_t s)     { return kmx_style_name(s); }

uint8_t kmx_step_to_midi(const kmx_track_t *t, const kmx_step_t *st)
{
    if (!t || !st) return 57u;
    if (st->m_flags & KMX_MF_RAW_MIDI) return (uint8_t)kmx_clampi((int)st->oct, 36, 92);
    uint8_t sc = t->scale % KMX_SC_COUNT;
    uint8_t d  = (uint8_t)((st->degree % 7 + 7) % 7);
    int midi   = (int)t->root + (int)k_scales[sc][d] + (int)st->oct * 12;
    return (uint8_t)kmx_clampi(midi, 36, 92);
}

void kmx_gen_rhythm(kmx_track_t *t, uint32_t *rng)
{
    uint8_t st_i = (uint8_t)kmx_clampi(t->p[AP_COMPLEXITY], 0, (int)KMX_STYLE_COUNT - 1);
    const kmx_style_def_t *sd = &k_styles[st_i];
    int dens  = kmx_clampi(t->p[AP_DENSITY], 15, 100);
    int chaos = kmx_clampi(t->p[AP_CHAOS],    0, 100);

    for (uint8_t s = 0u; s < KMX_STEPS; ++s) {
        uint8_t b = (uint8_t)(s & 15u);
        uint16_t bit = (uint16_t)(1u << b);
        bool on = (sd->mask & bit) != 0u;
        if (!on && dens > 65 && (int)kmx_rng_range(rng, 100u) < (dens - 55) / 2) on = true;
        if (on && b != 0u && dens < 45 && (int)kmx_rng_range(rng, 100u) > dens + 35) on = false;
        if (chaos > 45 && (s >= 12u) && (int)kmx_rng_range(rng, 100u) < (chaos - 35) / 4) on = !on;
        uint8_t rf = on ? KMX_RF_ON : 0u;
        if (on && ((sd->acc_mask & bit) || (int)kmx_rng_range(rng, 100u) < 22)) rf |= KMX_RF_ACCENT;
        t->steps[s].r_flags = rf;
        t->steps[s].gate    = (uint8_t)kmx_clampi((int)sd->def_gate + (int)kmx_rng_range(rng, 21u) - 10, 28, 98);
    }
    if (!(t->steps[0].r_flags & KMX_RF_ON) && !(t->steps[2].r_flags & KMX_RF_ON)) {
        t->steps[0].r_flags = KMX_RF_ON | KMX_RF_ACCENT;
    }
}

void kmx_gen_melody(kmx_track_t *t, uint32_t *rng)
{
    uint8_t st_i = (uint8_t)kmx_clampi(t->p[AP_COMPLEXITY], 0, (int)KMX_STYLE_COUNT - 1);
    const kmx_style_def_t *sd = &k_styles[st_i];
    const int8_t *prog = k_chord_progs[kmx_rng_range(rng, 8u)];
    int strum = kmx_clampi(t->p[AP_SLIDE], 0, 100);
    int chaos = kmx_clampi(t->p[AP_CHAOS], 0, 100);

    for (uint8_t s = 0u; s < KMX_STEPS; ++s) {
        uint8_t bar = (uint8_t)((s / 8u) & 3u);
        int8_t deg = prog[bar];
        if (chaos > 30 && (int)kmx_rng_range(rng, 100u) < (chaos / 4)) deg = (int8_t)((deg + 2) % 7);
        uint8_t vc = sd->def_voicing;
        if (kmx_rng_range(rng, 100u) < (uint32_t)(25 + chaos / 2)) vc = (uint8_t)(1u + kmx_rng_range(rng, 7u));
        uint8_t mf = (uint8_t)((vc << KMX_MF_VOICING_SH) | ((int)kmx_rng_range(rng, 100u) < strum ? KMX_MF_SLIDE : 0u));
        t->steps[s].degree  = deg;
        t->steps[s].oct     = (kmx_rng_range(rng, 100u) < 20u) ? 1 : 0;
        t->steps[s].m_flags = mf;
    }
}

void kmx_gen_randomize_params(kmx_track_t *t, uint32_t *rng)
{
    uint8_t st = (uint8_t)kmx_rng_range(rng, KMX_STYLE_COUNT);
    const kmx_style_def_t *sd = &k_styles[st];
    t->p[AP_COMPLEXITY] = (int16_t)st;
    t->scale            = sd->def_scale;
    t->p[AP_BPM]        = (int16_t)kmx_clampi((int)sd->def_bpm + (int)kmx_rng_range(rng, 11u) - 5, 70, 165);
    t->p[AP_SWING]      = (int16_t)(52 + (int)kmx_rng_range(rng, 15u));
    t->p[AP_LENGTH]     = (int16_t)(1 + (int)kmx_rng_range(rng, 3u));
    t->p[AP_WAVE]       = (int16_t)kmx_clampi((int)sd->def_model + (int)kmx_rng_range(rng, 17u) - 8, 0, 100);
    t->p[AP_CONTOUR]    = (int16_t)(38 + (int)kmx_rng_range(rng, 52u));
    t->p[AP_WARM]       = (int16_t)(20 + (int)kmx_rng_range(rng, 60u));
    t->p[AP_SATUR]      = (int16_t)(18 + (int)kmx_rng_range(rng, 45u));
    t->p[AP_DENSITY]    = (int16_t)(48 + (int)kmx_rng_range(rng, 42u));
    t->p[AP_RANGE]      = (int16_t)(2 + (int)kmx_rng_range(rng, 4u));
    t->p[AP_SLIDE]      = (int16_t)(15 + (int)kmx_rng_range(rng, 65u));
    t->p[AP_CHAOS]      = (int16_t)(15 + (int)kmx_rng_range(rng, 55u));
    t->p[AP_CUTOFF]     = (int16_t)(54 + (int)kmx_rng_range(rng, 36u));
    t->p[AP_RESO]       = (int16_t)(14 + (int)kmx_rng_range(rng, 36u));
    t->p[AP_ENVMOD]     = (int16_t)(35 + (int)kmx_rng_range(rng, 50u));
    t->p[AP_DECAY]      = (int16_t)(38 + (int)kmx_rng_range(rng, 46u));
    t->p[AP_REVERB]     = (int16_t)(22 + (int)kmx_rng_range(rng, 42u));
    t->p[AP_DELAY]      = (int16_t)(18 + (int)kmx_rng_range(rng, 44u));
}

void kmx_gen_full(kmx_track_t *t, uint32_t *rng)
{
    static const uint8_t k_roots[7] = { 48u, 50u, 52u, 53u, 55u, 57u, 58u };
    uint8_t st = (uint8_t)kmx_clampi(t->p[AP_COMPLEXITY], 0, (int)KMX_STYLE_COUNT - 1);
    t->root     = k_roots[kmx_rng_range(rng, 7u)];
    t->scale    = k_styles[st].def_scale;
    t->reserved = KMX_ORIGIN_GEN;
    kmx_gen_rhythm(t, rng);
    kmx_gen_melody(t, rng);
    t->used = 1u;
}

void kmx_gen_inspire(kmx_track_t *t, const kmx_track_t *user_src, uint32_t *rng)
{
    if (!t || !user_src || !rng) return;
    *t = *user_src;
    uint8_t len = kmx_track_length_steps(t);
    uint8_t pc_cnt[12];
    memset(pc_cnt, 0, sizeof(pc_cnt));
    uint8_t first_midi = 57u, active_steps = 0u;
    bool got_first = false;

    for (uint8_t s = 0u; s < len; ++s) {
        if (!(user_src->steps[s].r_flags & KMX_RF_ON)) continue;
        uint8_t m = kmx_step_to_midi(user_src, &user_src->steps[s]);
        if (!got_first) { first_midi = m; got_first = true; }
        pc_cnt[m % 12u]++;
        active_steps++;
    }
    if (active_steps == 0u) {
        kmx_gen_full(t, rng);
        t->reserved = KMX_ORIGIN_INSPIRED;
        return;
    }

    uint8_t best_sc = t->scale % KMX_SC_COUNT;
    uint8_t best_root_pc = first_midi % 12u;
    int best_score = -1;
    for (uint8_t sc = 0u; sc < KMX_SC_COUNT; ++sc) {
        int score = 0;
        for (uint8_t d = 0u; d < 7u; ++d) score += pc_cnt[(best_root_pc + k_scales[sc][d]) % 12u];
        if (score > best_score) { best_score = score; best_sc = sc; }
    }
    t->root  = (uint8_t)(48u + best_root_pc);
    t->scale = best_sc;

    uint8_t last_midi = first_midi;
    for (uint8_t s = 0u; s < len; ++s) {
        kmx_step_t *st = &t->steps[s];
        bool is_on = (st->r_flags & KMX_RF_ON) != 0u;
        bool is_anchor = ((s & 3u) == 0u) || ((st->r_flags & KMX_RF_ACCENT) != 0u);
        if (is_on) {
            last_midi = kmx_step_to_midi(t, st);
            uint8_t vc = (uint8_t)(3u + kmx_rng_range(rng, 5u));
            uint8_t strum_bit = (kmx_rng_range(rng, 100u) < 42u) ? KMX_MF_SLIDE : 0u;
            if (is_anchor || kmx_rng_range(rng, 100u) < 72u) {
                st->m_flags = (uint8_t)((st->m_flags & KMX_MF_RAW_MIDI) | (vc << KMX_MF_VOICING_SH) | strum_bit);
                if (is_anchor && kmx_rng_range(rng, 100u) < 55u) st->r_flags |= KMX_RF_ACCENT;
            } else {
                uint8_t nm = (uint8_t)kmx_clampi((int)t->root + (int)k_scales[best_sc][kmx_rng_range(rng, 7u)], 48, 76);
                st->oct     = (int8_t)nm;
                st->m_flags = (uint8_t)(KMX_MF_RAW_MIDI | (vc << KMX_MF_VOICING_SH) | strum_bit);
            }
        } else {
            bool bar_end = (len >= 16u) && (s == len - 2u || s == len - 1u);
            uint32_t add_p = bar_end ? 55u : ((active_steps < len / 4u) ? 24u : 12u);
            if (kmx_rng_range(rng, 100u) < add_p) {
                uint8_t deg_i = bar_end ? 4u : (uint8_t)kmx_rng_range(rng, 7u);
                int near = (int)t->root + (int)k_scales[best_sc][deg_i];
                if (near < (int)last_midi - 7) near += 12;
                if (near > (int)last_midi + 7) near -= 12;
                st->r_flags = KMX_RF_ON;
                st->gate    = bar_end ? 60u : 45u;
                st->oct     = (int8_t)kmx_clampi(near, 45, 78);
                uint8_t vc  = (uint8_t)(1u + kmx_rng_range(rng, 6u));
                st->m_flags = (uint8_t)(KMX_MF_RAW_MIDI | (vc << KMX_MF_VOICING_SH));
            }
        }
    }
    t->reserved = KMX_ORIGIN_INSPIRED;
}

void kmx_alter_melody(kmx_track_t *t, uint8_t level_1_4, uint32_t *rng)
{
    static const uint8_t k_prob[4] = { 18u, 36u, 58u, 85u };
    uint8_t prob = k_prob[(level_1_4 > 0u ? level_1_4 - 1u : 0u) & 3u];
    uint8_t len  = kmx_track_length_steps(t);
    for (uint8_t s = 0u; s < len; ++s) {
        if (!(t->steps[s].r_flags & KMX_RF_ON)) continue;
        if (kmx_rng_range(rng, 100u) >= prob) continue;
        if (t->steps[s].m_flags & KMX_MF_RAW_MIDI) {
            int delta = (kmx_rng_range(rng, 2u) ? 2 : -2) * (level_1_4 >= 3u ? 2 : 1);
            t->steps[s].oct = (int8_t)kmx_clampi((int)t->steps[s].oct + delta, 42, 82);
        } else {
            int8_t delta = (kmx_rng_range(rng, 2u) ? 1 : -1) * (int8_t)(level_1_4 >= 3u ? 2 : 1);
            t->steps[s].degree = (int8_t)((t->steps[s].degree + delta + 7) % 7);
        }
        uint8_t vc = (uint8_t)(1u + kmx_rng_range(rng, 7u));
        t->steps[s].m_flags = (uint8_t)((t->steps[s].m_flags & (KMX_MF_RAW_MIDI | KMX_MF_SLIDE)) | (vc << KMX_MF_VOICING_SH));
    }
}

void kmx_alter_rhythm(kmx_track_t *t, uint8_t level_1_4, uint32_t *rng)
{
    static const uint8_t k_prob[4] = { 14u, 28u, 48u, 74u };
    uint8_t prob = k_prob[(level_1_4 > 0u ? level_1_4 - 1u : 0u) & 3u];
    uint8_t len  = kmx_track_length_steps(t);
    for (uint8_t s = 1u; s < len; ++s) {
        if (kmx_rng_range(rng, 100u) >= prob) continue;
        uint32_t r = kmx_rng_range(rng, 100u);
        if (r < 45u)      t->steps[s].r_flags ^= KMX_RF_ON;
        else if (r < 75u) t->steps[s].r_flags ^= KMX_RF_ACCENT;
        else              t->steps[s].gate = (uint8_t)(35u + kmx_rng_range(rng, 60u));
    }
    if (!(t->steps[0].r_flags & KMX_RF_ON)) t->steps[0].r_flags |= KMX_RF_ON;
}

void kmx_track_init_default(kmx_track_t *t, uint32_t *rng)
{
    memset(t, 0, sizeof(*t));
    for (int i = 0; i < AP_COUNT; ++i) t->p[i] = kmx_param_info[i].def;
    kmx_gen_full(t, rng);
}
