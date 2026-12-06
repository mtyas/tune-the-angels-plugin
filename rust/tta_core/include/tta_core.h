/*
 * Tune the Angels core — C ABI over the CHIMERA vocal engine.
 * Copyright (c) 2026 Matthew Tyas. MIT License.
 * CHIMERA (c) 2026 Jameson Hodge, MIT License.
 *
 * Threading: functions marked [msg] allocate and must not run on the audio thread.
 * Angel functions not marked [msg] are real-time safe (no allocation, no locks).
 */
#pragma once
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct Angel TtaAngel;
typedef struct Lyrics TtaLyrics;
typedef struct Speech TtaSpeech;
typedef struct TtaVoice TtaVoice;

enum { TTA_MODE_VOWEL = 0, TTA_MODE_SING = 1, TTA_MODE_SPEAK = 2 };
enum { TTA_LANG_AUTO = 0, TTA_LANG_ENGLISH = 1, TTA_LANG_FRENCH = 2, TTA_LANG_TURKISH = 3, TTA_LANG_FINNISH = 4 };
enum { TTA_TELE_AREAS = 160 };

typedef struct TtaTune {
    double vowel, breath, purity, grace; /* 0..1 each */
    double glide;                        /* s */
    double sung_vibrato;                 /* cents */
} TtaTune;

typedef struct TtaTuneInfo {
    double vowel_health, breath_health, purity_health, grace_health, vocal_health, breath_trouble;
    int32_t vowel_label; /* 0 pinched nasal, 1 Oo, 2 Oh, 3 Ah, 4 Eh, 5 Ee, 6 grimace */
    int32_t hint;        /* 0 heavenly, 1 almost pure, 2 pinched nasal, 3 over-spread, 4 gasping,
                            5 over-blown, 6 raspy fry, 7 pinched throat, 8 drunken wobble */
    float artic[17];
} TtaTuneInfo;

typedef struct TtaSyllableInfo {
    uint32_t line, start, end; /* byte range in the source text */
    int32_t melisma, word_end;
    char text[64];
    char ipa[64];
} TtaSyllableInfo;

typedef struct TtaTelemetry {
    double f0, out_rms, level_rms, p_lung, voicing, gate, noise, velum_port, ph_len, or_len;
    int32_t sleeping, n_ph, n_or, mode;
    float artic[17];
    float areas[TTA_TELE_AREAS]; /* n_ph pharynx areas then n_or oral areas (cm^2) */
} TtaTelemetry;

void tta_init(void);
const char* tta_version(void);

/* text [msg] */
void tta_load_cmudict(const char* text, size_t len);
int32_t tta_cmudict_loaded(void);
TtaLyrics* tta_lyrics_new(const char* utf8, size_t len, int32_t lang);
void tta_lyrics_free(TtaLyrics*);
uint32_t tta_lyrics_count(const TtaLyrics*);
uint32_t tta_lyrics_line_count(const TtaLyrics*);
uint32_t tta_lyrics_line_start(const TtaLyrics*, uint32_t line);
int32_t tta_lyrics_syllable(const TtaLyrics*, uint32_t index, TtaSyllableInfo* out);
TtaSpeech* tta_speech_new(const char* utf8, size_t len, int32_t lang, double female, double child, double rate);
void tta_speech_free(TtaSpeech*);
uint32_t tta_speech_count(const TtaSpeech*);
double tta_speech_duration(const TtaSpeech*, uint32_t line);

/* tuning model (pure, any thread) */
void tta_compute_tune(double female, double child, const TtaTune*, TtaTuneInfo* out);

/* voices for body changes [msg] */
TtaVoice* tta_voice_prepare(double internal_rate, double female, double child);
void tta_voice_free(TtaVoice*);

/* angels */
TtaAngel* tta_angel_new(int32_t index, double host_rate, double internal_rate, double female, double child); /* [msg] */
void tta_angel_free(TtaAngel*);                                                                              /* [msg] */
void tta_angel_install_voice(TtaAngel*, TtaVoice* voice_in_old_out, double female, double child);
double tta_angel_internal_rate(const TtaAngel*);
void tta_angel_set_mode(TtaAngel*, int32_t mode);
void tta_angel_set_tune(TtaAngel*, const TtaTune*);
void tta_angel_set_lyrics(TtaAngel*, const TtaLyrics*); /* copies */
void tta_angel_set_speech(TtaAngel*, const TtaSpeech*); /* keeps the pointer */
void tta_angel_set_bend(TtaAngel*, double ratio);
void tta_angel_set_expression(TtaAngel*, double pressure_mul, double bright_add, double vibrato_add_cents);
void tta_angel_set_post(TtaAngel*, double lowpass_hz, double drive);
int32_t tta_angel_note_on(TtaAngel*, double midi, double velocity, double gate, int32_t syllable, int32_t legato);
void tta_angel_retarget(TtaAngel*, double from_midi, double to_midi);
void tta_angel_note_off(TtaAngel*, double midi, int32_t next_is_melisma);
int32_t tta_angel_is_melisma(const TtaAngel*, int32_t syllable);
void tta_angel_all_off(TtaAngel*, int32_t hard);
void tta_angel_render(TtaAngel*, float* out, size_t n);
int32_t tta_angel_is_active(const TtaAngel*);
void tta_angel_telemetry(TtaAngel*, TtaTelemetry* out);

#ifdef __cplusplus
}
#endif
