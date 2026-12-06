zp01            = $01           ; zero page address $01, used in the charset loading routine
charaddr        = $d018         ; character set memory address pointer

.import _d018_main               ; the raster IRQ re-applies this every frame

_lcc1:  ; load custom character set 1
.export _lcc1
        lda     zp01            ; this does some dark magic with
        ora     #4              ; the memory mapping in order to
        sta     zp01            ; make the VIC-II point to the
        lda     charaddr        ; character set we're loading
        and     #$f0            ; at $3000
        ora     #$0c
        sta     charaddr
        sta     _d018_main
        rts

_lcc2:  ; load custom character set 2
.export _lcc2
        lda     zp01            ; this does some dark magic with
        ora     #4              ; the memory mapping in order to
        sta     zp01            ; make the VIC-II point to the
        lda     charaddr        ; character set we're loading
        and     #$f0            ; at $2800
        ora     #$0a
        sta     charaddr
        sta     _d018_main
        rts

.segment "CHARSET1"
.incbin "../roms/matrix-mirrored.bin"

.segment "CHARSET2"
.incbin "../roms/matrix.bin"

; the charsets are loaded over the middle of the program area: fail the link
; if code, data or BSS ever grow into them instead of silently corrupting glyphs
.import __BSS_RUN__, __BSS_SIZE__
.assert __BSS_RUN__ + __BSS_SIZE__ <= $2800, lderror, "program overlaps CHARSET2 at $2800"
