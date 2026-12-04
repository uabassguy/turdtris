/* Turdtris: Call of Doody, Game Boy Color edition (GBDK-2020, C)
 *
 * A-type only for now: pieces, rotation, gravity table, scoring, levels, corn kernels, instant plop,
 * four songs + title theme, fart sound on every new piece.
 * Build: see gbc/README.md  (needs GBDK-2020; the GitHub workflow builds it for you).
 */
#include <gb/gb.h>
#include <gb/cgb.h>
#include <gb/hardware.h>
#include <rand.h>
#include <stdint.h>
#include "data.h"

#define COLS 10
#define ROWS 17
#define WELL_X 1            /* first playfield tile column (walls at 0 and 11) */
#define REST 255

/* background palettes: 0 brown, 1 green, 2 red, +3 = same with a yellow kernel, 6 well, 7 text */
#define PAL_WELL 6
#define PAL_TEXT 7

enum { ST_TITLE, ST_PLAY, ST_CLEAR, ST_PAUSE, ST_OVER };

static uint8_t map_t[20 * 18];   /* tile numbers (shadow of the BG map) */
static uint8_t map_a[20 * 18];   /* attributes (palette) */

static uint8_t board[ROWS][COLS];   /* 0 empty, else (type + 1) | 0x10 when the cell has a corn kernel */

static uint8_t state;
static uint8_t instant_plop;        /* title screen: SELECT toggles */
static uint8_t song_sel;            /* 0..3, 4 = off */
static volatile uint8_t cur_song;   /* song being played (0..4, 5 = none) */

static uint8_t cur_type, cur_rot, cur_corn;   /* cur_corn: bit k = kernel on cell k */
static int8_t cur_x, cur_y;
static uint8_t next_type, next_corn;
static uint8_t last_type;

static uint32_t score;
static uint16_t lines;
static uint8_t level;               /* 1.. */

static uint8_t fall_timer, soft_timer, soft_blocked;
static uint8_t das_dir, das_timer;
static uint8_t prev_keys;
static uint8_t clear_timer;
static uint8_t clear_rows[4], clear_n;
static uint8_t dirty;

/* music */
static volatile uint16_t seq_i;
static volatile uint8_t seq_wait;
/* fart */
static volatile uint8_t fart_t;
static uint8_t fart_base;
#define FART_LEN 26

/* ------------------------------------------------------------------ helpers */
static uint8_t rnd7(void) {
    uint8_t r;
    do { r = rand() & 7; } while (r > 6);
    return r;
}

static uint8_t roll_corn(void) {
    uint8_t m = 0;
    if ((rand() % 100u) < 30u) {
        m |= (uint8_t)(1u << (rand() & 3));
        if (rand() & 1) m |= (uint8_t)(1u << (rand() & 3));
    }
    return m;
}

static uint8_t piece_pal(uint8_t t) {
    if (t == 1) return 2;           /* O: red */
    if (t == 5 || t == 6) return 1; /* J, L: green */
    return 0;                       /* the rest: brown */
}

static uint8_t fits(uint8_t t, uint8_t rot, int8_t x, int8_t y) {
    uint8_t k;
    for (k = 0; k < 4; k++) {
        int8_t cx = x + piece_cells[t][rot][k][0];
        int8_t cy = y + piece_cells[t][rot][k][1];
        if (cx < 0 || cx >= COLS || cy >= ROWS) return 0;
        if (cy >= 0 && board[cy][cx]) return 0;
    }
    return 1;
}

/* ------------------------------------------------------------------ drawing */
static void put(uint8_t x, uint8_t y, uint8_t tile, uint8_t pal) {
    map_t[y * 20 + x] = tile;
    map_a[y * 20 + x] = pal;
}

static void text(uint8_t x, uint8_t y, const char *s, uint8_t pal) {
    while (*s) {
        char c = *s++;
        if (c >= 'a' && c <= 'z') c -= 32;
        if (c < 32 || c > 95) c = 32;
        put(x++, y, (uint8_t)c, pal);
    }
}

static void number(uint8_t x, uint8_t y, uint32_t v, uint8_t width) {
    uint8_t i;
    for (i = 0; i < width; i++) {
        put(x + width - 1 - i, y, (uint8_t)('0' + (uint8_t)(v % 10u)), PAL_TEXT);
        v /= 10u;
    }
}

static void clear_map(void) {
    uint16_t i;
    for (i = 0; i < 20 * 18; i++) { map_t[i] = 0; map_a[i] = PAL_TEXT; }
}

/* Only cells that changed since last time are written: a full 360-tile rewrite takes several frames. */
static uint8_t shown_t[20 * 18];
static uint8_t shown_a[20 * 18];

static void push(void) {
    uint16_t i = 0;
    uint8_t x, y;
    for (y = 0; y < 18; y++) {
        for (x = 0; x < 20; x++, i++) {
            if (map_t[i] != shown_t[i] || map_a[i] != shown_a[i]) {
                VBK_REG = 1;
                set_bkg_tile_xy(x, y, map_a[i]);
                VBK_REG = 0;
                set_bkg_tile_xy(x, y, map_t[i]);
                shown_t[i] = map_t[i];
                shown_a[i] = map_a[i];
            }
        }
    }
}

static void push_reset(void) {
    uint16_t i;
    for (i = 0; i < 20 * 18; i++) { shown_t[i] = 0xFF; shown_a[i] = 0xFF; }
}

static void draw_well(void) {
    uint8_t x, y, k;
    for (y = 0; y < 18; y++) { put(0, y, 1, PAL_WELL); put(11, y, 1, PAL_WELL); }
    for (x = 0; x < 12; x++) put(x, 17, 1, PAL_WELL);
    for (y = 0; y < ROWS; y++) {
        for (x = 0; x < COLS; x++) {
            uint8_t v = board[y][x];
            if (!v) {
                put(WELL_X + x, y, 0, PAL_WELL);
            } else {
                uint8_t t = (uint8_t)((v & 0x0F) - 1);
                uint8_t corn = (v & 0x10) != 0;
                put(WELL_X + x, y, (uint8_t)((corn ? 10 : 3) + t), (uint8_t)(piece_pal(t) + (corn ? 3 : 0)));
            }
        }
    }
    if (state == ST_CLEAR && (clear_timer & 4)) {
        for (k = 0; k < clear_n; k++)
            for (x = 0; x < COLS; x++) put(WELL_X + x, clear_rows[k], 2, PAL_TEXT);
    }
    if (state == ST_PLAY || state == ST_PAUSE) {
        for (k = 0; k < 4; k++) {
            int8_t cx = cur_x + piece_cells[cur_type][cur_rot][k][0];
            int8_t cy = cur_y + piece_cells[cur_type][cur_rot][k][1];
            if (cy >= 0) {
                uint8_t corn = (cur_corn >> k) & 1;
                put(WELL_X + cx, cy, (uint8_t)((corn ? 10 : 3) + cur_type), (uint8_t)(piece_pal(cur_type) + (corn ? 3 : 0)));
            }
        }
    }
}

static void draw_panel(void) {
    uint8_t k;
    text(12, 0, "SCORE", PAL_TEXT);
    number(13, 1, score, 6);
    text(12, 3, "LEVEL", PAL_TEXT);
    number(17, 4, level, 2);
    text(12, 6, "LINES", PAL_TEXT);
    number(15, 7, lines, 4);
    text(12, 9, "NEXT", PAL_TEXT);
    for (k = 0; k < 4; k++) {
        uint8_t cx = (uint8_t)(piece_cells[next_type][0][k][0]);
        uint8_t cy = (uint8_t)(piece_cells[next_type][0][k][1]);
        uint8_t corn = (next_corn >> k) & 1;
        put(14 + cx, 11 + cy, (uint8_t)((corn ? 10 : 3) + next_type), (uint8_t)(piece_pal(next_type) + (corn ? 3 : 0)));
    }
    text(12, 16, instant_plop ? "UP: PLOP" : "", PAL_TEXT);
}

static void draw_game(void) {
    clear_map();
    draw_well();
    draw_panel();
    if (state == ST_PAUSE) text(WELL_X + 2, 7, "PAUSED", PAL_TEXT);
    if (state == ST_OVER) {
        text(WELL_X, 6, "GAME OVER", PAL_TEXT);
        text(WELL_X + 2, 9, "START", PAL_TEXT);
    }
    dirty = 1;
}

static void draw_title(void) {
    clear_map();
    text(6, 3, "TURDTRIS", PAL_TEXT);
    text(3, 5, "CALL OF DOODY", PAL_TEXT);
    /* a little Z turd, rotated, as the logo */
    put(9, 8, 3 + 4, 0); put(9, 9, 3 + 4, 0); put(10, 9, 3 + 4, 0); put(10, 10, 3 + 4, 0);
    text(1, 13, instant_plop ? "INSTANT PLOP: ON " : "INSTANT PLOP: OFF", PAL_TEXT);
    text(1, 14, "MUSIC:", PAL_TEXT);
    text(8, 14, song_sel < NUM_SONGS ? song_names[song_sel] : "OFF         ", PAL_TEXT);
    text(5, 16, "PRESS START", PAL_TEXT);
    text(1, 17, "SEL:PLOP  </>:SONG", PAL_TEXT);
    dirty = 1;
}

/* ------------------------------------------------------------------ sound */
static void snd_init(void) {
    NR52_REG = 0x80;
    NR51_REG = 0xFF;
    NR50_REG = 0x77;
}

static void play_ch1(uint16_t f) {
    NR10_REG = 0x00;
    NR11_REG = 0x80;       /* 50% duty */
    NR12_REG = 0x77;       /* volume 7, slow fade */
    NR13_REG = (uint8_t)(f & 0xFF);
    NR14_REG = (uint8_t)(0x80 | ((f >> 8) & 7));
}

static void play_ch2(uint16_t f) {
    NR21_REG = 0x40;       /* 25% duty */
    NR22_REG = 0x62;
    NR23_REG = (uint8_t)(f & 0xFF);
    NR24_REG = (uint8_t)(0x80 | ((f >> 8) & 7));
}

static void silence(void) {
    NR12_REG = 0x00; NR14_REG = 0x80;
    NR22_REG = 0x00; NR24_REG = 0x80;
}

static void set_song(uint8_t s) {
    CRITICAL {
        cur_song = s;
        seq_i = 0;
        seq_wait = 0;
    }
    silence();
}

static void music_tick(void) {
    const Song *sg;
    uint8_t m;
    if (cur_song > TITLE_SONG) return;
    if (seq_wait) { seq_wait--; return; }
    sg = &songs[cur_song];
    seq_wait = (uint8_t)(sg->frames - 1);
    m = sg->mel[seq_i];
    if (m != REST) play_ch1(note_freq[m]);
    if ((seq_i & 1) == 0) {
        m = sg->bass[seq_i >> 1];
        if (m != REST) play_ch2(note_freq[m]);
    }
    seq_i++;
    if (seq_i >= sg->len) seq_i = 0;
}

/* Fart: the noise channel in 7-bit mode is a low buzz instead of a hiss. It starts high and squeaky
 * and slides down, with a little flutter. */
static void fart(void) {
    fart_base = (uint8_t)(1 + (rand() & 1));
    NR41_REG = 0x00;
    NR42_REG = 0xF2;                                    /* full volume, fades in about half a second */
    NR43_REG = (uint8_t)((fart_base << 4) | 0x08 | 0x03);
    NR44_REG = 0x80;
    fart_t = FART_LEN;
}

static void flush_sound(void) {
    fart_t = 0;
    NR41_REG = 0x00;
    NR42_REG = 0xF6;
    NR43_REG = 0x45;                                    /* wide noise: a rushing hiss */
    NR44_REG = 0x80;
}

static void sfx_tick(void) {
    uint8_t e, sh;
    if (fart_t) {
        e = (uint8_t)(FART_LEN - fart_t);
        fart_t--;
        sh = (uint8_t)(fart_base + e / 9u + ((e & 4) ? 1 : 0));
        NR43_REG = (uint8_t)((sh << 4) | 0x08 | 0x03);
    }
}

/* Music and sound effects run from the VBlank interrupt, so they keep time even when the game loop is busy. */
static void vbl_isr(void) {
    music_tick();
    sfx_tick();
}

/* ------------------------------------------------------------------ game flow */
static void pick_next(void) {
    uint8_t r = rnd7();
    if (r == last_type) r = rnd7();   /* the Game Boy rerolls repeats once */
    next_type = r;
    next_corn = roll_corn();
}

static void spawn(void) {
    uint8_t k;
    int8_t top = 99;
    cur_type = next_type;
    cur_corn = next_corn;
    last_type = cur_type;
    pick_next();
    cur_rot = 0;
    for (k = 0; k < 4; k++)
        if (piece_cells[cur_type][0][k][1] < top) top = piece_cells[cur_type][0][k][1];
    cur_x = (int8_t)((COLS - (cur_type == 0 ? 4 : (cur_type == 1 ? 2 : 3))) >> 1);
    cur_y = (int8_t)(-top);
    fall_timer = 0;
    if (!fits(cur_type, cur_rot, cur_x, cur_y)) {
        state = ST_OVER;
        silence();
        flush_sound();
    } else {
        fart();
    }
}

static void new_game(void) {
    uint8_t x, y;
    for (y = 0; y < ROWS; y++)
        for (x = 0; x < COLS; x++) board[y][x] = 0;
    score = 0; lines = 0; level = 1;
    last_type = 99;
    pick_next();
    soft_blocked = 0; das_dir = 0; das_timer = 0; soft_timer = 0;
    state = ST_PLAY;
    spawn();
    if (song_sel < NUM_SONGS) set_song(song_sel); else { cur_song = 5; silence(); }
}

static uint8_t row_full(uint8_t y) {
    uint8_t x;
    for (x = 0; x < COLS; x++) if (!board[y][x]) return 0;
    return 1;
}

static void lock_piece(void) {
    uint8_t k, y;
    for (k = 0; k < 4; k++) {
        int8_t cx = cur_x + piece_cells[cur_type][cur_rot][k][0];
        int8_t cy = cur_y + piece_cells[cur_type][cur_rot][k][1];
        if (cy < 0) { state = ST_OVER; silence(); flush_sound(); return; }
        board[cy][cx] = (uint8_t)((cur_type + 1) | (((cur_corn >> k) & 1) ? 0x10 : 0));
    }
    soft_blocked = 1;
    clear_n = 0;
    for (y = 0; y < ROWS; y++)
        if (row_full(y) && clear_n < 4) clear_rows[clear_n++] = y;
    if (clear_n) {
        state = ST_CLEAR;
        clear_timer = 28;
        flush_sound();
    } else {
        spawn();
    }
}

static void finish_clear(void) {
    static const uint16_t pts[5] = {0, 100, 300, 500, 800};
    uint8_t k, x;
    int8_t y, dst;
    /* remove cleared rows, shifting everything above down */
    dst = ROWS - 1;
    for (y = ROWS - 1; y >= 0; y--) {
        uint8_t skip = 0;
        for (k = 0; k < clear_n; k++) if (clear_rows[k] == (uint8_t)y) skip = 1;
        if (skip) continue;
        if (dst != y) for (x = 0; x < COLS; x++) board[dst][x] = board[y][x];
        dst--;
    }
    while (dst >= 0) {
        for (x = 0; x < COLS; x++) board[dst][x] = 0;
        dst--;
    }
    score += (uint32_t)pts[clear_n] * level;
    lines += clear_n;
    level = (uint8_t)(1 + lines / 10);
    if (level > 21) level = 21;
    state = ST_PLAY;
    spawn();
}

static void try_move(int8_t dx) {
    if (fits(cur_type, cur_rot, cur_x + dx, cur_y)) { cur_x += dx; dirty = 1; }
}

static void try_rotate(int8_t dir) {
    uint8_t nr = (uint8_t)((cur_rot + (dir > 0 ? 1 : 3)) & 3);
    if (fits(cur_type, nr, cur_x, cur_y)) { cur_rot = nr; dirty = 1; return; }
    if (fits(cur_type, nr, cur_x + 1, cur_y)) { cur_rot = nr; cur_x++; dirty = 1; return; }
    if (fits(cur_type, nr, cur_x - 1, cur_y)) { cur_rot = nr; cur_x--; dirty = 1; return; }
}

static void plop(void) {
    while (fits(cur_type, cur_rot, cur_x, cur_y + 1)) cur_y++;
    lock_piece();
    dirty = 1;
}

static void play_input(uint8_t keys, uint8_t pressed) {
    uint8_t dir = 0;
    if (pressed & J_START) { state = ST_PAUSE; silence(); dirty = 1; return; }
    if (pressed & J_SELECT) {
        song_sel = (uint8_t)((song_sel + 1) % (NUM_SONGS + 1));
        if (song_sel < NUM_SONGS) set_song(song_sel); else { cur_song = 5; silence(); }
    }
    if (pressed & J_A) try_rotate(1);
    if (pressed & J_B) try_rotate(-1);
    if (instant_plop && (pressed & J_UP)) { plop(); return; }

    if (keys & J_LEFT) dir = 1; else if (keys & J_RIGHT) dir = 2;
    if (dir != das_dir) {
        das_dir = dir;
        das_timer = 0;
        if (dir == 1) try_move(-1); else if (dir == 2) try_move(1);
    } else if (dir) {
        das_timer++;
        if (das_timer >= 16 && ((das_timer - 16) % 6) == 0) try_move(dir == 1 ? -1 : 1);
    }

    if (!(keys & J_DOWN)) { soft_blocked = 0; soft_timer = 0; }
}

static void play_gravity(uint8_t keys) {
    uint8_t idx = (uint8_t)(level - 1);
    uint8_t interval;
    if (idx > 20) idx = 20;
    interval = gb_frames[idx];
    if ((keys & J_DOWN) && !soft_blocked && interval > 3) interval = 3;
    fall_timer++;
    if (fall_timer >= interval) {
        fall_timer = 0;
        if (fits(cur_type, cur_rot, cur_x, cur_y + 1)) {
            cur_y++;
            dirty = 1;
        } else {
            lock_piece();
            dirty = 1;
        }
    }
}

/* ------------------------------------------------------------------ main */
void main(void) {
    uint8_t keys, pressed;

    cpu_fast();
    DISPLAY_OFF;
    set_bkg_palette(0, 8, bkg_palettes);
    set_bkg_data(0, NUM_TILES, bkg_tiles);
    snd_init();
    push_reset();
    SHOW_BKG;
    DISPLAY_ON;

    instant_plop = 0;
    song_sel = 0;
    state = ST_TITLE;
    prev_keys = 0;
    set_song(TITLE_SONG);
    draw_title();
    add_VBL(vbl_isr);

    while (1) {
        wait_vbl_done();
        keys = joypad();
        pressed = (uint8_t)(keys & ~prev_keys);
        prev_keys = keys;

        switch (state) {
        case ST_TITLE:
            if (pressed & J_SELECT) { instant_plop ^= 1; draw_title(); }
            if (pressed & J_RIGHT) { song_sel = (uint8_t)((song_sel + 1) % (NUM_SONGS + 1)); draw_title(); }
            if (pressed & J_LEFT) { song_sel = (uint8_t)((song_sel + NUM_SONGS) % (NUM_SONGS + 1)); draw_title(); }
            if (pressed & J_START) {
                initrand((uint16_t)(DIV_REG | ((uint16_t)DIV_REG << 8)));
                new_game();
                draw_game();
            }
            break;
        case ST_PLAY:
            play_input(keys, pressed);
            if (state == ST_PLAY) play_gravity(keys);
            if (dirty) draw_game();
            break;
        case ST_CLEAR:
            if (clear_timer) clear_timer--;
            if (!clear_timer) finish_clear();
            draw_game();
            break;
        case ST_PAUSE:
            if (pressed & J_START) {
                state = ST_PLAY;
                if (song_sel < NUM_SONGS) set_song(song_sel);
                draw_game();
            }
            break;
        case ST_OVER:
            if (pressed & J_START) {
                state = ST_TITLE;
                set_song(TITLE_SONG);
                draw_title();
            }
            break;
        }

        if (dirty) { push(); dirty = 0; }
    }
}
