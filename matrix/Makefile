
all: *.c *.s
	cl65 -C c64.cfg -o matrix.prg *.c *.s c64.lib

clean:
	rm -rf *.o *.prg

run: all
	GSETTINGS_SCHEMA_DIR=/opt/homebrew/share/glib-2.0/schemas x64sc -autostartprgmode 1 matrix.prg

.PHONY: all clean run
