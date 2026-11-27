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

static const rp_note_t collect_notes[] = {
    N(C6, 0, C5, 1), N(E6, 0, E5, 1), N(G6, 0, G5, 1), N(C7, 0, C6, 1),
};

static const rp_note_t power_notes[] = {
    N(G5, D5, G4, 1), N(A5, E5, A4, 1), N(B5, F5, G4, 1), N(D6, G5, C5, 1), N(G6, B5, G4, 1),
};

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
static const rp_pattern_t pat_collect = {collect_notes, COUNT(collect_notes)};
static const rp_pattern_t pat_power = {power_notes, COUNT(power_notes)};
static const rp_pattern_t pat_score = {score_notes, COUNT(score_notes)};
static const rp_pattern_t pat_start = {start_notes, COUNT(start_notes)};
static const rp_pattern_t pat_victory = {victory_notes, COUNT(victory_notes)};
static const uint8_t order0[] = {0};

static const rp_song_t song_collect = {&pat_collect, 1, order0, 1, 300, 0};
static const rp_song_t song_power = {&pat_power, 1, order0, 1, 300, 0};
static const rp_song_t song_score = {&pat_score, 1, order0, 1, 300, 0};
static const rp_song_t song_start = {&pat_start, 1, order0, 1, 300, 0};
static const rp_song_t song_victory = {&pat_victory, 1, order0, 1, 300, 0};

static void play(const rp_song_t *s) {
    riscplay_audio_play_song(s);
    riscplay_audio_update_ms(0);
}

void sfx_init(void) {
    riscplay_audio_init();
    riscplay_audio_all_off();
}

void sfx_update(uint32_t now_ms) { riscplay_audio_update_time(now_ms); }

void sfx_paddle(uint8_t player) {
    riscplay_audio_sfx_tone(player ? 988 : 784, 60, 13);
}

void sfx_wall(void) { riscplay_audio_sfx_tone(392, 40, 10); }
void sfx_collect(void) { play(&song_collect); }
void sfx_power(void) { play(&song_power); }
void sfx_start(void) { play(&song_start); }
void sfx_score(void) { play(&song_score); }
void sfx_victory(void) { play(&song_victory); }
