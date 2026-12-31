/* KEYMATRIX v1.0.0 - Rhythmic Chords, Stabs & DX7/FM Keyboards Engine Types (FM-1_755) */
#ifndef KMX_TYPES_H
#define KMX_TYPES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define KMX_MAGIC          0x31584D4Bu /* 'KMX1' */
#define KMX_FORMAT_VERSION 1u
#define KMX_MAX_BLOCK      256u
#define KMX_CTRL_BLOCK     8u

#define KMX_STEPS          64u
#define KMX_SLOTS          32u
#define KMX_UNDO_MAX       8u
#define KMX_POLY_VOICES    4u

/* Step Rhythm Flags */
#define KMX_RF_ON          0x01u
#define KMX_RF_ACCENT      0x02u
#define KMX_RF_TIE         0x04u

/* Step Melody/Voicing Flags */
#define KMX_MF_SLIDE       0x01u /* Chord strum / grace roll */
#define KMX_MF_VOICING_SH  1u    /* bits 1..3 = 0..7 chord voicing type */
#define KMX_MF_RAW_MIDI    0x80u /* Direct user-recorded MIDI note in oct field */

/* Track Content Origin (stored in track->reserved) */
#define KMX_ORIGIN_GEN      0u   /* [GEN] Generative */
#define KMX_ORIGIN_USER     1u   /* [USR] User-recorded (protected!) */
#define KMX_ORIGIN_INSPIRED 2u   /* [INS] Algo Inspire variation from User recording */

/* Keyboard Input Modes (toggled safely by holding EDIT 0.7s) */
#define KMX_KBD_CHOP        0u   /* 27 keys = Live Moon CHOP FX */
#define KMX_KBD_PLAY        1u   /* 27 keys = Play/Record/Step/Arp Keyboard */

typedef enum {
    KMX_PMODE_LIVE = 0,  /* Live Play + Quantized Overdub Loop Recording */
    KMX_PMODE_STEP,      /* Step-Sequencer Entry */
    KMX_PMODE_ARP_UP,    /* Arpeggiator Up */
    KMX_PMODE_ARP_DN,    /* Arpeggiator Down */
    KMX_PMODE_ARP_UD,    /* Arpeggiator Up-Down */
    KMX_PMODE_ARP_RND,   /* Arpeggiator Random */
    KMX_PMODE_COUNT
} kmx_play_mode_t;

typedef enum {
    /* Page 0: GLOBAL */
    AP_BPM = 0,     /* 70..165 BPM */
    AP_SWING,       /* 50..75 % */
    AP_LENGTH,      /* 0..3 -> 8, 16, 32, 64 steps */
    AP_COMPLEXITY,  /* 0..11 -> 12 Chord/Stab Comping Styles! */
    /* Page 1: ENVELOPE */
    AP_ENV_A,
    AP_ENV_D,
    AP_ENV_S,
    AP_ENV_R,
    /* Page 2: ASPECT */
    AP_WAVE,        /* 0..100 Model: Rhodes -> Wurli -> 90s Piano -> Dub Stab -> Clav */
    AP_CONTOUR,     /* 0..100 Tine / Hammer / Bite */
    AP_WARM,        /* 0..100 Stereo Tremolo / Chorus */
    AP_SATUR,       /* 0..100 Amp Warmth */
    /* Page 3: PATTERN */
    AP_DENSITY,     /* 15..100 % */
    AP_RANGE,       /* 0..5 Voicing Richness */
    AP_SLIDE,       /* 0..100 % Chord Strum */
    AP_CHAOS,       /* 0..100 % Syncopation & Substitutions */
    /* Page 4: AUDIO */
    AP_COMP,
    AP_DIST,
    AP_REVERB,
    AP_DELAY,
    /* 6 Live PLAY Knobs */
    AP_CUTOFF,
    AP_RESO,
    AP_ENVMOD,
    AP_DECAY,
    AP_TUNE,
    AP_ACCENT,
    AP_COUNT
} kmx_acid_param_t;

typedef enum {
    PG_GLOBAL = 0,
    PG_ENVELOPE,
    PG_ASPECT,
    PG_PATTERN,
    PG_AUDIO,
    PG_COUNT
} kmx_param_page_t;

#define KMX_STYLE_COUNT 12u
#define KMX_SC_COUNT    6u

typedef struct {
    uint8_t r_flags;
    uint8_t gate;
    int8_t  degree;
    int8_t  oct;
    uint8_t m_flags;
} kmx_step_t;

typedef struct {
    uint8_t    used;
    uint8_t    root;
    uint8_t    scale;
    uint8_t    reserved; /* KMX_ORIGIN_GEN / USER / INSPIRED */
    int16_t    p[AP_COUNT];
    kmx_step_t steps[KMX_STEPS];
} kmx_track_t;

typedef struct {
    uint32_t    magic;
    uint8_t     active_slot;
    uint8_t     speaker_mode;
    uint8_t     midi_ch;
    uint8_t     reserved;
    kmx_track_t slots[KMX_SLOTS];
} kmx_save_t;

typedef struct {
    const char *name;
    int16_t     min;
    int16_t     max;
    int16_t     def;
} kmx_param_info_t;

extern const kmx_param_info_t kmx_param_info[AP_COUNT];

#endif
