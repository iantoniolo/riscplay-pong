#ifndef PONG_SFX_H
#define PONG_SFX_H
#include <stdint.h>
#include "riscplay_audio.h"

void sfx_init(void);
void sfx_update(uint32_t now_ms);
void sfx_music(const rp_song_t *song);

void sfx_paddle(uint8_t player);
void sfx_wall(void);
void sfx_collect(void);
void sfx_power(void);
void sfx_start(void);
void sfx_score(void);
void sfx_victory(void);

#endif
