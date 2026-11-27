#include "console.h"
#include "generated_assets.h"
#include "sfx.h"
#include "music.h"

typedef struct { uint32_t pal, pix; uint16_t w, h; } spr_t;
#define SPR(N) {N##_PALETTE_ADDR, N##_ADDR, N##_WIDTH, N##_HEIGHT}
typedef struct { spr_t s; int16_t x, y; } part_t;
#define PART(N) {SPR(N), N##_X, N##_Y}

static const part_t arena_parts[] = {
    PART(ARENA_P0), PART(ARENA_P1), PART(ARENA_P2),
    PART(ARENA_P3), PART(ARENA_P4), PART(ARENA_P5),
};

static const part_t space_parts[] = {
    PART(BG_SPACE_P0), PART(BG_SPACE_P1), PART(BG_SPACE_P2),
    PART(BG_SPACE_P3), PART(BG_SPACE_P4), PART(BG_SPACE_P5),
};

static const spr_t spr_ball = SPR(BALL), spr_ball_fast = SPR(BALL_FAST);
static const spr_t spr_paddle[2][3] = {
    {SPR(PADDLE_P1), SPR(PADDLE_P1_BIG), SPR(PADDLE_P1_SMALL)},
    {SPR(PADDLE_P2), SPR(PADDLE_P2_BIG), SPR(PADDLE_P2_SMALL)},
};
static const spr_t spr_impact[3] = {SPR(IMPACT_0), SPR(IMPACT_1), SPR(IMPACT_2)};
static const spr_t spr_trail[2] = {SPR(TRAIL_0), SPR(TRAIL_1)};
static const spr_t spr_mystery[4] = {SPR(MYSTERY_0), SPR(MYSTERY_1), SPR(MYSTERY_2), SPR(MYSTERY_3)};
static const spr_t spr_power[5] = {SPR(PW_SPEED), SPR(PW_GROW), SPR(PW_SHRINK), SPR(PW_FREEZE), SPR(PW_INVERT)};
static const spr_t spr_frozen = SPR(FROZEN);
static const spr_t spr_collect[3] = {SPR(COLLECT_0), SPR(COLLECT_1), SPR(COLLECT_2)};
static const spr_t spr_lights[2] = {SPR(LIGHTS_0), SPR(LIGHTS_1)};
static const spr_t spr_panel[2] = {SPR(SCORE_P1), SPR(SCORE_P2)};
static const spr_t spr_digit[10] = {
    SPR(DIGIT_0), SPR(DIGIT_1), SPR(DIGIT_2), SPR(DIGIT_3), SPR(DIGIT_4),
    SPR(DIGIT_5), SPR(DIGIT_6), SPR(DIGIT_7), SPR(DIGIT_8), SPR(DIGIT_9),
};
static const spr_t spr_logo = SPR(LOGO), spr_trophy = SPR(TROPHY);

static uint32_t fb;

static void draw(const spr_t *s, int x, int y, uint32_t flip_x) {
    load_pallet_from_sdram(s->pal);
    copy_sprite_from_sdram_to_buffer(s->pix, (uint32_t)s->w * s->h, 0);
    render_sprite(1, fb, s->w, s->h, x, y, flip_x, 0);
}

static void draw_parts(const part_t *p, int n) {
    for (int i = 0; i < n; i++) draw(&p[i].s, p[i].x, p[i].y, 0);
}

#define ARENA_TOP     27
#define ARENA_BOTTOM  177
#define ARENA_LEFT    3
#define ARENA_RIGHT   317
#define PADDLE_X0     12
#define PADDLE_X1     300
#define PADDLE_W      8
#define BALL_SIZE     8
#define WIN_SCORE     5

#define FP 4
#define TO_FP(v) ((int32_t)(v) << FP)
#define FROM_FP(v) ((int32_t)(v) >> FP)

#define BALL_SPEED_START 15
#define BALL_SPEED_MAX   28
#define PADDLE_SPEED     26
#define AI_SPEED         17

#define T_FAST     600
#define T_SIZE     800
#define T_FREEZE   200
#define T_INVERT   500
#define T_BOX_WAIT 450
#define T_POWER_DELAY 22

enum { PW_SPEED, PW_GROW, PW_SHRINK, PW_FREEZE, PW_INVERT, PW_COUNT };
enum { ST_TITLE, ST_SERVE, ST_PLAY, ST_POINT, ST_VICTORY };

typedef struct {
    int32_t y;
    uint8_t score;
    uint8_t human;
    int16_t big, small, frozen, inverted;
    int8_t icon;
    int16_t icon_t;
} player_t;

static player_t pl[2];
static int32_t bx, by, bvx, bvy, bspeed;
static int16_t fast_t;
static uint8_t state, winner;
static int16_t state_t;
static uint32_t ticks;

static uint8_t box_on;
static int16_t box_x, box_y, box_wait;

static int16_t impact_x, impact_y, impact_t = -1;
static int16_t collect_x, collect_y, collect_t = -1;
static int16_t power_sound_t = -1;

static uint32_t rng_state = 0x1234567u;
static uint32_t rnd(void) {
    uint32_t x = rng_state ? rng_state : 0x9E3779B9u;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    return rng_state = x;
}

static int paddle_h(int p) {
    if (pl[p].big && !pl[p].small) return 60;
    if (pl[p].small && !pl[p].big) return 24;
    return 40;
}
static int paddle_kind(int p) {
    int h = paddle_h(p);
    return h == 60 ? 1 : h == 24 ? 2 : 0;
}
static int paddle_x(int p) { return p ? PADDLE_X1 : PADDLE_X0; }

static void clamp_paddle(int p) {
    int32_t min = TO_FP(ARENA_TOP), max = TO_FP(ARENA_BOTTOM - paddle_h(p));
    if (pl[p].y < min) pl[p].y = min;
    if (pl[p].y > max) pl[p].y = max;
}

static void resize_paddle(int p, int old_h) {
    pl[p].y += TO_FP(old_h - paddle_h(p)) >> 1;
    clamp_paddle(p);
}

static void serve(int toward) {
    bx = TO_FP(160 - BALL_SIZE / 2);
    by = TO_FP((ARENA_TOP + ARENA_BOTTOM) / 2 - BALL_SIZE / 2);
    bspeed = BALL_SPEED_START;
    bvx = toward ? bspeed : -bspeed;
    bvy = (int32_t)(rnd() % 15u) - 7;
}

static void reset_match(void) {
    for (int p = 0; p < 2; p++) {
        pl[p].score = 0;
        pl[p].big = pl[p].small = pl[p].frozen = pl[p].inverted = 0;
        pl[p].icon = -1; pl[p].icon_t = 0;
        pl[p].y = TO_FP((ARENA_TOP + ARENA_BOTTOM) / 2 - 20);
    }
    pl[1].human = 0;
    fast_t = 0; box_on = 0; box_wait = T_BOX_WAIT;
    impact_t = collect_t = power_sound_t = -1;
    serve(rnd() & 1u);
}

static void spawn_impact(int x, int y) { impact_x = x - 8; impact_y = y - 8; impact_t = 0; }

static void apply_power(int owner, int power) {
    int opp = owner ^ 1;
    int h0 = paddle_h(owner), h1 = paddle_h(opp);
    switch (power) {
    case PW_SPEED: fast_t = T_FAST; break;
    case PW_GROW: pl[owner].big = T_SIZE; break;
    case PW_SHRINK: pl[opp].small = T_SIZE; break;
    case PW_FREEZE: pl[opp].frozen = T_FREEZE; break;
    case PW_INVERT: pl[opp].inverted = T_INVERT; break;
    }
    resize_paddle(owner, h0);
    resize_paddle(opp, h1);
    pl[owner].icon = (int8_t)power;
    pl[owner].icon_t = power == PW_FREEZE ? T_FREEZE : power == PW_INVERT ? T_INVERT
                     : power == PW_SPEED ? T_FAST : T_SIZE;
    power_sound_t = T_POWER_DELAY;
}

static uint32_t buttons, prev_buttons;
#define PRESSED(m) (m(buttons))
#define JUST(m) (m(buttons) && !m(prev_buttons))

static void move_paddle(int p, int dir) {
    if (pl[p].frozen) return;
    if (pl[p].inverted) dir = -dir;
    pl[p].y += dir * PADDLE_SPEED;
    clamp_paddle(p);
}

static void ai_paddle(void) {
    player_t *q = &pl[1];
    if (q->frozen) return;
    int32_t center = q->y + TO_FP(paddle_h(1) / 2);
    int32_t target = bvx > 0 ? by + TO_FP(BALL_SIZE / 2) : TO_FP((ARENA_TOP + ARENA_BOTTOM) / 2);
    int32_t d = target - center;
    int32_t dead = TO_FP(6);
    int dir = d > dead ? 1 : d < -dead ? -1 : 0;
    if (q->inverted) dir = -dir;
    q->y += dir * AI_SPEED;
    clamp_paddle(1);
}

static void tick_timers(void) {
    for (int p = 0; p < 2; p++) {
        player_t *q = &pl[p];
        if (q->big && !--q->big) resize_paddle(p, 60);
        if (q->small && !--q->small) resize_paddle(p, 24);
        if (q->frozen) q->frozen--;
        if (q->inverted) q->inverted--;
        if (q->icon_t && !--q->icon_t) q->icon = -1;
    }
    if (fast_t) fast_t--;
    if (power_sound_t >= 0 && !power_sound_t--) { sfx_power(); power_sound_t = -1; }
}

static int overlap(int ax, int ay, int aw, int ah, int cx, int cy, int cw, int ch) {
    return ax < cx + cw && ax + aw > cx && ay < cy + ch && ay + ah > cy;
}

static void ball_step(void) {
    int32_t vx = bvx, vy = bvy;
    if (fast_t) { vx += vx >> 1; vy += vy >> 1; }
    bx += vx; by += vy;

    if (by < TO_FP(ARENA_TOP)) {
        by = TO_FP(ARENA_TOP); bvy = -bvy;
        sfx_wall(); spawn_impact(FROM_FP(bx) + 4, ARENA_TOP);
    } else if (by > TO_FP(ARENA_BOTTOM - BALL_SIZE)) {
        by = TO_FP(ARENA_BOTTOM - BALL_SIZE); bvy = -bvy;
        sfx_wall(); spawn_impact(FROM_FP(bx) + 4, ARENA_BOTTOM);
    }

    int x = FROM_FP(bx), y = FROM_FP(by);
    for (int p = 0; p < 2; p++) {
        int px = paddle_x(p), py = FROM_FP(pl[p].y), ph = paddle_h(p);
        int toward = p ? bvx > 0 : bvx < 0;
        if (toward && overlap(x, y, BALL_SIZE, BALL_SIZE, px, py, PADDLE_W, ph)) {
            int32_t off = (y + BALL_SIZE / 2) - (py + ph / 2);
            int32_t half = ph / 2 + BALL_SIZE / 2;
            if (bspeed < BALL_SPEED_MAX) bspeed++;
            bvx = p ? -bspeed : bspeed;
            bvy = (off * 20) / half;
            if (bvy == 0) bvy = (rnd() & 1u) ? 1 : -1;
            bx = TO_FP(p ? px - BALL_SIZE : px + PADDLE_W);
            sfx_paddle((uint8_t)p);
            spawn_impact(p ? px : px + PADDLE_W, y + BALL_SIZE / 2);
        }
    }

    if (box_on && overlap(x, y, BALL_SIZE, BALL_SIZE, box_x, box_y, 16, 16)) {
        int owner = bvx > 0 ? 0 : 1;
        box_on = 0; box_wait = T_BOX_WAIT;
        collect_x = box_x - 4; collect_y = box_y - 4; collect_t = 0;
        sfx_collect();
        apply_power(owner, (int)(rnd() % PW_COUNT));
    }

    if (x < ARENA_LEFT - BALL_SIZE || x > ARENA_RIGHT) {
        int scorer = x > ARENA_RIGHT ? 0 : 1;
        pl[scorer].score++;
        fast_t = 0;
        if (pl[scorer].score >= WIN_SCORE) {
            winner = (uint8_t)scorer; state = ST_VICTORY; state_t = 0;
            sfx_victory();
            sfx_music(0);
        } else {
            state = ST_POINT; state_t = 0;
            winner = (uint8_t)scorer;
            sfx_score();
        }
    }
}

static void box_logic(void) {
    if (box_on || --box_wait > 0) return;
    box_on = 1;
    box_x = (int16_t)(120 + rnd() % 64u);
    box_y = (int16_t)(ARENA_TOP + 10 + rnd() % (uint32_t)(ARENA_BOTTOM - ARENA_TOP - 36));
}

static void game_tick(void) {
    ticks++;
    if (impact_t >= 0 && ++impact_t >= 15) impact_t = -1;
    if (collect_t >= 0 && ++collect_t >= 24) collect_t = -1;

    switch (state) {
    case ST_TITLE:

        bx += bvx; by += bvy;
        if (bx < TO_FP(4) || bx > TO_FP(308)) bvx = -bvx;
        if (by < TO_FP(4) || by > TO_FP(168)) bvy = -bvy;
        return;
    case ST_SERVE:
        if (++state_t >= 60) state = ST_PLAY;
        break;
    case ST_POINT:
        tick_timers();
        if (++state_t >= 100) { serve(winner ^ 1); state = ST_SERVE; state_t = 0; }
        return;
    case ST_VICTORY:
        if (state_t < 10000) state_t++;
        return;
    }

    if (PRESSED(BUTTON_UP_PRESSED)) move_paddle(0, -1);
    else if (PRESSED(BUTTON_DOWN_PRESSED)) move_paddle(0, 1);

    if (PRESSED(BUTTON_TRIANGLE_PRESSED)) pl[1].human = 1;
    if (pl[1].human) {
        if (PRESSED(BUTTON_TRIANGLE_PRESSED)) move_paddle(1, -1);
        else if (PRESSED(BUTTON_X_PRESSED)) move_paddle(1, 1);
    } else {
        ai_paddle();
    }

    tick_timers();
    if (state == ST_PLAY) {
        box_logic();
        ball_step();
    }
}

static void draw_hud(void) {
    for (int p = 0; p < 2; p++) {
        int x = p ? 252 : 4;
        draw(&spr_panel[p], x, 0, 0);
        draw(&spr_digit[pl[p].score % 10u], x + 44, 6, 0);
        if (pl[p].icon >= 0 && (pl[p].icon_t > 100 || (ticks & 16u)))
            draw(&spr_power[pl[p].icon], p ? 228 : 76, 4, 0);
    }
    const spr_t *l = &spr_lights[(ticks >> 5) & 1u];
    draw(l, 112, 8, 0);
    draw(l, 136, 8, 0);
    draw(&spr_lights[((ticks >> 5) + 1u) & 1u], 168, 8, 0);
    draw(&spr_lights[((ticks >> 5) + 1u) & 1u], 192, 8, 0);
}

static void draw_paddles(void) {
    for (int p = 0; p < 2; p++) {
        int x = paddle_x(p), y = FROM_FP(pl[p].y);
        draw(&spr_paddle[p][paddle_kind(p)], x, y, 0);
        if (pl[p].frozen)
            draw(&spr_frozen, x - 2, y + paddle_h(p) / 2 - 22, 0);
    }
}

static void draw_effects(void) {
    if (box_on) draw(&spr_mystery[(ticks >> 3) & 3u], box_x, box_y, 0);
    if (collect_t >= 0) draw(&spr_collect[collect_t >> 3], collect_x, collect_y, 0);
    if (impact_t >= 0) draw(&spr_impact[impact_t / 5], impact_x, impact_y, 0);
}

static void draw_ball(void) {
    int x = FROM_FP(bx), y = FROM_FP(by);
    if (fast_t) {
        const spr_t *t = &spr_trail[(ticks >> 2) & 1u];
        if (bvx > 0) draw(t, x - 12, y, 0);
        else draw(t, x + 4, y, 1);
        draw(&spr_ball_fast, x, y, 0);
    } else {
        draw(&spr_ball, x, y, 0);
    }
}

static void render(void) {
    switch (state) {
    case ST_TITLE:
        draw_parts(space_parts, 6);
        draw(&spr_ball, FROM_FP(bx), FROM_FP(by), 0);
        draw(&spr_logo, 100, 50, 0);
        draw(&spr_mystery[(ticks >> 3) & 3u], 152, 104, 0);
        if (ticks & 32u) {
            draw(&spr_lights[0], 128, 128, 0);
            draw(&spr_lights[1], 176, 128, 0);
        }
        break;
    case ST_VICTORY:
        draw_parts(arena_parts, 6);
        draw_hud();
        draw(&spr_trophy, 144, 64, 0);
        draw(&spr_panel[winner], 128, 104, 0);
        draw(&spr_digit[pl[winner].score % 10u], 128 + 44, 110, 0);
        draw(&spr_collect[(ticks >> 3) % 3u], winner ? 196 : 100, 70, 0);
        draw(&spr_impact[(ticks >> 3) % 3u], winner ? 104 : 200, 74, 0);
        break;
    default:
        draw_parts(arena_parts, 6);
        draw_hud();
        draw_effects();
        draw_paddles();
        if (state != ST_POINT) draw_ball();
        break;
    }
}

int main(void) {
    static const uint32_t buffers[2] = {0xA080, 0x18180};
    uint32_t buf = 0;

    sfx_init();
    sfx_music(&music_titulo);
    clear_collision();
    ppu_finished_all_operations();

    state = ST_TITLE;
    bx = TO_FP(40); by = TO_FP(30); bvx = 14; bvy = 9;

    uint32_t last = get_time();
    for (;;) {
        uint32_t now = get_time();
        uint32_t steps = now - last;
        last = now;
        if (steps > 5u) steps = 5u;

        prev_buttons = buttons;
        buttons = get_ps2_controller_state();
        rng_state ^= now;

        if (state == ST_TITLE && JUST(BUTTON_X_PRESSED)) {
            reset_match();
            state = ST_SERVE; state_t = 0;
            sfx_start();
            sfx_music(&music_partida);
        } else if (state == ST_VICTORY && state_t > 150 && JUST(BUTTON_X_PRESSED)) {
            state = ST_TITLE;
            bx = TO_FP(40); by = TO_FP(30); bvx = 14; bvy = 9;
            sfx_music(&music_titulo);
        }

        sfx_update(now * 10u);
        while (steps--) game_tick();

        fb = buffers[buf];
        render();
        ppu_finished_all_operations();
        set_frame_buffer(fb, 0);
        buf ^= 1u;
    }
}
