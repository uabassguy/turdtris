/* Host-side smoke test: runs the real game loop against stub GBDK headers with scripted random input. */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <setjmp.h>
#include <gb/gb.h>
#include <gb/cgb.h>
#include <gb/hardware.h>
#include <rand.h>

uint8_t NR10_REG,NR11_REG,NR12_REG,NR13_REG,NR14_REG,NR21_REG,NR22_REG,NR23_REG,NR24_REG,NR41_REG,NR42_REG,NR43_REG,NR44_REG,NR50_REG,NR51_REG,NR52_REG,DIV_REG;
uint8_t VBK_REG;
static void (*vbl)(void);
static int writes, pf_max, pf_prev;
static unsigned long frame, rng = 12345;
static unsigned long limit;
static jmp_buf done;
static uint8_t screen_t[360], screen_a[360];
static int pushes, bad;
static uint8_t forced_keys;

uint8_t rand(void) { rng = rng * 1103515245UL + 12345UL; return (uint8_t)(rng >> 16); }
void initrand(uint16_t s) { rng = s; }
void wait_vbl_done(void) { if (writes - pf_prev > pf_max && frame > 60) pf_max = writes - pf_prev; pf_prev = writes; frame++; DIV_REG = (uint8_t)frame; if (vbl) vbl(); if (frame > limit) longjmp(done, 1); }
void set_bkg_palette(uint8_t f, uint8_t n, const uint16_t *d) { (void)f; (void)n; (void)d; }
void set_bkg_data(uint8_t f, uint8_t n, const uint8_t *d) { (void)f; (void)n; (void)d; }
void set_bkg_tiles(uint8_t x, uint8_t y, uint8_t w, uint8_t h, const uint8_t *t) { (void)x; (void)y; (void)w; (void)h; (void)t; bad++; }
void add_VBL(void (*hh)(void)) { vbl = hh; }
void set_bkg_tile_xy(uint8_t x, uint8_t y, uint8_t t) {
    if (x >= 20 || y >= 18) { bad++; return; }
    if (VBK_REG) { screen_a[y * 20 + x] = t; if (t > 7) bad++; }
    else { screen_t[y * 20 + x] = t; if (t >= 96) bad++; pushes++; }
    writes++;
}
uint8_t joypad(void) {
    static uint8_t cur; static int hold;
    if (forced_keys) return forced_keys;
    if (hold-- <= 0) {
        uint8_t r = rand() % 12; hold = 1 + rand() % 6;
        cur = 0;
        if (r == 0) cur = J_LEFT; else if (r == 1) cur = J_RIGHT; else if (r == 2) cur = J_A;
        else if (r == 3) cur = J_B; else if (r == 4) cur = J_DOWN; else if (r == 5) cur = J_UP;
        else if (r == 6) cur = J_DOWN | J_LEFT;
        if (frame % 400 == 5) cur |= J_START;
    }
    return cur;
}
void game_main(void);
static void dump(const char *title) {
    printf("--- %s (frame %lu, pushes %d, bad %d, max writes/frame %d)\n", title, frame, pushes, bad, pf_max);
    for (int y = 0; y < 18; y++) {
        for (int x = 0; x < 20; x++) {
            uint8_t t = screen_t[y * 20 + x];
            char c = ' ';
            if (t >= 32 && t < 96) c = (char)t; else if (t == 1) c = '|'; else if (t == 2) c = '=';
            else if (t >= 3 && t < 10) c = "IOTSZJL"[t - 3] + 0; else if (t >= 10 && t < 17) c = 'a' + (t - 10);
            putchar(c);
        }
        putchar('\n');
    }
}
int main(int argc, char **argv) {
    unsigned long runs[] = {50, 1500, 20000, 200000};
    (void)argc; (void)argv;
    for (int i = 0; i < 4; i++) {
        limit = runs[i]; frame = 0; rng = 777 + i * 31; pushes = 0;
        memset(screen_t, 0, 360);
        if (setjmp(done) == 0) { forced_keys = 0; game_main(); }
        char name[32]; sprintf(name, "run %d", i); dump(name);
    }
    return bad != 0;
}
