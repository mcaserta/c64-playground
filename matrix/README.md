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
| `+` | faster                      |
| `-` | slower                      |
| `Q` | quit back to BASIC          |

Each key shows the current mode, colours and speed on the bottom row for a
couple of seconds.

## Build and run

`make` builds `matrix.prg` (needs cc65). `make run` builds it and starts it in
VICE (`x64sc`). `make debug` turns the border white while each frame's work
runs, so its height shows how much of the frame budget is used.
