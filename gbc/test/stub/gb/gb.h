#ifndef STUB_GB_H
#define STUB_GB_H
#include <stdint.h>
#include <stdio.h>
#define J_UP 0x04
#define J_DOWN 0x08
#define J_LEFT 0x02
#define J_RIGHT 0x01
#define J_A 0x10
#define J_B 0x20
#define J_SELECT 0x40
#define J_START 0x80
void wait_vbl_done(void);
uint8_t joypad(void);
void set_bkg_tiles(uint8_t x, uint8_t y, uint8_t w, uint8_t h, const uint8_t *t);
void set_bkg_tile_xy(uint8_t x, uint8_t y, uint8_t t);
void add_VBL(void (*h)(void));
#define CRITICAL
void set_bkg_data(uint8_t first, uint8_t n, const uint8_t *d);
#define DISPLAY_OFF
#define DISPLAY_ON
#define SHOW_BKG
static inline void cpu_fast(void) {}
extern uint8_t VBK_REG;
#endif
