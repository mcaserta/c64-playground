CFLAGS = -O -Oi -Or -Os
VICE_ENV = GSETTINGS_SCHEMA_DIR=/opt/homebrew/share/glib-2.0/schemas

all: *.c *.s
	cl65 -C c64.cfg $(CFLAGS) -o matrix.prg *.c *.s c64.lib

# border turns white while a frame's work runs: its height is the CPU budget used
debug: *.c *.s
	cl65 -C c64.cfg $(CFLAGS) -DDEBUG_RASTER -o matrix.prg *.c *.s c64.lib

# disk image for real hardware or an SD2IEC; crunched with exomizer if installed
d64: all
	@rm -f matrix.d64 matrix.sfx.prg
	@if command -v exomizer >/dev/null; then \
		exomizer sfx basic -q -o matrix.sfx.prg matrix.prg && prg=matrix.sfx.prg; \
	else \
		echo "exomizer not found: writing the uncompressed prg"; prg=matrix.prg; \
	fi; \
	c1541 -format "matrix,mx" d64 matrix.d64 -write $$prg matrix >/dev/null && \
	c1541 -attach matrix.d64 -list 2>/dev/null | grep -E "^[0-9]"

clean:
	rm -rf *.o *.prg *.d64

# +saveres: don't write command-line options into the global vicerc on exit
# -joydev2 0: a WASD joystick key set would otherwise swallow A, D, S, W
run: all
	$(VICE_ENV) x64sc +saveres -joydev2 0 -autostartprgmode 1 matrix.prg

.PHONY: all debug d64 clean run
