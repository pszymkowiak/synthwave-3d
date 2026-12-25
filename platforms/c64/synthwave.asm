; The synthwave scene on a Commodore 64 (PAL).
;
; - The bars of the sky and of the sea change color on each line, borders included. That code is written by
;   gen.ltk, to the cycle, and puts the background of the hidden sea back while it waits.
; - Below the picture the processor draws the waves in the hidden sea, in two halves. One new picture every
;   two frames: 25 per second.

        .cpu "6502"

; ---- Memory ----------------------------------------------------------------------------------------------
;  $0801  program, tables              $6000  characters of the sky, screen
;  $4000  sea 0: upper and lower part  $6c00  colors of the lines, waves
;  $5000  sea 1: upper and lower part  $e000  colors of the lines (loaded at $4000, moved at the start)

left    = $04           ; column being drawn, and the one on its right
right   = $06
column  = $08
picture = $09           ; 0 to 95
version = $0a           ; what the next frame does: 0 restores the lower half of sea 1 and shows sea 0, 1 the
                        ; upper half; 2 and 3 the same the other way round
frames  = $0b           ; changes when the beam leaves the picture
seen    = $0c
ptr     = $0e
lines   = $10
work    = $11
zeroStart = $20
ticksLeft = $20         ; music: frames until the next sixteenth note
swing   = $21
place   = $22           ; sixteenth note in the bar
bar     = $23
part    = $24           ; what plays: 1 drums, 2 bass, 4 and 8 melody, 16 high arpeggio
harmony = $25
bassNote = $26
bassAge = $27
drum    = $28           ; frames of drum still to play
drumAt  = $29           ; its position in the tables
leadNext = $2a
leadAge = $2b
leadLow = $2c
leadHigh = $2d
slow    = $2e           ; two bytes per slow oscillator
slow2   = $30
stripeStep = $32
stripeWait = $33
starAt  = $34
starWait = $35
zeroEnd = $36

* = $0801
        .word +, 10
        .null $9e, format("%d", start)
+       .word 0

start   sei
        cld
        ldx #$ff
        txs
        lda #$7f
        sta $dc0d
        sta $dd0d
        lda $dc0d
        lda $dd0d
        lda #$35        ; memory everywhere, except the video and sound chips
        sta $01
        lda #0
        sta $d011
        sta $d020
        sta $d021
        sta $d015
        sta $d01a

        ldx #0          ; colors of the characters
-       .for i in range(3)
        lda paintData+i*256,x
        sta $d800+i*256,x
        .next
        lda paintData+$2e8,x
        sta $dae8,x
        inx
        bne -

        lda #>highData  ; the part that lives at $e000
        sta ptr+1
        lda #>high
        sta left+1
        lda #0
        sta ptr
        sta left
        tay
        ldx #>(highEnd-high+255)
-       lda (ptr),y
        sta (left),y
        iny
        bne -
        inc ptr+1
        inc left+1
        dex
        bne -

        lda #0          ; empty seas; the background comes with the first pictures
        sta left
        ldx #$40
-       stx left+1
        tay
-       sta (left),y
        iny
        bne -
        inx
        cpx #$60
        bne --

        ldx #0          ; reflections at the foot of the sun, in both seas
        ldy #0
-       lda glints,x
glint0  sta $4000+13*48,y
glint1  sta $5000+13*48,y
        inx
        iny
        cpy #18
        bne -
        ldy #0
        lda glint0+1
        clc
        adc #48
        sta glint0+1
        sta glint1+1
        bcc +
        inc glint0+2
        inc glint1+2
+       cpx #14*18
        bne -

        lda #0
        ldx #$18
-       sta $d400,x
        dex
        bpl -
        ldx #zeroEnd-zeroStart-1
-       sta zeroStart,x
        dex
        bpl -
        sta version
        sta picture
        sta frames
        sta seen
        lda #1
        sta ticksLeft
        lda #$ff
        sta place
        sta bar
        lda #$1f
        sta $d418

        lda $dd00
        and #$fc
        ora #2          ; the video chip sees $4000 to $7fff
        sta $dd00
        lda #$18
        sta $d016
        lda #$a8
        sta $d018
        lda #0
        sta $d023
        lda #<rti_
        sta $fffa
        lda #>rti_
        sta $fffb
        lda #<irqSky
        sta $fffe
        lda #>irqSky
        sta $ffff
-       bit $d011       ; wait for the top
        bpl -
-       bit $d011
        bmi -
        lda #SKYIRQ
        sta $d012
        lda #$1b
        sta $d011
        lda #1
        sta $d01a
        sta $d019
        cli

; ---- Drawing: one half of the hidden sea per frame -----------------------------------------------------------

main    lda frames
        cmp seen
        beq main
        sta seen
        lda version     ; the frame that just ended is version - 1
        and #3
        cmp #1
        beq drawLow1
        cmp #2
        beq upper1
        cmp #3
        beq drawLow0
        lda #>$4000
        jsr drawUpper
        jsr ripplesUp0
        jmp nextPicture
upper1  lda #>$5000
        jsr drawUpper
        jsr ripplesUp1
nextPicture
        ldx picture
        inx
        cpx #96
        bne +
        ldx #0
+       stx picture
        jmp main
drawLow1 lda #>(LOWER1-32)
        jsr drawLower
        jsr ripplesLow1
lowerDone
        jmp main
drawLow0 lda #>(LOWER0-32)
        jsr drawLower
        jsr ripplesLow0
        jmp lowerDone

LOWER0    = $4800
LOWER1    = $5800
SPLIT   = 40

; A line goes from the row of one point to the row of the next, 16 pixels to the right.
; Parameters: the three instructions that read the waves, bytes per column, first row in memory.
draw    .macro
        sta left+1
        sta right+1
        lda #<(-\5)
        sta left
        clc
        adc #\4
        sta right
        bcc +
        inc right+1
+       ldx picture
        lda waveLow,x
        sta \1+1
        sta \3+1
        clc
        adc #7
        sta \2+1
        lda waveHigh,x
        sta \1+2
        sta \3+2
        adc #0
        sta \2+2
        .endm

; Next 16 pixels to the right.
forward .macro
        lda left
        clc
        adc #\1
        sta left
        bcc +
        inc left+1
+       lda right
        clc
        adc #\1
        sta right
        bcc +
        inc right+1
+
        .endm

drawUpper
        #draw upA, upB, upC, 48, 0
        lda firstLine,x ; the lines nearer than that are all in the lower half
        sta lines
        tax
        lda #7
        sta upEnd+1
upColumn
upA     ldy $ffff,x
upB     lda $ffff,x
        cpy #SPLIT
        bcs upCheck
        sec
upC     sbc $ffff,x
        asl
        sta upJump+1
upJump  jmp (upTable)
upCheck cmp #SPLIT
        bcc upC-1
upNext  inx
upEnd   cpx #0
        bne upColumn
        txa
        cmp #140
        beq upDone
        adc #7
        sta upEnd+1
        txa
        clc
        adc lines
        tax
        #forward 96
        jmp upColumn
upDone  rts

drawLower
        #draw lowA, lowB, lowC, 40, 32
        lda lastLine,x
        clc
        adc #1
        sta lowEnd+1
        sec
        sbc nearLine,x  ; the lines before that have left the screen
        sta lines
        lda nearLine,x
        tax
lowColumn
lowA    ldy $ffff,x
lowB    lda $ffff,x
        cpy #SPLIT
        bcc lowCheck
lowC    sbc $ffff,x
        asl
        sta lowJump+1
lowJump jmp (lowTable)
lowCheck cmp #SPLIT
        bcs lowC
lowNext inx
lowEnd  cpx #0
        bne lowColumn
        txa
        cmp #134
        bcs lowDone
        adc #7
        sta lowEnd+1
        sec
        sbc lines
        tax
        #forward 80
        jmp lowColumn
lowDone rts

        .include "build/pieces.asm"

; Reflections of the sun on the ripples.
        .include "build/fill.asm"

; ---- The beam ------------------------------------------------------------------------------------------------

; Two interrupts in a row, then one last comparison: from there on every cycle is known.
SKYIRQ  = 54
irqSky  sta saveA+1
        stx saveX+1
        sty saveY+1
        lda #<irqStable
        ldx #>irqStable
        sta $fffe
        stx $ffff
        inc $d012
        asl $d019
        tsx
        cli
        .fill 14, $ea
irqStable
        txs
        ldx #8
-       dex
        bne -
        bit $02
        lda $d012
        cmp $d012
        beq +
+       ldy #0
        ldx version
        lda rasterLow,x
        sta toRaster+1
        lda rasterHigh,x
        sta toRaster+2
toRaster jmp $ffff

rasterLow  .byte <raster0, <raster1, <raster2, <raster3
rasterHigh .byte >raster0, >raster1, >raster2, >raster3

rasterDone
        lda version
        clc
        adc #1
        and #3
        sta version
        inc frames
        lda #<irqBottom
        sta $fffe
        lda #>irqBottom
        sta $ffff
        lda #251
        sta $d012
        asl $d019
saveA   lda #0
saveX   ldx #0
saveY   ldy #0
rti_    rti
wait12  rts

; Under the picture: back to the characters of the sky, then music.
irqBottom
        pha
        txa
        pha
        tya
        pha
        lda #$18
        sta $d016
        lda #$a8
        sta $d018
        jsr music
        jsr stripes
        jsr twinkle
        lda #<irqSky
        sta $fffe
        lda #>irqSky
        sta $ffff
        lda #SKYIRQ
        sta $d012
        asl $d019
bottomDone
        pla
        tay
        pla
        tax
        pla
        rti

; The dark stripes of the sun slide down, one step every 12 frames.
stripes dec stripeWait
        bpl stripesDone
        lda #11
        sta stripeWait
        lda stripeStep
        ora #160
-       tax             ; the sun is whole again
        ldy stripeFrom,x
        jmp +
-       lda sunColor,y
        sta sun,y
        iny
+       tya
        cmp stripeTo,x
        bcc -
        txa
        sec
        sbc #32
        bcs --
        lda stripeStep
        adc #1          ; carry clear
        and #31
        sta stripeStep
        ora #160
-       tax
        ldy stripeFrom,x
        jmp +
-       lda skyColor,y
        sta sun,y
        iny
+       tya
        cmp stripeTo,x
        bcc -
        txa
        sec
        sbc #32
        bcs --
stripesDone
        rts

; One star after the other dims for a moment.
twinkle dec starWait
        bpl twinkled
        lda #9
        sta starWait
        lda #1
        jsr paintStar
        lda starAt
        clc
        adc #11
        cmp #STARS
        bcc +
        sbc #STARS
+       sta starAt
        lda #6
paintStar
        ldx starAt
        ldy starLow,x
        sty ptr
        ldy starHigh,x
        sty ptr+1
        ldy #0
        sta (ptr),y
twinkled rts

; ---- Music ---------------------------------------------------------------------------------------------------
; Same notes as the web version, on the three voices of the sound chip: arpeggio, bass and drums, melody.

music   inc slow        ; slow oscillators for the width of the pulses
        bne +
        inc slow+1
+       lda slow
        ldx slow+1
        stx work
        lsr work
        ror             ; half a step per frame
        tax
        lda sine,x
        lsr
        lsr
        lsr
        lsr
        lsr
        clc
        adc #1          ; 6 to 50 %
        sta $d403
        lda slow
        clc
        adc slow
        tax
        lda sine,x
        lsr
        lsr
        lsr
        lsr
        lsr
        adc #4          ; 25 to 72 %
        sta $d411

        dec ticksLeft
        beq step
        lda ticksLeft
        cmp #2
        bne +
        jmp prepare
+       jmp voices

step    lda swing       ; 7 frames, 8 frames: 100 beats per minute
        eor #1
        sta swing
        clc
        adc #7
        sta ticksLeft
        inc place
        lda place
        and #15
        sta place
        bne +
        ldx bar
        inx
        cpx #68
        bne *+4
        ldx #4
        stx bar
+       lda bar
        and #7
        sta harmony
        lda bar
        lsr
        lsr
        tax
        lda song,x
        sta part

        lda harmony     ; arpeggio
        asl
        asl
        ldy place
        ora arpOrder,y
        tax
        lda part
        and #16
        beq +
        lda #12
+       clc
        adc chords,x
        tax
        lda noteLow+12-24,x
        sta $d400
        lda noteHigh+12-24,x
        sta $d401
        lda #$08
        sta $d405
        lda #$00
        sta $d406
        lda #$41
        sta $d404

        lda part        ; bass
        and #2
        beq noBass
        lda place
        lsr
        bcs bassDone
        ldx harmony
        lda place
        and #2
        beq +
        lda #12
+       clc
        adc roots,x
        sta bassNote
        lda #0
        sta bassAge
        beq bassDone
noBass  sta bassNote
bassDone
        lda part        ; drums
        lsr
        bcc drumsDone
        ldx place
        lda beats,x
        ldy bar
        pha
        tya
        and #3
        cmp #3
        pla
        bcc +
        lda fill,x      ; a short fill every fourth bar
+       tax
        beq drumsDone
        lda drumLength,x
        sta drum
        lda drumStart,x
        sta drumAt
        lda #$00
        sta $d40c
        lda #$f0
        sta $d40d
        bne melody
drumsDone
        lda place       ; no drum: the bass starts at once
        lsr
        bcs melody
        jsr startBass
melody  lda leadNext
        beq toVoices
        bmi leadOff
        tax
        lda noteLow-24,x
        sta leadLow
        lda noteHigh-24,x
        sta leadHigh
        lda #0
        sta leadNext
        sta leadAge
        lda #$1a
        sta $d413
        lda #$89
        sta $d414
        lda #$41
        sta $d412
toVoices
        jmp voices
leadOff lda #$40
        sta $d412
        lda #0
        sta leadNext
        beq toVoices

; Two frames before a note its voice is released, or the envelope of the chip may start late.
prepare lda #$40
        sta $d404
        lda #0
        sta $d405
        sta $d406
        ldx place
        inx
        txa
        and #15
        sta work
        lsr             ; bass and drums on every other sixteenth, and in the fill
        bcc +
        lda work
        cmp #13
        bcc prepareLead
        lda bar
        and #3
        cmp #3
        bne prepareLead
+       lda drum
        bne prepareLead
        lda #$20
        sta $d40b
        lda #0
        sta $d40c
        sta $d40d
prepareLead
        lda work
        lsr
        bcs voices
        sta ptr
        ldx bar
        lda work
        bne +
        inx
        cpx #68
        bne +
        ldx #4
+       txa
        lsr
        lsr
        tay
        txa
        and #7
        asl
        asl
        asl
        ora ptr
        tax
        lda song,y
        and #12
        beq noMelody
        cmp #4
        beq +
        txa
        ora #64
        tax
+       lda leads,x
        sta leadNext
        beq voices
        bmi voices
releaseLead
        lda #$40
        sta $d412
        lda #0
        sta $d413
        sta $d414
        beq voices
noMelody
        lda #$40
        sta $d412

voices  lda drum        ; drums come first on the voice of the bass
        beq bassVoice
        ldx drumAt
        lda drumLow,x
        sta $d407
        lda drumHigh,x
        sta $d408
        lda drumWave,x
        sta $d40b
        lda #$60
        sta $d417
        inc drumAt
        dec drum
        bne leadVoice
        lda #1          ; the bass takes over at the next frame
        sta bassWaits
        bne leadVoice
bassVoice
        lda bassWaits
        beq +
        lda #0
        sta bassWaits
        jsr startBass
+       ldx bassAge
        lda cutoff,x
        sta $d416
        cpx #15
        beq leadVoice
        inc bassAge
leadVoice
        lda leadAge
        cmp #21
        bne +
        lda #12         ; vibrato, once the note holds
+       sta leadAge
        tax
        inc leadAge
        ldy #0
        lda vibrato,x
        beq straight
        bmi down
        lda leadHigh
        clc
        adc leadLow
        sta $d40e
        tya
        adc leadHigh
        sta $d40f
        rts
down    lda leadLow
        sec
        sbc leadHigh
        sta $d40e
        lda leadHigh
        sbc #0
        sta $d40f
        rts
straight
        lda leadLow
        sta $d40e
        lda leadHigh
        sta $d40f
        rts

startBass
        ldx bassNote
        beq silent
        lda noteLow-24,x
        sta $d407
        lda noteHigh-24,x
        sta $d408
        lda #$62
        sta $d417
        lda #$0a
        sta $d40c
        lda #$00
        sta $d40d
        lda #$21
        sta $d40b
        rts
silent  lda #$20
        sta $d40b
        rts

bassWaits .byte 0
song    .byte 0, 3, 7, 7, 23, 23, 18, 16, 19, 11, 11, 27, 27, 10, 3, 23, 23
; One chord per bar: Am F C G Am F Dm E.
chords  .byte 57,60,64,69, 53,57,60,65, 55,60,64,67, 55,59,62,67, 57,60,64,69, 53,57,60,65, 53,57,62,65, 52,56,59,64
roots   .byte 33, 29, 36, 31, 33, 29, 38, 28
arpOrder .byte 0, 1, 2, 3, 2, 1, 2, 3, 0, 1, 2, 3, 2, 3, 2, 1
; Two melodies, one entry per eighth note: 0 = hold, 255 = silence.
leads   .byte 76,0,0,74,72,0,69,0, 72,0,0,69,65,0,69,0, 67,0,0,72,76,0,0,0, 74,0,0,0,0,0,71,255
        .byte 76,0,0,79,81,0,0,0, 81,0,79,0,77,0,72,0, 74,0,0,77,81,0,77,0, 76,0,0,0,71,0,255,255
        .byte 72,0,76,0,81,0,0,0, 81,0,79,77,0,0,72,0, 79,0,76,0,72,0,0,0, 71,0,74,0,79,0,0,255
        .byte 76,0,0,72,69,0,0,0, 77,0,76,72,0,0,69,0, 74,0,77,0,81,0,77,0, 80,0,0,0,83,0,255,255
; 1 = bass drum, 2 = snare, 3 = hi-hat.
beats   .byte 1,0,3,0, 2,0,3,0, 1,0,3,0, 2,0,3,3
fill    .byte 1,0,3,0, 2,0,3,0, 1,0,3,0, 2,2,2,2
drumLength .byte 0, 4, 6, 1
drumStart .byte 0, 0, 4, 10
drumLow  .byte $b3,$3f,$1f,$86, $4f,$00,$00,$00,$00,$00, $00
drumHigh .byte $0f,$09,$06,$04, $0c,$30,$2c,$28,$26,$24, $e0
drumWave .byte $41,$11,$11,$11, $41,$81,$81,$81,$81,$80, $81
cutoff  .byte 35, 29, 24, 21, 18, 15, 13, 11, 10, 9, 8, 7, 6, 6, 5, 5
vibrato .byte 0,0,0,0,0,0,0,0,0,0,0,0, 0,1,1,1,0,0,255,255,255

        .include "build/tables.asm"
        .include "build/sound.asm"

        .align 256, 0
        .include "build/jumps.asm"
        .include "build/masks.asm"
ripples .include "build/ripples.asm"
        .include "build/waves0.asm"
programEnd
        .cerror * > $4000, "program too long: ", *

; ---- Loaded where the seas will be, moved to $e000 at the start -------------------------------------------------

* = $4000
highData
        .logical $e000
high
        .include "build/raster0.asm"
glints  .include "build/glints.asm"
highEnd
        .cerror * > $fff0, "too long: ", *
        .endlogical
paintData
        .include "build/paint.asm"
        .cerror * > $6000, "too long: ", *

* = $6000
        .include "build/font.asm"
        .include "build/waves1.asm"
        .cerror * > $6800, "too long: ", *
* = $6800
        .include "build/screen.asm"
sun     .include "build/sun.asm"
        .include "build/raster1.asm"
        .include "build/raster2.asm"
        .include "build/raster3.asm"
        .include "build/waves2.asm"
        .cerror * > $d000, "too long: ", *
        .warn "program ends at ", programEnd, ", high part at ", highEnd, ", the rest at ", *
