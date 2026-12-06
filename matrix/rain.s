; The rain itself: per-tick comet update, in assembly because the cc65 version
; spent most of its time shuffling arguments on the C stack.
;
; Comets are stored as parallel arrays (one array per field) so every field of
; comet X is just `lda field,x`.
;
; C sets _displaymode, _palette and _rowlimit; everything else is private.
;
; Message mode: C fills _msgtext (screen codes, 0 = no letter) and sets
; _msg_on. When a comet head lands on row MSG_ROW in a column with a letter,
; that cell locks: it shows the letter and the rain no longer touches it.
; _msg_locked counts locked cells; C clears _locked to release them.

.export _rain_init, _rain_tick
.export _displaymode, _palette, _rowlimit
.export _msg_on, _msg_locked, _msgtext, _locked
.export _heads
.import _prng                   ; random.s: A = random byte, X = 0
.importzp ptr1, ptr2, tmp1, tmp3, tmp4

NUM_COMETS      = 80            ; must stay below 128 (loops use bpl)
ROWS            = 25
COLS            = 40
SCREEN          = $0400
COLRAM          = $d800
SC_SPACE        = 32
BODY            = $ff           ; palette entry meaning "the comet's own colour"
MUTATIONS       = 6             ; tail glyphs re-rolled per tick
MAX_DELAY_MASK  = 63            ; first-wave stagger, in ticks
MSG_ROW         = 12            ; must match main.c
MSG_SCREEN      = SCREEN + MSG_ROW * COLS
MSG_COLRAM      = COLRAM + MSG_ROW * COLS

; palette slots, by distance from the head
P_HEAD          = 0
P_BODY          = 3
P_END1          = 4             ; second-to-last tail cell
P_END2          = 5             ; last tail cell

.segment "DATA"

_displaymode:   .byte 0         ; 0 full, 1 binary, 2 hex, 3 dna
_rowlimit:      .byte ROWS      ; rows the rain may draw in (24 while the status shows)
_palette:       .byte 1, 13, 5, 5, 12, 11
_msg_on:        .byte 0         ; non-zero: lock letters as heads pass

.segment "RODATA"

rowlo:
.repeat ROWS, i
        .byte <(i * COLS)
.endrepeat
rowhi:
.repeat ROWS, i
        .byte >(i * COLS)
.endrepeat
dnatab:         .byte 1, 3, 7, 20                       ; a c g t
rainbow:        .byte 2, 8, 7, 13, 5, 3, 14, 4          ; lgbtq body colours

.segment "BSS"

idx:            .res 1          ; current comet
cx:             .res NUM_COMETS ; head column
cy:             .res NUM_COMETS ; head row, runs past the bottom while the tail drains
ccount:         .res NUM_COMETS ; ticks since the last step
ccycles:        .res NUM_COMETS ; ticks per step
clen:           .res NUM_COMETS ; tail length, not counting the head
cbody:          .res NUM_COMETS ; body colour (lgbtq)
cdelay:         .res NUM_COMETS ; ticks to wait before starting
_msgtext:       .res COLS       ; message letters by column, 0 = none
_locked:        .res COLS       ; non-zero: that message cell is locked
_msg_locked:    .res 1          ; number of locked cells
_heads:         .res 1          ; heads drawn on screen in the last tick

.segment "CODE"

; void rain_init(void): respawn every comet with a random start delay
_rain_init:
        ldx     #NUM_COMETS - 1
@loop:  stx     idx
        jsr     spawn
        jsr     _prng
        and     #MAX_DELAY_MASK
        ldx     idx
        sta     cdelay,x
        dex
        bpl     @loop
        rts

; void rain_tick(void): advance every comet by one tick, then mutate tails
_rain_tick:
        lda     #0
        sta     _heads
        ldx     #NUM_COMETS - 1
@loop:  stx     idx
        lda     cdelay,x
        beq     @active
        dec     cdelay,x
        jmp     @next
@active:
        inc     ccount,x
        lda     ccount,x
        cmp     ccycles,x
        bcc     @flicker
        lda     #0
        sta     ccount,x
        jsr     step
        jmp     @next
@flicker:
        jsr     sethead         ; the head flickers between steps
@next:  ldx     idx
        dex
        bpl     @loop
        ; fall through

; Re-roll the glyph of a few random tail cells, like the film's rain does.
mutate:
        lda     #MUTATIONS
        sta     tmp4
@pick:  jsr     _prng
        and     #$7f
        cmp     #NUM_COMETS
        bcs     @pick
        sta     idx
        jsr     _prng
        and     #$0f            ; distance 1..15 (0 is the head: skip it)
        beq     @skip
        ldx     idx
        cmp     clen,x
        beq     @ok
        bcs     @skip           ; past the tail
@ok:    jsr     cellp
        bcs     @skip
        jsr     randglyph
        ldy     #0
        sta     (ptr2),y
@skip:  dec     tmp4
        bne     @pick
        rts

; Move comet idx down one row and repaint the cells whose colour changes.
step:
        inc     cy,x
        lda     cy,x            ; head landing on a message letter locks it
        cmp     #MSG_ROW
        bne     @nolock
        lda     _msg_on
        beq     @nolock
        ldy     cx,x
        lda     _locked,y
        bne     @nolock
        lda     _msgtext,y
        beq     @nolock
        sta     MSG_SCREEN,y
        lda     _palette + P_HEAD
        sta     MSG_COLRAM,y
        lda     #1
        sta     _locked,y
        inc     _msg_locked
@nolock:
        jsr     sethead
        lda     #1
        ldy     #1
        jsr     setcol
        lda     #2
        ldy     #2
        jsr     setcol
        lda     #3
        ldy     #P_BODY
        jsr     setcol
        lda     clen,x
        sec
        sbc     #1
        ldy     #P_END1
        jsr     setcol
        lda     clen,x
        ldy     #P_END2
        jsr     setcol
        lda     clen,x          ; erase the cell that just left the tail
        clc
        adc     #1
        jsr     cellp
        bcs     @noerase
        lda     #SC_SPACE
        ldy     #0
        sta     (ptr2),y
@noerase:
        lda     clen,x          ; restart once the tail has drained off the
        clc                     ; bottom: y > ROWS + len
        adc     #ROWS
        cmp     cy,x
        bcs     @done
        jsr     spawn
@done:  rts

; New glyph in the head cell of comet idx. Preserves X.
sethead:
        lda     #0
        jsr     cellp
        bcs     @done
        jsr     randglyph
        ldy     #0
        sta     (ptr2),y
        lda     _palette + P_HEAD
        sta     (ptr1),y
        inc     _heads
        ldx     idx
@done:  rts

; Colour the cell A rows above the head of comet X with palette slot Y.
; Preserves X.
setcol:
        sty     tmp3
        jsr     cellp
        bcs     @done
        ldy     tmp3
        lda     _palette,y
        cmp     #BODY
        bne     @store
        lda     cbody,x
@store: ldy     #0
        sta     (ptr1),y
@done:  rts

; Cell A rows above the head of comet X.
; Out: carry clear, ptr1 = colour RAM address, ptr2 = screen address;
;      carry set if the cell is off screen (or in the status row).
; Preserves X.
cellp:
        sta     tmp1
        lda     cy,x
        sec
        sbc     tmp1
        bcc     @off            ; above the top
        cmp     _rowlimit
        bcs     @off            ; below the bottom
        cmp     #MSG_ROW
        bne     @free
        ldy     cx,x            ; locked message cells belong to the message
        lda     _locked,y
        bne     @off
        lda     #MSG_ROW
@free:  tay
        lda     rowlo,y
        clc
        adc     cx,x
        sta     ptr1
        sta     ptr2
        lda     rowhi,y
        adc     #0              ; at most 3: carry ends up clear
        tay
        adc     #>COLRAM
        sta     ptr1+1
        tya
        adc     #>SCREEN
        sta     ptr2+1
        clc
        rts
@off:   sec
        rts

; A = random glyph (screen code) for the current display mode. Clobbers X, Y.
randglyph:
        jsr     _prng
        ldy     _displaymode
        beq     @done           ; full: every screen code is a glyph
        dey
        bne     @nobin
        asl     a               ; binary: bit 7 picks '0' or '1'
        lda     #48
        adc     #0
        rts
@nobin: dey
        bne     @dna
        lsr     a               ; hex: high nibble
        lsr     a
        lsr     a
        lsr     a
        cmp     #10
        bcs     @af
        adc     #48             ; '0'-'9' (carry clear)
        rts
@af:    sbc     #9              ; 'A'-'F' are screen codes 1-6 (carry set)
        rts
@dna:   lsr     a
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        tay
        lda     dnatab,y
@done:  rts

; Respawn comet idx at the top of a random column.
spawn:
@col:   jsr     _prng
        lsr     a
        lsr     a
        cmp     #COLS
        bcs     @col
        ldx     idx
        sta     cx,x
        lda     #0
        sta     cy,x
        sta     ccount,x
        jsr     _prng           ; ticks per step: 3..15
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        cmp     #4
        bcs     :+
        lda     #3
:       ldx     idx
        sta     ccycles,x
        jsr     _prng           ; tail length: 6..15
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        cmp     #7
        bcs     :+
        lda     #6
:       ldx     idx
        sta     clen,x
        jsr     _prng
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        tay
        lda     rainbow,y
        ldx     idx
        sta     cbody,x
        rts
