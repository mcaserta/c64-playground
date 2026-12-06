#include <c64.h>
#include <cbm.h>
#include <conio.h>
#include <stdio.h>
#include <stdlib.h>
#include "init.h"
#include "irq.h"
#include "random.h"
#include "sound.h"

static unsigned char oldbg, oldborder, oldtext;

void init(void) {
    clrscr(); // clear screen
    oldbg = bgcolor(COLOR_BLACK);
    oldborder = bordercolor(COLOR_BLACK);
    oldtext = textcolor(COLOR_WHITE);
    ntsc = get_tv() == TV_NTSC; // the IRQ evens 60 Hz out to 50 ticks/s
    sound_init(get_tv());
    irq_install(); // before lcc1, so it remembers BASIC's charset
    lcc1(); // load custom charset 1
    sids(); // setup sid for pseudo random number generation
}

// Put things back the way BASIC had them, so quitting lands on a usable screen.
void restore(void) {
    irq_remove(); // also restores the original charset
    SID.v3.ctrl = 0; // stop the noise oscillator
    bgcolor(oldbg);
    bordercolor(oldborder);
    textcolor(oldtext);
    clrscr();
}
