#define PALETTE_SIZE 6

extern void cdecl rain_init(void); // respawn all comets, staggered
extern void cdecl rain_tick(void); // advance all comets by one tick

extern unsigned char displaymode;           // 0 full, 1 binary, 2 hex, 3 dna
extern unsigned char rowlimit;              // rows the rain may draw in
extern unsigned char palette[PALETTE_SIZE]; // colour by distance from the head

#define MSG_ROW 12 // must match rain.s and irq.s

extern unsigned char msg_on;      // non-zero: heads lock message letters
extern unsigned char msg_locked;  // number of locked cells
extern unsigned char msgtext[40]; // letters by column (screen codes), 0 = none
extern unsigned char locked[40];  // non-zero: that cell is locked

extern unsigned char heads; // heads drawn on screen in the last tick
