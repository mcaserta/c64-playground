#include <c64.h>
#include <conio.h>
#include <stdlib.h>
#include "init.h"
#include "irq.h"
#include "random.h"

#define TRUE 1

// display modes
#define DM_FUL 0
#define DM_BIN 1
#define DM_HEX 2
#define DM_DNA 3

#define COLOR_MODE_GREEN 0
#define COLOR_MODE_AMBER 1
#define COLOR_MODE_LGBTQ 2

#define NUM_COMETS 80

#define ROWS 25
#define COLS 40

#define SCREEN ((unsigned char *)0x0400)
#define COLRAM ((unsigned char *)0xD800)

#define MIN_SPEED 1
#define MAX_SPEED 8

#define STATUS_ROW (ROWS - 1)
#define STATUS_FRAMES 120 // ~2.4 s on PAL

// tail cells whose glyph gets re-rolled each tick
#define MUTATIONS 6

// screen codes, not PETSCII: we write straight to screen memory
#define SC_SPACE 32

typedef struct {
  unsigned char x;      // head column
  unsigned char y;      // head row (may be past the bottom while the tail drains)
  unsigned char count;  // ticks since the last step
  unsigned char cycles; // ticks per step
  unsigned char len;    // tail length, not counting the head
  unsigned char body;   // body colour (only varies in lgbtq mode)
} comet_t;

// Colour by distance from the head:
// [0] head, [1] [2] just behind it, [3] body, [4] second-to-last, [5] last.
// BODY means "use the comet's own body colour".
#define BODY 0xFF
#define F_HEAD 0
#define F_BODY 3
#define F_END1 4
#define F_END2 5

static const unsigned char fade[3][6] = {
  // green: white, light green, green ... grey, dark grey
  { COLOR_WHITE, COLOR_LIGHTGREEN, COLOR_GREEN, COLOR_GREEN, COLOR_GRAY2, COLOR_GRAY1 },
  // amber: white, yellow, orange ... red, brown
  { COLOR_WHITE, COLOR_YELLOW, COLOR_ORANGE, COLOR_ORANGE, COLOR_RED, COLOR_BROWN },
  // lgbtq: white head, per-comet colour, dark grey at the very end
  { COLOR_WHITE, BODY, BODY, BODY, BODY, COLOR_GRAY1 },
};

static const unsigned char rainbow[8] = {
  COLOR_RED, COLOR_ORANGE, COLOR_YELLOW, COLOR_LIGHTGREEN,
  COLOR_GREEN, COLOR_CYAN, COLOR_LIGHTBLUE, COLOR_PURPLE,
};

static const unsigned char dna[4] = { 1, 3, 7, 20 }; // a c g t

static unsigned char displaymode = DM_FUL;
static unsigned char colormode = COLOR_MODE_GREEN;
static unsigned char speed = 2; // frames per tick
static unsigned char statustimer; // frames left to show the status row
static unsigned char rowlimit = ROWS; // rows the rain may draw in
static comet_t comets[NUM_COMETS];
static unsigned int rowoff[ROWS];

// current comet, shared with the plot helpers to keep argument passing cheap
static comet_t *c;

static unsigned char randglyph(void) {
  unsigned char glyph = prng();

  switch (displaymode) {
    case DM_BIN: return 48 + (glyph >> 7);       // '0' '1'
    case DM_HEX:
      glyph = glyph >> 4;
      return glyph < 10 ? 48 + glyph : glyph - 9; // '0'-'9', 'A'-'F'
    case DM_DNA: return dna[glyph >> 6];
  }
  return glyph; // full charset: every screen code is a glyph
}

static unsigned char randcolumn(void) {
  unsigned char col;

  do {
    col = prng() >> 2;
  } while (col >= COLS);

  return col;
}

static unsigned char randcycles(void) {
  unsigned char cycles = prng() >> 4;
  return cycles < 4 ? 3 : cycles;
}

static unsigned char randlen(void) {
  unsigned char len = prng() >> 4;
  return len < 7 ? 6 : len;
}

static void spawn(comet_t *p) {
  p->x = randcolumn();
  p->y = 0;
  p->count = 0;
  p->cycles = randcycles();
  p->len = randlen();
  p->body = rainbow[prng() >> 5];
}

static void initcomets(void) {
  unsigned char i;

  for (i = 0; i < NUM_COMETS; i++) {
    spawn(&comets[i]);
  }
}

// Colour-RAM address of the cell d rows above the current comet's head,
// or 0 if that cell is off screen. Screen RAM is at the same offset from
// SCREEN, i.e. cell - (COLRAM - SCREEN).
static unsigned char *cell(unsigned char d) {
  unsigned char row;

  if (d > c->y) return 0;
  row = c->y - d;
  if (row >= rowlimit) return 0;
  return COLRAM + rowoff[row] + c->x;
}

#define SCREEN_OF(p) ((p) - (COLRAM - SCREEN))

// Note: no ternary here. cc65 2.18 -O miscompiles
// `*p = color == BODY ? c->body : color;` (the else branch reloads the
// wrong stack slot and writes the offset's high byte as the colour).
static void setcolor(unsigned char d, unsigned char f) {
  unsigned char *p = cell(d);
  unsigned char color;

  if (!p) return;
  color = fade[colormode][f];
  if (color == BODY) {
    color = c->body;
  }
  *p = color;
}

static void sethead(void) {
  unsigned char *p = cell(0);

  if (!p) return;
  *SCREEN_OF(p) = randglyph();
  *p = fade[colormode][F_HEAD];
}

static void step(void) {
  unsigned char *p;

  c->y++;
  sethead();
  setcolor(1, 1);
  setcolor(2, 2);
  setcolor(3, F_BODY);
  setcolor(c->len - 1, F_END1);
  setcolor(c->len, F_END2);

  p = cell(c->len + 1);
  if (p) *SCREEN_OF(p) = SC_SPACE;

  // restart once the tail has drained off the bottom row
  if (c->y > ROWS + c->len) {
    spawn(c);
  }
}

// Re-roll the glyph of a few random tail cells, like the film's rain does.
static void mutate(void) {
  unsigned char n, i, d;
  unsigned char *p;

  for (n = 0; n < MUTATIONS; n++) {
    do {
      i = prng() & 0x7F;
    } while (i >= NUM_COMETS);
    c = &comets[i];
    d = prng() & 0x0F;
    if (d == 0 || d > c->len) continue; // leave the head alone
    p = cell(d);
    if (p) *SCREEN_OF(p) = randglyph();
  }
}

static void waitframes(unsigned char n) {
  unsigned char f = frames;

  while (n--) {
    while (frames == f) ;
    f = frames;
  }
}

static const char *const modenames[] = { "full", "binary", "hex", "dna" };
static const char *const colornames[] = { "green", "amber", "lgbtq" };

// Write a C string (cc65 PETSCII) to screen as screen codes, return the end.
static unsigned char *puttext(unsigned char *p, const char *s) {
  unsigned char ch;

  while ((ch = *s++)) {
    if (ch >= 0x41 && ch <= 0x5A) ch -= 0x40; // PETSCII letters to screen codes
    *p++ = ch;
  }
  return p;
}

// The status row uses charset 2 (unmirrored) via the raster split in irq.s.
static void showstatus(void) {
  unsigned char *row = SCREEN + STATUS_ROW * COLS;
  unsigned char *p = row;
  unsigned char i;

  for (i = 0; i < COLS; i++) {
    row[i] = SC_SPACE;
    COLRAM[STATUS_ROW * COLS + i] = COLOR_GRAY3;
  }
  p = puttext(p + 1, modenames[displaymode]);
  p = puttext(p, "  ");
  p = puttext(p, colornames[colormode]);
  p = puttext(p, "  speed ");
  *p = '0' + (MAX_SPEED + 1 - speed); // higher is faster

  rowlimit = STATUS_ROW;
  statustimer = STATUS_FRAMES;
  status_on = 1;
}

static void hidestatus(void) {
  unsigned char *row = SCREEN + STATUS_ROW * COLS;
  unsigned char i;

  status_on = 0;
  rowlimit = ROWS;
  for (i = 0; i < COLS; i++) {
    row[i] = SC_SPACE;
  }
}

static void reset(void) {
  clrscr();
  initcomets();
}

int main(void) {
  unsigned char i;

  for (i = 0; i < ROWS; i++) {
    rowoff[i] = i * COLS;
  }

  init();
  reset();
  showstatus();

  do {
    if (kbhit()) {
      i = cgetc();
      switch (i) {
        case 'a': colormode = COLOR_MODE_AMBER; reset(); break;
        case 'b': displaymode = DM_BIN; lcc2(); reset(); break;
        case 'd': displaymode = DM_DNA; lcc2(); reset(); break;
        case 'f': displaymode = DM_FUL; lcc1(); reset(); break;
        case 'g': colormode = COLOR_MODE_GREEN; reset(); break;
        case 'h': displaymode = DM_HEX; lcc2(); reset(); break;
        case 'l': colormode = COLOR_MODE_LGBTQ; reset(); break;
        case '+': if (speed > MIN_SPEED) speed--; break;
        case '-': if (speed < MAX_SPEED) speed++; break;
        case 'q': restore(); return EXIT_SUCCESS;
      }
      showstatus();
    }

    waitframes(speed);

    if (statustimer) {
      if (statustimer <= speed) {
        statustimer = 0;
        hidestatus();
      } else {
        statustimer -= speed;
      }
    }
#ifdef DEBUG_RASTER
    VIC.bordercolor = COLOR_WHITE;
#endif

    for (i = 0, c = comets; i < NUM_COMETS; i++, c++) {
      if (++c->count >= c->cycles) {
        c->count = 0;
        step();
      } else {
        sethead(); // the head flickers between steps
      }
    }

    mutate();

#ifdef DEBUG_RASTER
    VIC.bordercolor = COLOR_BLACK;
#endif
  } while (TRUE);

  return EXIT_SUCCESS;
}
