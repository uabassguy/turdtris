/* Unit checks on the game logic (includes main.c to reach its statics). */
#define main game_main
#include "../src/main.c"
#undef main
#include <stdio.h>
#include <assert.h>
uint8_t NR10_REG,NR11_REG,NR12_REG,NR13_REG,NR14_REG,NR21_REG,NR22_REG,NR23_REG,NR24_REG,NR41_REG,NR42_REG,NR43_REG,NR44_REG,NR50_REG,NR51_REG,NR52_REG,DIV_REG;
uint8_t VBK_REG;
static unsigned long rng = 99;
uint8_t rand(void) { rng = rng * 1103515245UL + 12345UL; return (uint8_t)(rng >> 16); }
void initrand(uint16_t s) { rng = s; }
void wait_vbl_done(void) {}
uint8_t joypad(void) { return 0; }
void set_bkg_palette(uint8_t f, uint8_t n, const uint16_t *d) {}
void set_bkg_data(uint8_t f, uint8_t n, const uint8_t *d) {}
void set_bkg_tiles(uint8_t x, uint8_t y, uint8_t w, uint8_t h, const uint8_t *t) {}
void set_bkg_tile_xy(uint8_t x, uint8_t y, uint8_t t) {}
void add_VBL(void (*h)(void)) {}

int main(void) {
    int t, r, k, x, y, n;
    /* every piece rotation: 4 distinct cells inside the 4x4 box */
    for (t = 0; t < 7; t++) for (r = 0; r < 4; r++) {
        for (k = 0; k < 4; k++) {
            assert(piece_cells[t][r][k][0] >= 0 && piece_cells[t][r][k][0] < 4);
            assert(piece_cells[t][r][k][1] >= 0 && piece_cells[t][r][k][1] < 4);
            for (n = k + 1; n < 4; n++)
                assert(!(piece_cells[t][r][k][0] == piece_cells[t][r][n][0] && piece_cells[t][r][k][1] == piece_cells[t][r][n][1]));
        }
    }
    /* every piece spawns, falls and fits at the top of an empty well */
    for (t = 0; t < 7; t++) { for (y = 0; y < ROWS; y++) for (x = 0; x < COLS; x++) board[y][x] = 0;
        last_type = 99; next_type = t; next_corn = 0; state = ST_PLAY; spawn(); assert(state == ST_PLAY && cur_type == t); }
    /* row clearing: rows 14 and 16 full, 15 half, a marked cell on row 13 */
    for (y = 0; y < ROWS; y++) for (x = 0; x < COLS; x++) board[y][x] = 0;
    for (x = 0; x < COLS; x++) { board[16][x] = 1; board[14][x] = 2; }
    for (x = 0; x < 5; x++) board[15][x] = 3;
    board[13][4] = 4 | 0x10;
    clear_n = 0; for (y = 0; y < ROWS; y++) if (row_full(y)) clear_rows[clear_n++] = y;
    assert(clear_n == 2);
    score = 0; lines = 0; level = 1; state = ST_CLEAR; next_type = 0; last_type = 99;
    finish_clear();
    assert(lines == 2 && score == 300);
    assert(board[16][0] == 3 && board[16][4] == 3 && board[16][5] == 0);    /* old row 15 fell to the bottom */
    assert(board[15][4] == (4 | 0x10));                                         /* corn kept with its cell */
    assert(!row_full(16) && !row_full(15));
    /* level up after 10 lines */
    lines = 9; clear_n = 1; clear_rows[0] = 16; for (x = 0; x < COLS; x++) board[16][x] = 1;
    finish_clear(); assert(lines == 10 && level == 2);
    /* wall collision */
    assert(!fits(0, 0, -1, 5) && !fits(0, 0, 7, 5));
    /* songs sane */
    for (t = 0; t < 5; t++) { assert(songs[t].len > 0 && songs[t].frames >= 2);
        for (n = 0; n < songs[t].len; n++) assert(songs[t].mel[n] == REST || songs[t].mel[n] < NUM_NOTES);
        for (n = 0; n < songs[t].len / 2; n++) assert(songs[t].bass[n] == REST || songs[t].bass[n] < NUM_NOTES); }
    for (n = 0; n < NUM_NOTES; n++) assert(note_freq[n] > 0 && note_freq[n] < 2048);
    printf("unit tests passed\n");
    return 0;
}
