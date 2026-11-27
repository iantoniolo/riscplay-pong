#include "sfx.h"
#include "riscplay_audio.h"

#define C5 523
#define D5 587
#define E5 659
#define F5 698
#define G5 784
#define A5 880
#define B5 988
#define C6 1047
#define D6 1175
#define E6 1319
#define G6 1568
#define C7 2093
#define C4 262
#define E4 330
#define G4 392
#define A4 440
#define F4 349
#define C3 131
#define G3 196

#define N(a, b, c, u) {{(a), (b), (c)}, 0, (u)}

static const rp_note_t score_notes[] = {
    N(E6, C6, C5, 2), N(C6, G5, G4, 2), N(G6, E6, C5, 3),
};

static const rp_note_t start_notes[] = {
    N(C5, 0, C4, 2), N(0, 0, 0, 1),
    N(C5, 0, C4, 2), N(0, 0, 0, 1),
    N(C6, G5, C4, 6),
};

static const rp_note_t victory_notes[] = {
    N(G5, E5, C4, 2), N(C6, G5, E4, 2), N(E6, C6, G4, 2), N(G6, E6, C4, 4),
    N(E6, C6, G4, 2), N(G6, E6, C4, 6),
    N(F5, A5, F4, 2), N(A5, C6, F4, 2), N(C6, F5, F4, 2),
    N(C7, G6, C3, 6),
};

#define COUNT(a) ((uint16_t)(sizeof(a) / sizeof((a)[0])))
static const rp_pattern_t pat_score = {score_notes, COUNT(score_notes)};
static const rp_pattern_t pat_start = {start_notes, COUNT(start_notes)};
static const rp_pattern_t pat_victory = {victory_notes, COUNT(victory_notes)};
static const uint8_t order0[] = {0};

static const rp_song_t song_score = {&pat_score, 1, order0, 1, 300, 0};
static const rp_song_t song_start = {&pat_start, 1, order0, 1, 300, 0};
static const rp_song_t song_victory = {&pat_victory, 1, order0, 1, 300, 0};

typedef struct {
    uint16_t hz;
    uint8_t ms;
} tone_t;

static const tone_t collect_tones[] = {{C6, 50}, {E6, 50}, {G6, 50}, {C7, 50}};
static const tone_t power_tones[] = {{G5, 50}, {A5, 50}, {B5, 50}, {D6, 50}, {G6, 50}};

#define PULSE2_VOLUME 7

static const rp_song_t *background;
static uint8_t jingle_playing;
static const tone_t *tones;
static uint8_t tone_count, tone_index;
static int32_t tone_left_ms;
static uint32_t last_ms;
static uint8_t has_last_ms, sfx_was_active;

static void start_song(const rp_song_t *s) {
    riscplay_audio_play_song(s);
    riscplay_audio_set_volume(RP_PULSE2, PULSE2_VOLUME);
    riscplay_audio_update_ms(0);
}

static void play_jingle(const rp_song_t *s) {
    tones = 0;
    jingle_playing = 1;
    start_song(s);
}

static void play_tones(const tone_t *t, uint8_t count) {
    tones = t;
    tone_count = count;
    tone_index = 0;
    tone_left_ms = t[0].ms;
    riscplay_audio_sfx_tone(t[0].hz, t[0].ms, 12);
}

void sfx_init(void) {
    riscplay_audio_init();
    riscplay_audio_all_off();
}

void sfx_music(const rp_song_t *song) {
    background = song;
    if (jingle_playing) return;
    if (song) start_song(song);
    else riscplay_audio_stop();
}

void sfx_update(uint32_t now_ms) {
    uint32_t elapsed = has_last_ms ? now_ms - last_ms : 0;
    last_ms = now_ms;
    has_last_ms = 1;
    riscplay_audio_update_time(now_ms);

    if (!riscplay_audio_is_playing()) {
        jingle_playing = 0;
        if (background) start_song(background);
    }

    if (tones) {
        tone_left_ms -= (int32_t)elapsed;
        if (tone_left_ms <= 0) {
            if (++tone_index < tone_count) {
                tone_left_ms += tones[tone_index].ms;
                riscplay_audio_sfx_tone(tones[tone_index].hz, tones[tone_index].ms, 12);
            } else {
                tones = 0;
            }
        }
    }

    uint8_t active = riscplay_audio_sfx_active();
    if (sfx_was_active && !active) riscplay_audio_set_volume(RP_PULSE2, PULSE2_VOLUME);
    sfx_was_active = active;
}

void sfx_paddle(uint8_t player) {
    tones = 0;
    riscplay_audio_sfx_tone(player ? 988 : 784, 60, 13);
}

void sfx_wall(void) {
    tones = 0;
    riscplay_audio_sfx_tone(392, 40, 10);
}

void sfx_collect(void) { play_tones(collect_tones, COUNT(collect_tones)); }
void sfx_power(void) { play_tones(power_tones, COUNT(power_tones)); }
void sfx_start(void) { play_jingle(&song_start); }
void sfx_score(void) { play_jingle(&song_score); }
void sfx_victory(void) { play_jingle(&song_victory); }
