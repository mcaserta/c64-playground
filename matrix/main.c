#include <c64.h>
#include <conio.h>
#include <stdlib.h>
#include <string.h>
#include "init.h"
#include "irq.h"
#include "rain.h"
#include "sound.h"

#define TRUE 1

// display modes (rain.s reads displaymode)
#define DM_FUL 0
#define DM_BIN 1
#define DM_HEX 2
#define DM_DNA 3

#define COLOR_MODE_GREEN 0
#define COLOR_MODE_AMBER 1
#define COLOR_MODE_LGBTQ 2

#define ROWS 25
#define COLS 40

#define SCREEN ((unsigned char *)0x0400)
#define COLRAM ((unsigned char *)0xD800)

#define MIN_SPEED 1
#define MAX_SPEED 8

#define STATUS_ROW (ROWS - 1)
#define STATUS_FRAMES 120 // ~2.4 s on PAL

// screen codes, not PETSCII: we write straight to screen memory
#define SC_SPACE 32

// Colour by distance from the head:
// [0] head, [1] [2] just behind it, [3] body, [4] second-to-last, [5] last.
// BODY means "use the comet's own body colour".
#define BODY 0xFF

static const unsigned char fade[3][PALETTE_SIZE] = {
  // green: white, light green, green ... grey, dark grey
  { COLOR_WHITE, COLOR_LIGHTGREEN, COLOR_GREEN, COLOR_GREEN, COLOR_GRAY2, COLOR_GRAY1 },
  // amber: white, yellow, orange ... red, brown
  { COLOR_WHITE, COLOR_YELLOW, COLOR_ORANGE, COLOR_ORANGE, COLOR_RED, COLOR_BROWN },
  // lgbtq: white head, per-comet colour, dark grey at the very end
  { COLOR_WHITE, BODY, BODY, BODY, BODY, COLOR_GRAY1 },
};

static unsigned char colormode = COLOR_MODE_GREEN;
static unsigned char speed = 2; // frames per tick
static unsigned char statustimer; // frames left to show the status row

// Message mode: rain gathers into a phrase, holds it, lets it go, repeats.
// Placeholder phrases: put your own here (letters, digits, spaces).
static const char *const phrases[] = { "wake up", "knock knock", "hello c64" };
#define NUM_PHRASES (sizeof(phrases) / sizeof(phrases[0]))
#define HOLD_TICKS 100  // ~4 s at the default speed
#define PAUSE_TICKS 75  // ~3 s of plain rain between phrases

#define MSG_OFF 0
#define MSG_GATHER 1
#define MSG_HOLD 2
#define MSG_PAUSE 3

static unsigned char msgstate = MSG_OFF;
static unsigned char msgtimer;
static unsigned char msgtarget; // letters in the current phrase
static unsigned char phrase;

static void waitframes(unsigned char n) {
  unsigned char f = frames;

  while (n--) {
    while (frames == f) ;
    f = frames;
  }
}

static const char *const modenames[] = { "full", "binary", "hex", "dna" };
static const char *const colornames[] = { "green", "amber", "lgbtq" };

// PETSCII letters to screen codes; digits and space are the same in both.
// An if, not a ternary: cc65 2.18 -O miscompiled a ternary store in this code.
static unsigned char toscreen(unsigned char ch) {
  if (ch >= 0x41 && ch <= 0x5A) ch -= 0x40;
  return ch;
}

// Write a C string (cc65 PETSCII) to screen as screen codes, return the end.
static unsigned char *puttext(unsigned char *p, const char *s) {
  unsigned char ch;

  while ((ch = *s++)) {
    *p++ = toscreen(ch);
  }
  return p;
}

// Lay out the current phrase on the message row and start gathering it.
static void msg_start(void) {
  const char *s = phrases[phrase];
  unsigned char *row = SCREEN + MSG_ROW * COLS;
  unsigned char col;
  unsigned char ch;

  // Sweep up letters of the previous phrase that no tail has passed over yet,
  // or they'd read as part of this one.
  for (col = 0; col < COLS; col++) {
    if (msgtext[col] && row[col] == msgtext[col]) row[col] = SC_SPACE;
  }

  col = (COLS - strlen(s)) / 2;
  memset(msgtext, 0, COLS);
  memset(locked, 0, COLS);
  msg_locked = 0;
  msgtarget = 0;
  while ((ch = *s++)) {
    if (ch != ' ') {
      msgtext[col] = toscreen(ch);
      ++msgtarget;
    }
    ++col;
  }
  msg_on = 1;
  msgstate = MSG_GATHER;
}

// Hand the locked letters back to the rain, dimmed like the end of a tail.
static void msg_release(void) {
  unsigned char i;

  msg_on = 0;
  for (i = 0; i < COLS; i++) {
    if (locked[i]) {
      locked[i] = 0;
      COLRAM[MSG_ROW * COLS + i] = palette[PALETTE_SIZE - 1];
    }
  }
}

static void msg_tick(void) {
  switch (msgstate) {
    case MSG_GATHER:
      if (msg_locked == msgtarget) {
        msgstate = MSG_HOLD;
        msgtimer = HOLD_TICKS;
      }
      break;
    case MSG_HOLD:
      if (--msgtimer == 0) {
        msg_release();
        phrase = (phrase + 1) % NUM_PHRASES;
        msgstate = MSG_PAUSE;
        msgtimer = PAUSE_TICKS;
      }
      break;
    case MSG_PAUSE:
      if (--msgtimer == 0) {
        msg_start();
      }
      break;
  }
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
  *p++ = '0' + (MAX_SPEED + 1 - speed); // higher is faster
  if (msgstate != MSG_OFF) {
    p = puttext(p, "  msg");
  }
  if (*sound_name()) {
    p = puttext(p, "  ");
    puttext(p, sound_name());
  }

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
  memcpy(palette, fade[colormode], PALETTE_SIZE);
  clrscr();
  rain_init();
  if (msgstate != MSG_OFF) {
    msg_start(); // the screen was cleared: gather the phrase again
  }
}

int main(void) {
  init();
  reset();
  showstatus();

  do {
    if (kbhit()) {
      switch (cgetc()) {
        case 'a': colormode = COLOR_MODE_AMBER; reset(); break;
        case 'b': displaymode = DM_BIN; lcc2(); reset(); break;
        case 'd': displaymode = DM_DNA; lcc2(); reset(); break;
        case 'f': displaymode = DM_FUL; lcc1(); reset(); break;
        case 'g': colormode = COLOR_MODE_GREEN; reset(); break;
        case 'h': displaymode = DM_HEX; lcc2(); reset(); break;
        case 'l': colormode = COLOR_MODE_LGBTQ; reset(); break;
        case '+': if (speed > MIN_SPEED) speed--; break;
        case '-': if (speed < MAX_SPEED) speed++; break;
        case 'm':
          if (msgstate == MSG_OFF) {
            msg_start();
          } else {
            msg_release();
            msgstate = MSG_OFF;
          }
          break;
        case 's': sound_cycle(); break;
        case 'q': sound_off(); restore(); return EXIT_SUCCESS;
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
    rain_tick();
    msg_tick();
    sound_tick();
#ifdef DEBUG_RASTER
    VIC.bordercolor = COLOR_BLACK;
#endif
  } while (TRUE);

  return EXIT_SUCCESS;
}
