// Probe Hop - an original vertical endless jumper for the Game Boy (DMG).
// A scope probe bounces upward on signal-shaped platforms: square plateaus, drifting sine humps,
// one-shot noise lines and coil springs. Height is scored in "mV"; the best run is kept in SRAM.
// MIT License, (c) 2026 Lars Zumpe.
#include <gb/gb.h>
#include <stdint.h>
#include <rand.h>

// ---------------------------------------------------------------- tiles
// Sprite tiles live at 0..127 (0x8000), background/window tiles at 128.. (0x8800) so the two
// never overlap whatever LCDC addressing mode is active.
#define SPR_PLAYER 0   // 4 tiles: TL TR BL BR
#define SPR_SQ     4   // 3 tiles: square plateau left, middle, right
#define SPR_SINE   7   // 3 tiles: sine hump left, top, right
#define SPR_NOISE 10   // 1 tile:  dotted noise line
#define SPR_COIL  11   // 1 tile:  coil spring
#define BG_BLANK 128
#define BG_CORNER 129
#define BG_HLINE 130
#define BG_VLINE 131
#define BG_FONT  136

static const char FONT_CHARS[] = " 0123456789ABCDEFGHIJKLMNOPRSTUVWXYZ-!";
static const uint8_t FONT[][8] = {
  {0,0,0,0,0,0,0,0},
  {0x70,0x88,0x98,0xA8,0xC8,0x88,0x70,0}, {0x20,0x60,0x20,0x20,0x20,0x20,0x70,0},
  {0x70,0x88,0x08,0x10,0x20,0x40,0xF8,0}, {0xF8,0x10,0x20,0x10,0x08,0x88,0x70,0},
  {0x10,0x30,0x50,0x90,0xF8,0x10,0x10,0}, {0xF8,0x80,0xF0,0x08,0x08,0x88,0x70,0},
  {0x30,0x40,0x80,0xF0,0x88,0x88,0x70,0}, {0xF8,0x08,0x10,0x20,0x40,0x40,0x40,0},
  {0x70,0x88,0x88,0x70,0x88,0x88,0x70,0}, {0x70,0x88,0x88,0x78,0x08,0x10,0x60,0},
  {0x70,0x88,0x88,0xF8,0x88,0x88,0x88,0}, {0xF0,0x88,0x88,0xF0,0x88,0x88,0xF0,0}, // A B
  {0x70,0x88,0x80,0x80,0x80,0x88,0x70,0}, {0xE0,0x90,0x88,0x88,0x88,0x90,0xE0,0}, // C D
  {0xF8,0x80,0x80,0xF0,0x80,0x80,0xF8,0}, {0xF8,0x80,0x80,0xF0,0x80,0x80,0x80,0}, // E F
  {0x70,0x88,0x80,0xB8,0x88,0x88,0x78,0}, {0x88,0x88,0x88,0xF8,0x88,0x88,0x88,0}, // G H
  {0x70,0x20,0x20,0x20,0x20,0x20,0x70,0}, {0x38,0x10,0x10,0x10,0x10,0x90,0x60,0}, // I J
  {0x88,0x90,0xA0,0xC0,0xA0,0x90,0x88,0}, {0x80,0x80,0x80,0x80,0x80,0x80,0xF8,0}, // K L
  {0x88,0xD8,0xA8,0xA8,0x88,0x88,0x88,0}, {0x88,0x88,0xC8,0xA8,0x98,0x88,0x88,0}, // M N
  {0x70,0x88,0x88,0x88,0x88,0x88,0x70,0}, {0xF0,0x88,0x88,0xF0,0x80,0x80,0x80,0}, // O P
  {0xF0,0x88,0x88,0xF0,0xA0,0x90,0x88,0}, {0x78,0x80,0x80,0x70,0x08,0x08,0xF0,0}, // R S
  {0xF8,0x20,0x20,0x20,0x20,0x20,0x20,0}, {0x88,0x88,0x88,0x88,0x88,0x88,0x70,0}, // T U
  {0x88,0x88,0x88,0x88,0x88,0x50,0x20,0}, {0x88,0x88,0x88,0xA8,0xA8,0xA8,0x50,0}, // V W
  {0x88,0x88,0x50,0x20,0x50,0x88,0x88,0}, {0x88,0x88,0x50,0x20,0x20,0x20,0x20,0}, // X Y
  {0xF8,0x08,0x10,0x20,0x40,0x80,0xF8,0},                                          // Z
  {0,0,0,0xF8,0,0,0,0}, {0x20,0x20,0x20,0x20,0x20,0,0x20,0},                       // - !
};
#define FONT_COUNT (sizeof(FONT) / 8)

// The probe, 16x16, as rows of 16 bits: body (light grey fill) and outline (black).
static const uint16_t PROBE_OUTLINE[16] = {
  0x03C0, 0x0420, 0x05A0, 0x0426, 0x05A9, 0x0429, 0x0426, 0x0FF0,
  0x0810, 0x0FF0, 0x0240, 0x0240, 0x0180, 0x0180, 0x0080, 0x0080,
};
static const uint16_t PROBE_FILL[16] = {
  0x0000, 0x03C0, 0x0240, 0x03C0, 0x0240, 0x03C0, 0x03C0, 0x0000,
  0x07E0, 0x0000, 0x0180, 0x0180, 0x0000, 0x0000, 0x0000, 0x0000,
};
static const uint8_t PLATFORM_ROWS[8][8] = {
  {0x3F,0x3F,0x30,0x30,0x30,0x30,0x30,0xF0}, // square left
  {0xFF,0xFF,0x00,0x00,0x00,0x00,0x00,0x00}, // square middle
  {0xFC,0xFC,0x0C,0x0C,0x0C,0x0C,0x0C,0x0F}, // square right
  {0x00,0x01,0x07,0x1E,0x38,0x60,0xC0,0x80}, // sine left
  {0x7E,0xFF,0x81,0x00,0x00,0x00,0x00,0x00}, // sine top
  {0x00,0x80,0xE0,0x78,0x1C,0x06,0x03,0x01}, // sine right
  {0xAA,0x55,0x00,0x00,0x00,0x00,0x00,0x00}, // noise
  {0x3C,0x42,0x3C,0x42,0x3C,0x42,0x3C,0x00}, // coil
};

static uint8_t buf[16];

static void load_graphics(void) {
  uint8_t r, t;
  // probe: 4 tiles, black outline (color 3) over light fill (color 1)
  for (t = 0; t < 4; t++) {
    for (r = 0; r < 8; r++) {
      uint8_t row = (t >= 2 ? 8 : 0) + r;
      uint8_t o = (t & 1) ? (uint8_t)PROBE_OUTLINE[row] : (uint8_t)(PROBE_OUTLINE[row] >> 8);
      uint8_t f = (t & 1) ? (uint8_t)PROBE_FILL[row] : (uint8_t)(PROBE_FILL[row] >> 8);
      buf[r * 2] = o | f;      // low plane
      buf[r * 2 + 1] = o;      // high plane
    }
    set_sprite_data(SPR_PLAYER + t, 1, buf);
  }
  for (t = 0; t < 8; t++) {
    for (r = 0; r < 8; r++) { buf[r * 2] = PLATFORM_ROWS[t][r]; buf[r * 2 + 1] = PLATFORM_ROWS[t][r]; }
    set_sprite_data(SPR_SQ + t, 1, buf);
  }
  // graticule (light grey dots, color 1)
  for (r = 0; r < 16; r++) buf[r] = 0;
  set_bkg_data(BG_BLANK, 1, buf);
  buf[0] = 0xAA; buf[4] = 0x80; buf[8] = 0x80; buf[12] = 0x80;
  set_bkg_data(BG_CORNER, 1, buf);
  for (r = 0; r < 16; r++) buf[r] = 0;
  buf[0] = 0xAA;
  set_bkg_data(BG_HLINE, 1, buf);
  for (r = 0; r < 16; r++) buf[r] = 0;
  buf[4] = 0x80; buf[8] = 0x80; buf[12] = 0x80;
  set_bkg_data(BG_VLINE, 1, buf);
  // font, black
  for (t = 0; t < FONT_COUNT; t++) {
    for (r = 0; r < 8; r++) { buf[r * 2] = FONT[t][r]; buf[r * 2 + 1] = FONT[t][r]; }
    set_bkg_data(BG_FONT + t, 1, buf);
  }
}

static uint8_t glyph(char c) {
  uint8_t i;
  for (i = 0; FONT_CHARS[i]; i++) if (FONT_CHARS[i] == c) return BG_FONT + i;
  return BG_FONT;
}

static void text_bkg(uint8_t x, uint8_t y, const char *s) {
  uint8_t t;
  while (*s) { t = glyph(*s++); set_bkg_tiles(x++, y, 1, 1, &t); }
}

static void text_win(uint8_t x, uint8_t y, const char *s) {
  uint8_t t;
  while (*s) { t = glyph(*s++); set_win_tiles(x++, y, 1, 1, &t); }
}

static char num[6];
static const char *fmt5(uint16_t v) {
  int8_t i;
  for (i = 4; i >= 0; i--) { num[i] = '0' + (v % 10); v /= 10; }
  num[5] = 0;
  return num;
}

static void draw_grid(void) {
  uint8_t x, y, row[32];
  for (y = 0; y < 32; y++) {
    for (x = 0; x < 32; x++) {
      if (y & 1) row[x] = (x & 1) ? BG_BLANK : BG_VLINE;
      else row[x] = (x & 1) ? BG_HLINE : BG_CORNER;
    }
    set_bkg_tiles(0, y, 32, 1, row);
  }
}

static void clear_win(void) {
  uint8_t x, y, row[20];
  for (x = 0; x < 20; x++) row[x] = BG_BLANK;
  for (y = 0; y < 18; y++) set_win_tiles(0, y, 20, 1, row);
}

// ---------------------------------------------------------------- sound
static void snd_init(void) { NR52_REG = 0x80; NR51_REG = 0xFF; NR50_REG = 0x77; }
static void snd_bounce(void) { NR10_REG = 0x16; NR11_REG = 0x80; NR12_REG = 0x63; NR13_REG = 0x40; NR14_REG = 0x85; }
static void snd_spring(void) { NR10_REG = 0x17; NR11_REG = 0x80; NR12_REG = 0xA4; NR13_REG = 0x00; NR14_REG = 0x86; }
static void snd_break(void) { NR41_REG = 0x00; NR42_REG = 0x52; NR43_REG = 0x33; NR44_REG = 0x80; }
static void snd_over(void) { NR10_REG = 0x7F; NR11_REG = 0x80; NR12_REG = 0xF7; NR13_REG = 0x00; NR14_REG = 0x87; }

// ---------------------------------------------------------------- save (MBC1 + RAM + battery)
#define SRAM ((volatile uint8_t *)0xA000)
uint16_t best;

static void load_best(void) {
  *(volatile uint8_t *)0x0000 = 0x0A;
  if (SRAM[2] == 'P' && SRAM[3] == 'H') best = SRAM[0] | ((uint16_t)SRAM[1] << 8);
  else best = 0;
  *(volatile uint8_t *)0x0000 = 0x00;
}

static void save_best(void) {
  *(volatile uint8_t *)0x0000 = 0x0A;
  SRAM[0] = (uint8_t)best; SRAM[1] = (uint8_t)(best >> 8); SRAM[2] = 'P'; SRAM[3] = 'H';
  *(volatile uint8_t *)0x0000 = 0x00;
}

// ---------------------------------------------------------------- game state
#define ST_TITLE 0
#define ST_PLAY 1
#define ST_OVER 2
#define ST_PAUSE 3
uint8_t state;
uint16_t score;          // pixels climbed

#define NPLAT 9
#define T_SQUARE 0
#define T_SINE 1
#define T_NOISE 2
#define T_SPRING 3
typedef struct { int16_t y; uint8_t x; uint8_t type; int8_t dx; uint8_t alive; } Plat;
Plat plats[NPLAT];        // global: the play test reads it
static int16_t top_y;    // y of the highest platform (screen px)

// Player position and speed in 1/16 px.
int16_t px, py, vx, vy;    // global: the play test reads them
#define FP 4
#define GRAVITY 2
#define JUMP (-72)       // apex about 81 px
#define SPRING_JUMP (-120)
#define FALL_MAX 96
#define VX_ACC 3
#define VX_MAX 32
#define CAM_LINE 56
static uint8_t scy;

static uint8_t rnd(uint8_t n) { return n ? (uint8_t)(rand() % n) : 0; }

static void spawn_one(void) {
  uint8_t i, span, chance;
  uint8_t level = (score > 7680) ? 30 : (uint8_t)(score >> 8);   // grows every 256 px
  for (i = 0; i < NPLAT; i++) if (!plats[i].alive) break;
  if (i == NPLAT) { top_y = -8; return; }
  span = 20 + level;
  if (span > 52) span = 52;                     // gaps up to 70 px: always below the 81 px apex
  plats[i].y = top_y - 18 - rnd(span);
  plats[i].x = 8 + rnd(128);
  plats[i].dx = 0;
  plats[i].alive = 1;
  chance = rnd(100);
  if (chance < 6) plats[i].type = T_SPRING;
  else if (chance < 6 + 8 + level) plats[i].type = T_NOISE;
  else if (chance < 6 + 8 + level + 10 + level) { plats[i].type = T_SINE; plats[i].dx = (rnd(2) ? 1 : -1); }
  else plats[i].type = T_SQUARE;
  top_y = plats[i].y;
}

static void hide_all_sprites(void) {
  uint8_t i;
  for (i = 0; i < 40; i++) move_sprite(i, 0, 0);
}

static void draw_sprites(void) {
  uint8_t i, s, sx, sy, k;
  uint8_t x = (uint8_t)((px >> FP) + 8), y = (uint8_t)((py >> FP) + 16);
  set_sprite_tile(0, SPR_PLAYER); set_sprite_tile(1, SPR_PLAYER + 1);
  set_sprite_tile(2, SPR_PLAYER + 2); set_sprite_tile(3, SPR_PLAYER + 3);
  move_sprite(0, x, y); move_sprite(1, x + 8, y); move_sprite(2, x, y + 8); move_sprite(3, x + 8, y + 8);
  for (i = 0; i < NPLAT; i++) {
    s = 4 + i * 4;
    if (!plats[i].alive || plats[i].y < -8 || plats[i].y > 128) {   // keep clear of the HUD row
      for (k = 0; k < 4; k++) move_sprite(s + k, 0, 0);
      continue;
    }
    sx = plats[i].x + 8; sy = (uint8_t)(plats[i].y + 16);
    if (plats[i].type == T_NOISE) {
      for (k = 0; k < 3; k++) { set_sprite_tile(s + k, SPR_NOISE); move_sprite(s + k, sx + k * 8, sy); }
    } else {
      uint8_t base = plats[i].type == T_SINE ? SPR_SINE : SPR_SQ;
      for (k = 0; k < 3; k++) { set_sprite_tile(s + k, base + k); move_sprite(s + k, sx + k * 8, sy); }
    }
    if (plats[i].type == T_SPRING && plats[i].y >= 0) { set_sprite_tile(s + 3, SPR_COIL); move_sprite(s + 3, sx + 8, sy - 8); }
    else move_sprite(s + 3, 0, 0);
  }
}

static void hud(void) {
  text_win(1, 0, fmt5(score));
  text_win(7, 0, "MV");
  text_win(11, 0, "BEST");
  text_win(15, 0, fmt5(best > score ? best : score));
}

static void start_game(void) {
  uint8_t i;
  initrand(DIV_REG | ((uint16_t)LY_REG << 8));
  for (i = 0; i < NPLAT; i++) plats[i].alive = 0;
  plats[0].x = 68; plats[0].y = 120; plats[0].type = T_SQUARE; plats[0].dx = 0; plats[0].alive = 1;
  top_y = 120;
  score = 0;
  px = 72 << FP; py = 100 << FP; vx = 0; vy = 0;
  scy = 0; SCY_REG = 0;
  while (top_y > -8) spawn_one();
  draw_grid();
  clear_win();
  // The window starts at its line and covers everything below it: keep the HUD on the last row.
  WY_REG = 136; WX_REG = 7;
  hud();
  SHOW_WIN;
  state = ST_PLAY;
}

static void game_over(void) {
  state = ST_OVER;
  snd_over();
  if (score > best) { best = score; save_best(); }
  hide_all_sprites();
  clear_win();
  text_win(4, 1, "SIGNAL LOST!");
  text_win(4, 3, "SCORE");
  text_win(10, 3, fmt5(score));
  text_win(4, 4, "BEST");
  text_win(10, 4, fmt5(best));
  text_win(4, 6, "PRESS START");
  WY_REG = 40;
}

static void title(void) {
  state = ST_TITLE;
  HIDE_WIN;
  hide_all_sprites();
  SCY_REG = 0;
  draw_grid();
  text_bkg(5, 4, "PROBE HOP");
  text_bkg(3, 7, "BOUNCE ON THE");
  text_bkg(3, 8, "SIGNAL - CLIMB");
  text_bkg(4, 11, "PRESS START");
  text_bkg(4, 13, "BEST");
  text_bkg(9, 13, fmt5(best));
  text_bkg(2, 16, "BY LARS ZUMPE");
}

static void step(uint8_t keys) {
  uint8_t i;
  int16_t prev_feet, feet, ppx;
  // horizontal
  if (keys & J_LEFT) { vx -= VX_ACC; if (vx < -VX_MAX) vx = -VX_MAX; }
  else if (keys & J_RIGHT) { vx += VX_ACC; if (vx > VX_MAX) vx = VX_MAX; }
  else if (vx > 0) vx = vx > 2 ? vx - 2 : 0;
  else if (vx < 0) vx = vx < -2 ? vx + 2 : 0;
  px += vx;
  if (px < (-8 << FP)) px = 152 << FP;
  if (px > (152 << FP)) px = -8 << FP;
  // vertical
  prev_feet = (py >> FP) + 16;
  vy += GRAVITY; if (vy > FALL_MAX) vy = FALL_MAX;
  py += vy;
  feet = (py >> FP) + 16;
  ppx = px >> FP;
  if (vy > 0) {
    for (i = 0; i < NPLAT; i++) {
      Plat *p = &plats[i];
      if (!p->alive) continue;
      if (prev_feet <= p->y && feet >= p->y && ppx + 12 > p->x + 1 && ppx + 4 < p->x + 23) {
        py = (p->y - 16) << FP;
        if (p->type == T_SPRING && ppx + 8 >= p->x + 6 && ppx + 8 <= p->x + 18) { vy = SPRING_JUMP; snd_spring(); }
        else { vy = JUMP; snd_bounce(); }
        if (p->type == T_NOISE) { p->alive = 0; snd_break(); }
        break;
      }
    }
  }
  // moving platforms
  for (i = 0; i < NPLAT; i++) {
    Plat *p = &plats[i];
    if (!p->alive || !p->dx) continue;
    p->x += p->dx;
    if (p->x < 2) { p->x = 2; p->dx = 1; }
    if (p->x > 134) { p->x = 134; p->dx = -1; }
  }
  // camera
  if ((py >> FP) < CAM_LINE) {
    int16_t d = CAM_LINE - (py >> FP);
    py = CAM_LINE << FP;
    for (i = 0; i < NPLAT; i++) if (plats[i].alive) { plats[i].y += d; if (plats[i].y > 152) plats[i].alive = 0; }
    top_y += d;
    score = (score > 65000u) ? 65000u : score + d;
    scy -= (uint8_t)d; SCY_REG = scy;
    while (top_y > -8) spawn_one();
    hud();
  }
  if ((py >> FP) > 150) game_over();
}

void main(void) {
  uint8_t keys, prev = 0, pressed;
  DISPLAY_OFF;
  BGP_REG = 0xE4; OBP0_REG = 0xE4;
  SPRITES_8x8;
  load_graphics();
  load_best();
  snd_init();
  title();
  SHOW_BKG; SHOW_SPRITES;
  DISPLAY_ON;
  while (1) {
    vsync();
    keys = joypad();
    pressed = keys & ~prev;
    prev = keys;
    if (state == ST_TITLE) { if (pressed & J_START) start_game(); continue; }
    if (state == ST_OVER) { if (pressed & J_START) title(); continue; }
    if (state == ST_PAUSE) { if (pressed & J_START) { state = ST_PLAY; text_win(0, 0, " "); } continue; }
    if (pressed & J_START) { state = ST_PAUSE; text_win(0, 0, "-"); continue; }
    step(keys);
    if (state == ST_PLAY) draw_sprites();
  }
}
