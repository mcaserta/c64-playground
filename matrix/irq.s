; Raster IRQ: counts frames for the main loop and splits the charset so two
; text rows can use the plain, unmirrored charset: the message row (12) while
; message mode is on, and the status row (24) while the status shows.
;
; Four interrupts per frame, in raster order:
;   MSG_START  just before row 12    -> status charset, if a message is on
;   MSG_END    row 12's last line    -> main charset
;   STAT_START just before row 24    -> status charset, if the status is on
;   TOP_LINE   below the text area   -> main charset, frame counter++
;
; Text row r starts at raster line 51 + r * 8. The kernal IRQ preamble plus our
; code takes about one raster line, so starts trigger two lines early, and
; ends trigger on the row's 8th pixel line, which is blank in the font.

irqvec          = $0314         ; kernal IRQ vector
vicctl1         = $d011         ; bit 7 = raster compare bit 8
rasterln        = $d012         ; raster line (read) / compare line (write)
charaddr        = $d018         ; screen and charset pointer
vicirq          = $d019         ; IRQ status, write 1s to acknowledge
vicirqen        = $d01a         ; IRQ enable
kernalirq_end   = $ea81         ; restore Y, X, A and RTI

MSG_START       = 51 + 12 * 8 - 2      ; 145
MSG_END         = 51 + 12 * 8 + 6      ; 153
STAT_START      = 51 + 24 * 8 - 2      ; 241
TOP_LINE        = 251

.export _irq_install, _irq_remove
.export _frames, _d018_main, _d018_status, _status_on, _ntsc
.import _msg_on                 ; rain.s

.segment "DATA"

_frames:        .byte 0         ; incremented once per frame
_d018_main:     .byte $1c       ; $d018 for the rain (charset 1 at $3000)
_d018_status:   .byte $1a       ; $d018 for plain text (charset 2 at $2800)
_status_on:     .byte 0         ; non-zero: split the status row
_ntsc:          .byte 0         ; non-zero: 60 Hz, count only 5 frames in 6
ntscskip:       .byte 6
phase:          .byte 0         ; which of the four lines fires next
oldirq:         .word 0
saved_d018:     .byte 0

.segment "RODATA"

nextline:       .byte MSG_END, STAT_START, TOP_LINE, MSG_START

.segment "CODE"

_irq_install:
        sei
        lda     irqvec
        sta     oldirq
        lda     irqvec+1
        sta     oldirq+1
        lda     #<irq
        sta     irqvec
        lda     #>irq
        sta     irqvec+1
        lda     charaddr        ; remember BASIC's charset for the exit
        sta     saved_d018
        lda     #3              ; first interrupt: TOP_LINE
        sta     phase
        lda     #TOP_LINE
        sta     rasterln
        lda     vicctl1
        and     #$7f            ; compare lines are all < 256
        sta     vicctl1
        lda     #$01            ; raster IRQ on
        sta     vicirqen
        sta     vicirq          ; drop anything already pending
        cli
        rts

_irq_remove:
        sei
        lda     #0
        sta     vicirqen        ; raster IRQ off
        lda     #$01
        sta     vicirq
        lda     oldirq
        sta     irqvec
        lda     oldirq+1
        sta     irqvec+1
        lda     saved_d018
        and     #%11111101      ; cc65's startup switched BASIC to lowercase:
        sta     charaddr        ; hand back the uppercase set BASIC started with
        cli
        rts

irq:
        lda     vicirq
        and     #$01
        bne     @raster
        jmp     (oldirq)        ; CIA timer IRQ: keyboard scan, jiffy clock

@raster:
        sta     vicirq          ; acknowledge
        ldx     phase
        beq     @msgstart
        dex
        beq     @msgend
        dex
        beq     @statstart

        lda     _d018_main      ; 3: TOP_LINE
        sta     charaddr
        lda     _ntsc           ; on NTSC skip every 6th frame, so speeds and
        beq     @count          ; timers match PAL's 50 Hz
        dec     ntscskip
        bne     @count
        lda     #6
        sta     ntscskip
        jmp     @next
@count: inc     _frames
        jmp     @next

@msgstart:                      ; 0
        lda     _msg_on
        beq     @next
        lda     _d018_status
        sta     charaddr
        jmp     @next

@msgend:                        ; 1
        lda     _d018_main
        sta     charaddr
        jmp     @next

@statstart:                     ; 2
        lda     _status_on
        beq     @next
        lda     _d018_status
        sta     charaddr

@next:  ldx     phase
        lda     nextline,x
        sta     rasterln
        inx
        txa
        and     #$03
        sta     phase
        jmp     kernalirq_end
