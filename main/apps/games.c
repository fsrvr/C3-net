#include "app.h"
#include "config.h"
#include "display/ssd1306.h"
#include "ui/ui.h"
#include "esp_timer.h"
#include "esp_random.h"
#include <stdio.h>
#include <string.h>
#include <math.h>

typedef enum {
    G_FLAPPY = 0,
    G_PONG,
    G_SNAKE,
    G_DINO,
    G_COUNT,
} game_id_t;

static const char *const s_names[G_COUNT] = {
    "Flappy", "Pong", "Snake", "Dino Run",
};

enum { VIEW_MENU, VIEW_PLAY, VIEW_OVER };

static int s_view;
static int s_sel;
static int s_game;
static int s_score;
static bool s_won;
static int64_t s_last_ms;
static bool s_exit;

static int s_hold;
static int64_t s_hold_next;

static float fl_y, fl_vy, fl_pipe_x;
static int fl_gap_y, fl_gap_h;

static float po_bx, po_by, po_vx, po_vy, po_py, po_ai, po_ai_off;
static int po_s, po_ai_s;

static uint8_t sn_x[64], sn_y[64];
static int sn_len, sn_dir, sn_food_x, sn_food_y;
static int64_t sn_acc;
static int sn_step;
static bool sn_turned;

static float di_y, di_vy;
static bool di_air;
static float di_ox[3], di_oy[3], di_ow[3], di_oh[3];
static float di_speed, di_spawn;
static int di_frames;

static float clampf(float v, float lo, float hi)
{
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static int rand_range(int lo, int hi)
{
    return lo + (int)(esp_random() % (uint32_t)(hi - lo + 1));
}

static int64_t now_ms(void)
{
    return esp_timer_get_time() / 1000;
}

static void draw_menu(void)
{
    ssd1306_clear();
    ui_header("Games");
    for (int i = 0; i < G_COUNT; i++) {
        int y = 13 + i * 9;
        if (i == s_sel) {
            ui_fill_round_rect(0, y - 1, OLED_WIDTH, 9);
            ssd1306_draw_text(4, y, s_names[i], false);
        } else {
            ssd1306_draw_text(4, y, s_names[i], true);
        }
    }
    ui_footer_back("OK:play");
    ssd1306_flush();
}

static void draw_over(void)
{
    char buf[16];
    ssd1306_clear();
    ui_header(s_names[s_game]);
    ui_center(14, s_won ? "YOU WIN" : "GAME OVER");
    snprintf(buf, sizeof(buf), "%d", s_score);
    ui_big_center(25, buf);
    ui_center(43, "SCORE");
    ui_footer("UP:retry DN:menu OK:exit");
    ssd1306_flush();
}

static void over(bool won)
{
    s_won = won;
    s_view = VIEW_OVER;
    s_hold = 0;
    draw_over();
}

static void init_flappy(void)
{
    fl_y = 26;
    fl_vy = 0;
    fl_pipe_x = 136;
    fl_gap_y = rand_range(14, 22);
    fl_gap_h = rand_range(24, 30);
    s_score = 0;
}

static void draw_flappy(void)
{
    char title[24];
    snprintf(title, sizeof(title), "Flappy %d", s_score);
    ui_header(title);
    ssd1306_fill_rect(0, 52, OLED_WIDTH, 1, true);
    int top_h = fl_gap_y - 12;
    int bot_y = fl_gap_y + fl_gap_h;
    if (top_h > 0) {
        ssd1306_fill_rect((int)fl_pipe_x, 12, 10, top_h, true);
    }
    if (bot_y < 52) {
        ssd1306_fill_rect((int)fl_pipe_x, bot_y, 10, 52 - bot_y, true);
    }
    ui_fill_round_rect(20, (int)fl_y, 8, 6);
    ssd1306_fill_rect(28, (int)fl_y + 2, 2, 2, true);
}

static void update_flappy(float f)
{
    fl_vy += 0.38f * f;
    fl_y += fl_vy * f;
    fl_pipe_x -= 1.4f * f;
    if (fl_pipe_x < -12) {
        fl_pipe_x = 136;
        fl_gap_y = rand_range(14, 22);
        fl_gap_h = rand_range(24, 30);
        s_score++;
    }
    if (fl_y < 12) {
        fl_y = 12;
        if (fl_vy < 0) fl_vy = 0;
    }
    if (fl_y + 6 > 52) {
        over(false);
        return;
    }
    if (fl_pipe_x < 28 && fl_pipe_x + 10 > 20) {
        if (fl_y < fl_gap_y || fl_y + 6 > fl_gap_y + fl_gap_h) {
            over(false);
        }
    }
}

static void init_pong(void)
{
    po_bx = 64;
    po_by = 32;
    po_vx = 2.0f;
    po_vy = 1.3f;
    po_py = 22;
    po_ai = 22;
    po_ai_off = (float)rand_range(-5, 5);
    po_s = 0;
    po_ai_s = 0;
}

static void reset_pong_ball(bool to_player)
{
    po_bx = 64;
    po_by = rand_range(20, 44);
    po_vx = to_player ? -2.0f : 2.0f;
    po_vy = ((esp_random() & 1) ? 1.3f : -1.3f);
    po_ai_off = (float)rand_range(-5, 5);
}

static void draw_pong(void)
{
    char buf[8];
    ui_header("Pong");
    for (int y = 14; y < 52; y += 6) {
        ssd1306_fill_rect(63, y, 1, 3, true);
    }
    ssd1306_fill_rect(6, (int)po_py, 3, 10, true);
    ssd1306_fill_rect(119, (int)po_ai, 3, 12, true);
    ui_fill_round_rect((int)po_bx, (int)po_by, 4, 4);
    snprintf(buf, sizeof(buf), "%d", po_s);
    ui_text(44, 2, buf);
    snprintf(buf, sizeof(buf), "%d", po_ai_s);
    ui_text(80, 2, buf);
}

static void update_pong(float f)
{
    po_bx += po_vx * f;
    po_by += po_vy * f;
    if (po_by < 12) { po_by = 12; po_vy = -po_vy; }
    if (po_by > 48) { po_by = 48; po_vy = -po_vy; }

    float ai_target = po_by + po_ai_off;
    float ai_speed = 2.0f + po_s * 0.15f;
    if (ai_speed > 3.2f) ai_speed = 3.2f;
    if (po_ai + 6 < ai_target) po_ai += ai_speed * f;
    else if (po_ai + 6 > ai_target) po_ai -= ai_speed * f;
    po_ai = clampf(po_ai, 12, 40);

    if (po_vx < 0 && po_bx <= 10 && po_bx + 4 >= 6 &&
        po_by + 4 >= po_py && po_by <= po_py + 10) {
        po_vx = fminf(fabsf(po_vx) + 0.12f, 3.8f);
        po_vy = clampf(po_vy + (po_by + 2 - (po_py + 5)) * 0.12f, -2.6f, 2.6f);
        po_bx = 10;
    } else if (po_bx < 2) {
        po_ai_s++;
        if (po_ai_s >= 5) { s_score = po_s; over(false); return; }
        reset_pong_ball(false);
        return;
    }

    if (po_vx > 0 && po_bx + 4 >= 119 && po_bx <= 121 &&
        po_by + 4 >= po_ai && po_by <= po_ai + 12) {
        po_vx = -fminf(fabsf(po_vx) + 0.12f, 3.8f);
        po_vy = clampf(po_vy + (po_by + 2 - (po_ai + 6)) * 0.08f, -2.6f, 2.6f);
        po_bx = 115;
    } else if (po_bx > 124) {
        po_s++;
        if (po_s >= 5) { s_score = po_s; over(true); return; }
        reset_pong_ball(true);
    }
}

static void place_snake_food(void)
{
    for (int tries = 0; tries < 100; tries++) {
        sn_food_x = (int)(esp_random() % 32);
        sn_food_y = (int)(esp_random() % 10);
        bool hit = false;
        for (int i = 0; i < sn_len; i++) {
            if (sn_x[i] == sn_food_x && sn_y[i] == sn_food_y) { hit = true; break; }
        }
        if (!hit) return;
    }
}

static void init_snake(void)
{
    sn_len = 3;
    sn_x[0] = 8; sn_y[0] = 5;
    sn_x[1] = 7; sn_y[1] = 5;
    sn_x[2] = 6; sn_y[2] = 5;
    sn_dir = 0;
    sn_step = 180;
    sn_acc = 0;
    sn_turned = false;
    s_score = 0;
    place_snake_food();
}

static void draw_snake(void)
{
    char title[24];
    snprintf(title, sizeof(title), "Snake %d", s_score);
    ui_header(title);
    for (int i = 0; i < sn_len; i++) {
        ui_fill_round_rect(sn_x[i] * 4, 12 + sn_y[i] * 4, 3, 3);
    }
    ssd1306_fill_rect(sn_food_x * 4, 12 + sn_food_y * 4, 3, 3, true);
}

static void update_snake(int64_t dt)
{
    sn_acc += dt;
    if (sn_acc < sn_step) return;
    sn_acc -= sn_step;
    if (sn_acc > sn_step) sn_acc = 0;
    static const int dx[4] = {1, 0, -1, 0};
    static const int dy[4] = {0, 1, 0, -1};
    int nx = sn_x[0] + dx[sn_dir];
    int ny = sn_y[0] + dy[sn_dir];
    if (nx < 0 || nx >= 32 || ny < 0 || ny >= 10) { over(false); return; }
    bool eat = (nx == sn_food_x && ny == sn_food_y);
    int check_len = eat ? sn_len : sn_len - 1;
    for (int i = 0; i < check_len; i++) {
        if (sn_x[i] == nx && sn_y[i] == ny) { over(false); return; }
    }
    if (eat) {
        if (sn_len < 64) {
            sn_x[sn_len] = sn_x[sn_len - 1];
            sn_y[sn_len] = sn_y[sn_len - 1];
            sn_len++;
        }
        s_score++;
        sn_step = 180 - s_score * 5;
        if (sn_step < 70) sn_step = 70;
        place_snake_food();
    }
    for (int i = sn_len - 1; i > 0; i--) {
        sn_x[i] = sn_x[i - 1];
        sn_y[i] = sn_y[i - 1];
    }
    sn_x[0] = (uint8_t)nx;
    sn_y[0] = (uint8_t)ny;
    sn_turned = false;
}

static void init_dino(void)
{
    di_y = 42;
    di_vy = 0;
    di_air = false;
    di_speed = 2.0f;
    di_spawn = 900;
    di_frames = 0;
    s_score = 0;
    for (int i = 0; i < 3; i++) {
        di_ox[i] = -100;
        di_oy[i] = 0;
        di_ow[i] = 0;
        di_oh[i] = 0;
    }
}

static void spawn_dino_obstacle(void)
{
    for (int i = 0; i < 3; i++) {
        if (di_ox[i] < -20) {
            if (esp_random() & 1) {
                di_ox[i] = 128;
                di_oh[i] = (float)rand_range(8, 14);
                di_oy[i] = 52 - di_oh[i];
                di_ow[i] = 6;
            } else {
                di_ox[i] = 128;
                di_oy[i] = (float)rand_range(37, 39);
                di_oh[i] = 6;
                di_ow[i] = 8;
            }
            return;
        }
    }
}

static bool dino_ducking(void)
{
    return s_hold == 2 && !di_air;
}

static void draw_dino(void)
{
    char title[24];
    snprintf(title, sizeof(title), "Dino %d", s_score);
    ui_header(title);
    ssd1306_fill_rect(0, 52, OLED_WIDTH, 1, true);
    if (dino_ducking()) {
        ui_fill_round_rect(12, (int)di_y + 4, 11, 6);
    } else {
        ui_fill_round_rect(12, (int)di_y, 8, 10);
    }
    for (int i = 0; i < 3; i++) {
        if (di_ox[i] > -20) {
            ui_fill_round_rect((int)di_ox[i], (int)di_oy[i], (int)di_ow[i], (int)di_oh[i]);
        }
    }
}

static void update_dino(float f)
{
    di_vy += 0.5f * f;
    di_y += di_vy * f;
    if (di_y >= 42) {
        di_y = 42;
        di_vy = 0;
        di_air = false;
    }
    di_speed = 2.0f + s_score * 0.006f;
    if (di_speed > 4.2f) di_speed = 4.2f;
    di_frames++;
    if (di_frames % 12 == 0) s_score++;

    di_spawn -= f * 50.0f;
    if (di_spawn <= 0) {
        spawn_dino_obstacle();
        di_spawn = (int)(90.0f / di_speed * 50.0f) + rand_range(0, 250);
    }

    bool ducking = dino_ducking();
    float dx0 = 12;
    float dx1 = ducking ? 23 : 20;
    float dy0 = ducking ? di_y + 4 : di_y;
    float dy1 = di_y + 10;
    for (int i = 0; i < 3; i++) {
        if (di_ox[i] <= -20) continue;
        di_ox[i] -= di_speed * f;
        if (di_ox[i] < dx1 && di_ox[i] + di_ow[i] > dx0 &&
            di_oy[i] < dy1 && di_oy[i] + di_oh[i] > dy0) {
            over(false);
            return;
        }
    }
}

static void init_game(int id)
{
    s_game = id;
    s_view = VIEW_PLAY;
    s_won = false;
    s_score = 0;
    s_hold = 0;
    s_last_ms = now_ms();
    switch (id) {
    case G_FLAPPY: init_flappy(); break;
    case G_PONG: init_pong(); break;
    case G_SNAKE: init_snake(); break;
    case G_DINO: init_dino(); break;
    default: break;
    }
}

static void draw_play(void)
{
    ssd1306_clear();
    switch (s_game) {
    case G_FLAPPY: draw_flappy(); break;
    case G_PONG: draw_pong(); break;
    case G_SNAKE: draw_snake(); break;
    case G_DINO: draw_dino(); break;
    default: break;
    }
    ssd1306_flush();
}

static void pong_move(int dir)
{
    if (dir < 0) po_py = clampf(po_py - 5, 12, 42);
    else po_py = clampf(po_py + 5, 12, 42);
}

static void play_up(void)
{
    switch (s_game) {
    case G_FLAPPY: fl_vy = -3.6f; break;
    case G_PONG: pong_move(-1); break;
    case G_SNAKE:
        if (!sn_turned) {
            sn_dir = (sn_dir + 3) % 4;
            sn_turned = true;
        }
        break;
    case G_DINO:
        if (!di_air) { di_vy = -5.8f; di_air = true; }
        break;
    default: break;
    }
    draw_play();
}

static void play_down(void)
{
    switch (s_game) {
    case G_FLAPPY: fl_vy += 2.0f; break;
    case G_PONG: pong_move(1); break;
    case G_SNAKE:
        if (!sn_turned) {
            sn_dir = (sn_dir + 1) % 4;
            sn_turned = true;
        }
        break;
    case G_DINO:
        if (di_air) di_vy += 3.5f;
        break;
    default: break;
    }
    draw_play();
}

static void start_hold(int dir)
{
    s_hold = dir;
    s_hold_next = now_ms() + 200;
}

static void games_enter(void)
{
    s_view = VIEW_MENU;
    s_sel = 0;
    s_exit = false;
    s_hold = 0;
    draw_menu();
}

static bool games_exit_requested(void)
{
    return s_exit;
}

static void games_event(btn_event_t evt)
{
    if (s_view == VIEW_MENU) {
        if (evt == BTN_EVT_UP_PRESS) {
            s_sel = (s_sel + G_COUNT - 1) % G_COUNT;
            draw_menu();
        } else if (evt == BTN_EVT_DOWN_PRESS) {
            s_sel = (s_sel + 1) % G_COUNT;
            draw_menu();
        } else if (evt == BTN_EVT_SELECT_PRESS) {
            init_game(s_sel);
            draw_play();
        }
        return;
    }
    if (s_view == VIEW_OVER) {
        if (evt == BTN_EVT_UP_PRESS) {
            init_game(s_game);
            draw_play();
        } else if (evt == BTN_EVT_DOWN_PRESS) {
            s_view = VIEW_MENU;
            draw_menu();
        } else if (evt == BTN_EVT_SELECT_PRESS) {
            s_exit = true;
        }
        return;
    }
    if (evt == BTN_EVT_UP_PRESS) {
        start_hold(1);
        play_up();
    } else if (evt == BTN_EVT_DOWN_PRESS) {
        start_hold(2);
        play_down();
    } else if (evt == BTN_EVT_UP || evt == BTN_EVT_DOWN) {
        s_hold = 0;
    } else if (evt == BTN_EVT_SELECT_PRESS) {
        s_exit = true;
    }
}

static void games_tick(void)
{
    if (s_view != VIEW_PLAY) return;
    int64_t now = now_ms();
    int64_t dt = now - s_last_ms;
    s_last_ms = now;
    if (dt < 0) dt = 0;
    if (dt > 100) dt = 100;
    float f = (float)dt / 50.0f;

    if (s_game == G_PONG && s_hold && now >= s_hold_next) {
        pong_move(s_hold == 1 ? -1 : 1);
        s_hold_next = now + 60;
    }

    switch (s_game) {
    case G_FLAPPY: update_flappy(f); break;
    case G_PONG: update_pong(f); break;
    case G_SNAKE: update_snake(dt); break;
    case G_DINO: update_dino(f); break;
    default: break;
    }
    if (s_view == VIEW_PLAY) {
        draw_play();
    }
}

const app_t app_games = {
    .name = "Games",
    .enter = games_enter,
    .event = games_event,
    .tick = games_tick,
    .exit_requested = games_exit_requested,
};
