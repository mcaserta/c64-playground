#include <c64.h>
#include <cbm.h>
#include "rain.h"
#include "random.h"
#include "sound.h"

// Two sounds on voices 1 and 2; voice 3 stays the noise source for prng().
//
// Rain: voice 1 is a steady noise hiss through the low-pass filter, opening
// with the amount of rain on screen and jittered so it doesn't sound like
// static. Voice 2 fires short noise bursts at random, the individual drops,
// more of them when the screen is busy. A message letter locking lands a
// heavier drop.
//
// Drone: a low A and E on voices 1 and 2 through the filter, which follows the
// rain and swells when a message letter locks.

#define SND_OFF   0
#define SND_RAIN  1
#define SND_DRONE 2
#define SND_COUNT 3

#define WAVE_SAW   0x20
#define WAVE_PULSE 0x40
#define WAVE_NOISE 0x80
#define GATE       0x01

#define MODE_LP   0x10
#define VOICE3OFF 0x80        // keep the noise voice out of the mix

// SID frequency register = Hz * 2^24 / clock (PAL 985248 Hz, NTSC 1022727 Hz)
#define A1_PAL  937           // 55 Hz
#define E2_PAL  1403          // 82.4 Hz, a fifth above
#define A1_NTSC 902
#define E2_NTSC 1352

// rain
#define HISS_FREQ    0x4800   // noise clock: higher is a finer, brighter hiss
#define HISS_CUTOFF  24       // filter floor; heads on screen open it from here
#define DROP_CHANCE  40       // out of 256 per tick, plus 2 per head on screen
#define DROP_FREQ    0x0C00   // lowest drop noise clock, plus a random 0..0x3FC0
#define LOCK_FREQ    0x0500   // the heavier drop when a letter locks

// drone
#define DRONE_CUTOFF 16
#define LOCK_BUMP    48       // filter swell when a message letter locks

static unsigned char mode;
static unsigned int a1, e2;
static unsigned char cutoff;
static unsigned char lfo;     // drone: free-running phase, one step per tick
static unsigned char bump;    // drone: decaying swell
static unsigned char lastlocked;
static unsigned char dropgate; // rain: a drop's gate is open, close it next tick

static const char *const names[SND_COUNT] = { "", "rain", "drone" };

void sound_init(unsigned char tv) {
  if (tv == TV_NTSC) {
    a1 = A1_NTSC;
    e2 = E2_NTSC;
  } else {
    a1 = A1_PAL;
    e2 = E2_PAL;
  }
}

static void silence(void) {
  SID.v1.ctrl = 0;
  SID.v2.ctrl = 0;
  SID.amp = 0;
}

static void setcutoff(unsigned char target) {
  // glide towards the target so changes don't click
  if (target > cutoff) {
    cutoff += (target - cutoff + 7) >> 3;
  } else if (target < cutoff) {
    cutoff -= (cutoff - target + 7) >> 3;
  }
  SID.flt_freq = (unsigned int)cutoff << 8;
}

static void patter_start(void) {
  cutoff = HISS_CUTOFF;
  dropgate = 0;
  SID.v1.freq = HISS_FREQ;
  SID.v1.ad = 0x90;           // fade the hiss in over ~250 ms
  SID.v1.sr = 0x68;           // sustain 6: the hiss sits under the drops
  SID.v2.sr = 0x00;           // drops: no sustain, quick release
  SID.flt_freq = (unsigned int)cutoff << 8;
  SID.flt_ctrl = 0x21;        // light resonance, filter the hiss only
  SID.amp = VOICE3OFF | MODE_LP | 15;
  SID.v1.ctrl = WAVE_NOISE | GATE;
}

static void drop(unsigned int freq, unsigned char decay) {
  SID.v2.freq = freq;
  SID.v2.ad = decay;          // attack 0: a hit, then decay to silence
  SID.v2.ctrl = WAVE_NOISE | GATE;
  dropgate = 1;
}

static void patter_tick(void) {
  setcutoff(HISS_CUTOFF + heads + (prng() & 15));

  if (dropgate) {             // the envelope needs a gate-off to retrigger
    SID.v2.ctrl = WAVE_NOISE;
    dropgate = 0;
    return;
  }
  if (msg_locked > lastlocked) {
    drop(LOCK_FREQ, 0x05);    // a heavier drop, ~170 ms
  } else if (prng() < DROP_CHANCE + heads * 2) {
    drop(DROP_FREQ + ((unsigned int)(prng() & 0xFF) << 6), 1 + (prng() & 3));
  }
}

static void drone_start(void) {
  cutoff = DRONE_CUTOFF;
  bump = 0;
  SID.v1.freq = a1;
  SID.v1.ad = 0xA0;           // slow attack, no decay
  SID.v1.sr = 0xFA;           // full sustain, long release
  SID.v2.freq = e2;
  SID.v2.pw = 0x0800;
  SID.v2.ad = 0xA0;
  SID.v2.sr = 0xFA;
  SID.flt_freq = (unsigned int)cutoff << 8;
  SID.flt_ctrl = 0xA3;        // resonance 10, filter voices 1 and 2
  SID.amp = VOICE3OFF | MODE_LP | 12;
  SID.v1.ctrl = WAVE_SAW | GATE;
  SID.v2.ctrl = WAVE_PULSE | GATE;
}

static void drone_tick(void) {
  unsigned char tri;

  if (msg_locked > lastlocked) bump = LOCK_BUMP;

  ++lfo;
  tri = lfo;
  if (tri & 0x80) tri = ~tri; // triangle 0..127
  tri >>= 2;                  // 0..31

  setcutoff(DRONE_CUTOFF + heads + tri + bump);
  if (bump) bump -= 2;

  // slow pulse-width sweep on voice 2: the classic SID pad shimmer
  SID.v2.pw = 0x0400 + ((unsigned int)tri << 6);
}

// Off -> rain -> drone -> off.
void sound_cycle(void) {
  silence();
  if (++mode == SND_COUNT) mode = SND_OFF;
  lastlocked = msg_locked;
  if (mode == SND_RAIN) patter_start();
  if (mode == SND_DRONE) drone_start();
}

const char *sound_name(void) {
  return names[mode];
}

void sound_tick(void) {
  if (mode == SND_RAIN) patter_tick();
  if (mode == SND_DRONE) drone_tick();
  lastlocked = msg_locked;
}

void sound_off(void) {
  silence();
  mode = SND_OFF;
}
