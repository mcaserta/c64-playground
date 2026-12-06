# The Matrix Screensaver

## Available keys

| key | use                         |
| --- | --------------------------- |
| `B` | binary mode                 |
| `H` | hex mode                    |
| `D` | dna mode                    |
| `F` | full charset mode (default) |
| `A` | amber mode                  |
| `G` | green mode                  |
| `L` | lgbtq mode                  |
| `M` | message mode on/off         |
| `S` | sound: off, rain, drone     |
| `+` | faster                      |
| `-` | slower                      |
| `Q` | quit back to BASIC          |

Each key shows the current mode, colours and speed on the bottom row for a
couple of seconds.

In message mode the rain gathers into a phrase on the middle row, holds it, lets
it go and moves on to the next one. The phrases are in `phrases[]` in `main.c`.

Sound has two flavours on SID voices 1 and 2. Rain is a filtered noise hiss with
short noise bursts for drops, more of them when the screen is busy. Drone is a
low A and E whose filter follows the rain. In both, a message letter locking
makes itself heard. Voice 3 stays silent: its noise oscillator is the random
number source.

Works on PAL and NTSC machines; on NTSC every sixth frame is skipped so speeds
and timers match PAL.

## Build and run

`make` builds `matrix.prg` (needs cc65). `make run` builds it and starts it in
VICE (`x64sc`). `make debug` turns the border white while each frame's work
runs, so its height shows how much of the frame budget is used. `make d64`
writes `matrix.d64` for real hardware or an SD2IEC, crunched with exomizer when
it is installed.
