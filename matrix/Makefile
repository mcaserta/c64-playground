CFLAGS = -O -Oi -Or -Os

all: *.c *.s
	cl65 -C c64.cfg $(CFLAGS) -o matrix.prg *.c *.s c64.lib

# border turns white while a frame's work runs: its height is the CPU budget used
debug: *.c *.s
	cl65 -C c64.cfg $(CFLAGS) -DDEBUG_RASTER -o matrix.prg *.c *.s c64.lib

clean:
	rm -rf *.o *.prg

run: all
	GSETTINGS_SCHEMA_DIR=/opt/homebrew/share/glib-2.0/schemas x64sc +saveres -joydev2 0 -autostartprgmode 1 matrix.prg

.PHONY: all debug clean run
