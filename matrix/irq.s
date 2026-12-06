; Raster IRQ: counts frames for the main loop and splits the charset so the
; bottom text row (the status line) can use the plain, unmirrored charset.
;
; Two interrupts per frame:
;   TOP_LINE   (below the text area)  -> main charset, frame counter++
;   SPLIT_LINE (just before row 24)   -> status charset, if the status is on
;
; Row 24 starts at raster line 51 + 24 * 8 = 243. The kernal IRQ preamble plus
; our code takes about one raster line, so trigger two lines early.

irqvec          = $0314         ; kernal IRQ vector
vicctl1         = $d011         ; bit 7 = raster compare bit 8
rasterln        = $d012         ; raster line (read) / compare line (write)
charaddr        = $d018         ; screen and charset pointer
vicirq          = $d019         ; IRQ status, write 1s to acknowledge
vicirqen        = $d01a         ; IRQ enable
kernalirq_end   = $ea81         ; restore Y, X, A and RTI

TOP_LINE        = 251
SPLIT_LINE      = 241

.export _irq_install, _irq_remove
.export _frames, _d018_main, _d018_status, _status_on

.segment "DATA"

_frames:        .byte 0         ; incremented once per frame
_d018_main:     .byte $1c       ; $d018 for the rain (charset 1 at $3000)
_d018_status:   .byte $1a       ; $d018 for the status row (charset 2 at $2800)
_status_on:     .byte 0         ; non-zero: split to the status charset
phase:          .byte 0         ; 0: next IRQ is TOP_LINE, 1: SPLIT_LINE
oldirq:         .word 0
saved_d018:     .byte 0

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
        lda     #0
        sta     phase
        lda     #TOP_LINE
        sta     rasterln
        lda     vicctl1
        and     #$7f            ; compare line < 256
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
        lda     phase
        bne     @split

        lda     _d018_main      ; TOP_LINE
        sta     charaddr
        inc     _frames
        lda     #SPLIT_LINE
        sta     rasterln
        lda     #1
        sta     phase
        jmp     kernalirq_end

@split:
        lda     _status_on      ; SPLIT_LINE
        beq     @nosplit
        lda     _d018_status
        sta     charaddr
@nosplit:
        lda     #TOP_LINE
        sta     rasterln
        lda     #0
        sta     phase
        jmp     kernalirq_end
