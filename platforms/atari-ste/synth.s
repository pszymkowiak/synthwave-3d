; The synthwave scene for an Atari 1040 STE.
;
; - What is behind (sky, water) is one color, changed on every line of the screen, borders included.
; - The waves have two of the four planes of the screen for themselves. The blitter erases them alone.
; - The waves are computed in advance by gen.ltk. A new picture every frame: 50 per second.
; - The sound chip plays the arpeggio, the bass and the melody. The drums are samples.
; Any key quits.

SEA     equ 128                 ; the horizon
FIRST   equ 16                  ; first row of the sea that moves
MOVING  equ 62                  ; rows that move, with some room below the screen
FRAMES  equ 288
ROW     equ 160                 ; bytes per row: 20 groups of 4 words, one word per plane

        section text
start:  move.w  #4,-(sp)        ; a color screen is needed
        trap    #14
        addq.l  #2,sp
        cmp.w   #2,d0
        beq     leave
        clr.l   -(sp)           ; supervisor mode
        move.w  #$20,-(sp)
        trap    #1
        addq.l  #6,sp
        move.l  d0,oldStack

        move.l  #screens+255,d0
        clr.b   d0
        move.l  d0,shown
        add.l   #ROW*216,d0
        and.l   #$ffffff00,d0
        move.l  d0,hidden
        move.l  shown,a1
        bsr     copyPicture
        move.l  hidden,a1
        bsr     copyPicture
        bsr     stripes
        bsr     takeOver

main:   bsr     draw
        move.l  hidden,d0       ; the screen chip reads the address at the top of each frame
        move.l  shown,hidden
        move.l  d0,shown
        move.b  d0,$ffff820d.w
        lsr.l   #8,d0
        move.b  d0,$ffff8203.w
        lsr.l   #8,d0
        move.b  d0,$ffff8201.w
        bsr     nextFrame
        move.w  ticks,d0
.wait:  cmp.w   ticks,d0
        beq.s   .wait
        btst    #0,$fffffc00.w  ; a key?
        beq.s   main
        move.b  $fffffc02.w,d0
        bmi.s   main

        bsr     giveBack
        move.l  oldStack,-(sp)
        move.w  #$20,-(sp)
        trap    #1
        addq.l  #6,sp
leave:  clr.w   -(sp)
        trap    #1

copyPicture:
        lea     picture,a0
        move.w  #8000-1,d0
.copy:  move.l  (a0)+,(a1)+
        dbf     d0,.copy
        rts

; ---- Machine ---------------------------------------------------------------------------------------------------

takeOver:
        move.w  sr,oldSr
        move.w  #$2700,sr
        lea     old,a0
        move.l  $70.w,(a0)+
        move.l  $120.w,(a0)+
        move.b  $fffffa07.w,(a0)+
        move.b  $fffffa09.w,(a0)+
        move.b  $fffffa13.w,(a0)+
        move.b  $fffffa15.w,(a0)+
        move.b  $fffffa17.w,(a0)+
        move.b  $ffff8260.w,(a0)+
        move.b  $ffff820a.w,(a0)+
        move.b  $ffff8201.w,(a0)+
        move.b  $ffff8203.w,(a0)+
        move.b  $ffff820d.w,(a0)+
        movem.l $ffff8240.w,d0-d7
        movem.l d0-d7,(a0)
        clr.b   $ffff8260.w             ; 320 x 200
        move.b  #2,$ffff820a.w          ; 50 Hz
        clr.b   $fffffa1b.w
        move.b  #1,$fffffa07.w          ; only the end of the lines may interrupt
        clr.b   $fffffa09.w
        move.b  #1,$fffffa13.w
        clr.b   $fffffa15.w
        bclr    #3,$fffffa17.w          ; no need to acknowledge
        move.l  #line,$120.w
        move.l  #frameTop,$70.w
        moveq   #7,d0                   ; three notes, no noise
        move.b  d0,$ffff8800.w
        move.b  $ffff8800.w,d1
        and.b   #$c0,d1
        or.b    #$38,d1
        move.b  d1,$ffff8802.w
        clr.b   $ffff8901.w
        move.b  #$81,$ffff8921.w        ; drums: mono, 12517 Hz
        move.b  #$12,$fffffc02.w        ; no mouse
        move.w  #$2300,sr
        rts

giveBack:
        move.w  #$2700,sr
        lea     old,a0
        move.l  (a0)+,$70.w
        move.l  (a0)+,$120.w
        clr.b   $fffffa1b.w
        move.b  (a0)+,$fffffa07.w
        move.b  (a0)+,$fffffa09.w
        move.b  (a0)+,$fffffa13.w
        move.b  (a0)+,$fffffa15.w
        move.b  (a0)+,$fffffa17.w
        move.b  (a0)+,$ffff8260.w
        move.b  (a0)+,$ffff820a.w
        move.b  (a0)+,$ffff8201.w
        move.b  (a0)+,$ffff8203.w
        move.b  (a0)+,$ffff820d.w
        movem.l (a0),d0-d7
        movem.l d0-d7,$ffff8240.w
        moveq   #10,d0                  ; silence
.quiet: move.b  d0,$ffff8800.w
        clr.b   $ffff8802.w
        subq.w  #1,d0
        cmp.w   #8,d0
        bhs.s   .quiet
        clr.b   $ffff8901.w
        move.b  #$08,$fffffc02.w        ; the mouse again
        move.w  oldSr,sr
        rts

; Top of a frame.
frameTop:
        movem.l d0-d7/a0-a2,-(sp)
        movem.l palette,d0-d7
        movem.l d0-d7,$ffff8240.w
        move.l  #raster,rasterAt
        clr.b   $fffffa1b.w
        move.b  #1,$fffffa21.w          ; one interrupt per line
        move.b  #8,$fffffa1b.w
        addq.w  #1,ticks
        bsr     music
        movem.l (sp)+,d0-d7/a0-a2
        rte

; End of a line: the colors of the next one, before it starts.
line:   move.l  a0,-(sp)
        move.l  rasterAt,a0
        move.l  (a0)+,$ffff8240.w       ; what is behind, and the sun
        move.l  a1,-(sp)
        move.w  (a0)+,a1
        move.w  (a0)+,(a1)
        move.l  a0,rasterAt
        move.l  (sp)+,a1
        move.l  (sp)+,a0
        rte

; ---- One picture in the hidden screen ------------------------------------------------------------------------------

; Rows \1 below the point: a part \2 of 16 pixels, pink, and purple one row below.
part    macro
        or.w    #\2,(\1)*ROW+6(a2)
        or.w    #\2,(\1+1)*ROW+4(a2)
        endm
thin    macro
        or.w    #\2,(\1)*ROW+6(a2)
        endm

draw:   move.l  hidden,a1
        add.l   #(SEA+FIRST)*ROW+4,a1
        lea     $ffff8a00.w,a0
        moveq   #-1,d0
        move.l  d0,$28(a0)              ; whole words
        move.w  d0,$2c(a0)
        move.w  #8,$2e(a0)              ; one plane: a word out of four
        move.w  #8,$30(a0)
        move.l  a1,$32(a0)
        move.w  #20,$36(a0)
        move.w  #MOVING,$38(a0)
        clr.w   $3a(a0)                 ; write zeros
        clr.b   $3d(a0)
        move.b  #$c0,$3c(a0)            ; go
        addq.l  #2,a1
        move.l  a1,$32(a0)
        move.w  #20,$36(a0)
        move.w  #MOVING,$38(a0)
        move.b  #$c0,$3c(a0)

        move.w  frame,d0                ; the lines of the grid, from the far ones to the near ones
        mulu    #147,d0
        lea     waves+6,a0
        add.l   d0,a0
        lea     rows,a3
        lea     pieces+12,a5
        moveq   #7-1,d6
gridLine: move.l hidden,a1
        lea     SEA*ROW(a1),a1
        move.l  a0,a6
        moveq   #0,d2
        move.b  (a0),d2                 ; row of the first point
        moveq   #20-1,d7
piece:  moveq   #0,d3
        addq.l  #7,a0
        move.b  (a0),d3                 ; row of the next one, 16 pixels to the right
        move.w  d2,d0
        add.w   d0,d0
        move.l  a1,a2
        add.w   (a3,d0.w),a2
        move.w  d3,d1
        sub.w   d2,d1                   ; the difference tells which piece to draw
        add.w   d1,d1
        add.w   d1,d1
        cmp.w   #34,d2
        bhi.s   .near
        add.w   #28,d1
.near:  move.l  (a5,d1.w),a4
        jmp     (a4)
nextPiece:
        addq.l  #8,a1
        move.w  d3,d2
        dbf     d7,piece
        lea     -1(a6),a0
        dbf     d6,gridLine

        move.w  frame,d0                ; reflections of the sun on the ripples
        mulu    #41,d0
        lea     ripples,a0
        add.l   d0,a0
        move.l  hidden,a1
        add.l   #(SEA+31)*ROW+6,a1
        lea     leftPart,a3
        lea     rightPart,a4
        moveq   #41-1,d7
.ripple:
        moveq   #0,d0
        move.b  (a0)+,d0
        beq.s   .none
        move.w  d0,d1                   ; the two high bits: side it leans to
        lsr.w   #6,d1
        lsl.w   #2,d1
        add.w   #154,d1
        and.w   #63,d0
        move.w  d1,d2
        sub.w   d0,d1                   ; first pixel
        add.w   d0,d2
        subq.w  #1,d2                   ; last pixel
        moveq   #15,d3
        and.w   d1,d3
        add.w   d3,d3
        moveq   #15,d4
        and.w   d2,d4
        add.w   d4,d4
        move.w  (a3,d3.w),d3
        move.w  (a4,d4.w),d4
        lsr.w   #4,d1
        lsr.w   #4,d2
        sub.w   d1,d2                   ; words after the first one
        lsl.w   #3,d1
        lea     (a1,d1.w),a2
        beq.s   .none
        tst.w   d2
        beq.s   .single
        or.w    d3,(a2)
        subq.w  #2,d2
        bmi.s   .last
.fill:  addq.l  #8,a2
        move.w  #-1,(a2)
        dbf     d2,.fill
.last:  or.w    d4,8(a2)
        bra.s   .none
.single:
        and.w   d4,d3
        or.w    d3,(a2)
.none:  lea     ROW(a1),a1
        dbf     d7,.ripple
        rts

up3:    part    -3,$000f
        part    -2,$00f0
        part    -1,$0f00
        part    0,$f000
        bra     nextPiece
up2:    part    -2,$000f
        part    -1,$0ff0
        part    0,$f000
        bra     nextPiece
up1:    part    -1,$00ff
        part    0,$ff00
        bra     nextPiece
flat:   part    0,$ffff
        bra     nextPiece
down1:  part    0,$ff00
        part    1,$00ff
        bra     nextPiece
down2:  part    0,$f000
        part    1,$0ff0
        part    2,$000f
        bra     nextPiece
down3:  part    0,$f000
        part    1,$0f00
        part    2,$00f0
        part    3,$000f
        bra     nextPiece
thinUp3: thin   -3,$000f
        thin    -2,$00f0
        thin    -1,$0f00
        thin    0,$f000
        bra     nextPiece
thinUp2: thin   -2,$000f
        thin    -1,$0ff0
        thin    0,$f000
        bra     nextPiece
thinUp1: thin   -1,$00ff
        thin    0,$ff00
        bra     nextPiece
thinFlat: thin  0,$ffff
        bra     nextPiece
thinDown1: thin 0,$ff00
        thin    1,$00ff
        bra     nextPiece
thinDown2: thin 0,$f000
        thin    1,$0ff0
        thin    2,$000f
        bra     nextPiece
thinDown3: thin 0,$f000
        thin    1,$0f00
        thin    2,$00f0
        thin    3,$000f
        bra     nextPiece

nextFrame:
        move.w  frame,d0
        addq.w  #1,d0
        cmp.w   #FRAMES,d0
        bne.s   .in
        moveq   #0,d0
.in:    move.w  d0,frame
        divu    #12,d0
        swap    d0
        tst.w   d0
        bne.s   .stars
        addq.w  #1,stripe
        and.w   #31,stripe
        bsr     stripes
.stars: moveq   #31,d0                  ; the stars dim in turn
        and.w   frame,d0
        bne.s   .done
        lea     palette+24,a0
        move.w  dim,d0
        move.w  #$0fff,(a0,d0.w)
        addq.w  #2,d0
        and.w   #6,d0
        move.w  d0,dim
        move.w  #$033c,(a0,d0.w)
.done:  rts

; Color of the sun on each line: its own, or that of the sky where a stripe goes.
stripes:
        lea     raster+(46-1)*8+2,a0
        lea     sunColor,a1
        moveq   #81-1,d0
.sun:   move.w  (a1)+,(a0)
        addq.l  #8,a0
        dbf     d0,.sun
        move.w  stripe,d0
        moveq   #6-1,d5
.next:  lea     stripeFrom,a1
        moveq   #0,d1
        move.b  (a1,d0.w),d1
        lea     stripeTo,a1
        moveq   #0,d2
        move.b  (a1,d0.w),d2
        sub.w   d1,d2
        beq.s   .empty
        lea     skyColor,a1
        add.w   d1,a1
        add.w   d1,a1
        lsl.w   #3,d1
        lea     raster+(46-1)*8+2,a0
        add.w   d1,a0
        subq.w  #1,d2
.sky:   move.w  (a1)+,(a0)
        addq.l  #8,a0
        dbf     d2,.sky
.empty: add.w   #32,d0
        dbf     d5,.next
        rts

; ---- Music: same notes as the web version ---------------------------------------------------------------------------

; Register \1 of the sound chip gets \2.
ym      macro
        move.b  #\1,$ffff8800.w
        move.b  \2,$ffff8802.w
        endm

music:  subq.w  #1,wait                 ; a sixteenth note lasts 7.5 frames: 7, then 8
        bne.s   voices
        moveq   #1,d0
        and.w   place,d0
        addq.w  #7,d0
        move.w  d0,wait
        bsr     note

; The volume of each voice follows a curve since its note began.
voices: lea     arpCurve,a0
        move.w  arpAge,d0
        move.b  (a0,d0.w),d1
        ym      8,d1
        lea     bassCurve,a0
        move.w  bassAge,d0
        move.b  (a0,d0.w),d1
        ym      9,d1
        lea     leadCurve,a0
        move.w  leadAge,d0
        move.b  (a0,d0.w),d1
        ym      10,d1
        move.w  leadPeriod,d1           ; the melody trembles a little when it lasts
        cmp.w   #14,d0
        blo.s   .still
        moveq   #7,d2
        and.w   ticks,d2
        add.w   d2,d2
        lea     tremble,a0
        add.w   (a0,d2.w),d1
.still: ym      4,d1
        lsr.w   #8,d1
        ym      5,d1
        lea     arpAge,a0
        moveq   #3-1,d1
.older: cmp.w   #31,(a0)
        beq.s   .old
        addq.w  #1,(a0)
.old:   addq.l  #2,a0
        dbf     d1,.older
        rts

note:   addq.w  #1,place
        and.w   #15,place
        bne.s   .same
        addq.w  #1,bar
        cmp.w   #68,bar
        bne.s   .same
        move.w  #4,bar
.same:  move.w  place,d5
        move.w  bar,d6
        move.w  d6,d0
        lsr.w   #2,d0
        lea     song,a0
        moveq   #0,d7
        move.b  (a0,d0.w),d7            ; what plays: 1 drums, 2 bass, 4 and 8 melody, 16 high arpeggio
        and.w   #7,d6                   ; chord, one per bar
        lea     period-48,a2

        lea     arpOrder,a0
        moveq   #0,d0
        move.b  (a0,d5.w),d0
        move.w  d6,d1
        lsl.w   #2,d1
        add.w   d1,d0
        lea     chords,a0
        moveq   #12,d1
        add.b   (a0,d0.w),d1
        btst    #4,d7
        beq.s   .low
        add.w   #12,d1
.low:   add.w   d1,d1
        move.w  (a2,d1.w),d1
        ym      0,d1
        lsr.w   #8,d1
        ym      1,d1
        clr.w   arpAge

        btst    #0,d5
        bne     .drums
        btst    #1,d7
        beq.s   .lead
        lea     roots,a0
        moveq   #0,d1
        move.b  (a0,d6.w),d1
        btst    #1,d5
        beq.s   .root
        add.w   #12,d1
.root:  add.w   d1,d1
        move.w  (a2,d1.w),d1
        ym      2,d1
        lsr.w   #8,d1
        ym      3,d1
        clr.w   bassAge

.lead:  moveq   #12,d0
        and.w   d7,d0
        beq.s   .quiet
        move.w  d6,d1
        lsl.w   #3,d1
        move.w  d5,d2
        lsr.w   #1,d2
        add.w   d2,d1
        cmp.w   #8,d0
        bne.s   .first
        add.w   #64,d1
.first: lea     leads,a0
        moveq   #0,d0
        move.b  (a0,d1.w),d0
        beq.s   .drums
        bmi.s   .quiet
        add.w   d0,d0
        move.w  (a2,d0.w),leadPeriod
        clr.w   leadAge
        bra.s   .drums
.quiet: move.w  #31,leadAge

.drums: btst    #0,d7
        beq.s   .done
        moveq   #3,d0
        and.w   bar,d0
        cmp.w   #3,d0
        bne.s   .usual
        add.w   #16,d5                  ; a short fill every fourth bar
.usual: lea     beats,a0
        moveq   #0,d0
        move.b  (a0,d5.w),d0
        beq.s   .done
        lea     samples-4(pc),a0
        move.l  (a0,d0.w),d1            ; start and end of the sample
        move.l  4(a0,d0.w),d2
        clr.b   $ffff8901.w
        move.b  d1,$ffff8907.w
        lsr.l   #8,d1
        move.b  d1,$ffff8905.w
        lsr.l   #8,d1
        move.b  d1,$ffff8903.w
        move.b  d2,$ffff8913.w
        lsr.l   #8,d2
        move.b  d2,$ffff8911.w
        lsr.l   #8,d2
        move.b  d2,$ffff890f.w
        move.b  #1,$ffff8901.w          ; plays by itself
.done:  rts

samples dc.l    kick,snare,roll,hat,drumsEnd

        section data
pieces  dc.l    up3,up2,up1,flat,down1,down2,down3
        dc.l    thinUp3,thinUp2,thinUp1,thinFlat,thinDown1,thinDown2,thinDown3
rows:
n       set     0
        rept    80
        dc.w    n*ROW
n       set     n+1
        endr
leftPart dc.w   $ffff,$7fff,$3fff,$1fff,$0fff,$07ff,$03ff,$01ff,$00ff,$007f,$003f,$001f,$000f,$0007,$0003,$0001
rightPart dc.w  $8000,$c000,$e000,$f000,$f800,$fc00,$fe00,$ff00,$ff80,$ffc0,$ffe0,$fff0,$fff8,$fffc,$fffe,$ffff

arpCurve dc.b   11,11,10,9,8,8,7,7,6,6,5,5,4,4,3,3,2,2,1,1,0,0,0,0,0,0,0,0,0,0,0,0
bassCurve dc.b  14,14,13,13,13,12,12,12,11,11,11,10,10,10,9,9,8,8,7,7,6,6,5,5,4,4,3,3,2,2,1,0
leadCurve dc.b  11,13,13,13,13,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,11,11,11,11,11,11,11,11,11,11,11,0
tremble dc.w    0,1,1,1,0,-1,-1,-1

song    dc.b    0,3,7,7,23,23,18,16,19,11,11,27,27,10,3,23,23
; One chord per bar: Am F C G Am F Dm E.
chords  dc.b    57,60,64,69,53,57,60,65,55,60,64,67,55,59,62,67,57,60,64,69,53,57,60,65,53,57,62,65,52,56,59,64
roots   dc.b    33,29,36,31,33,29,38,28
arpOrder dc.b   0,1,2,3,2,1,2,3,0,1,2,3,2,3,2,1
; Two melodies, one entry per eighth note: 0 = hold, 255 = silence.
leads   dc.b    76,0,0,74,72,0,69,0,72,0,0,69,65,0,69,0,67,0,0,72,76,0,0,0,74,0,0,0,0,0,71,255
        dc.b    76,0,0,79,81,0,0,0,81,0,79,0,77,0,72,0,74,0,0,77,81,0,77,0,76,0,0,0,71,0,255,255
        dc.b    72,0,76,0,81,0,0,0,81,0,79,77,0,0,72,0,79,0,76,0,72,0,0,0,71,0,74,0,79,0,0,255
        dc.b    76,0,0,72,69,0,0,0,77,0,76,72,0,0,69,0,74,0,77,0,81,0,77,0,80,0,0,0,83,0,255,255
; 4 = bass drum, 8 = snare, 12 = snare alone, 16 = hi-hat; then the bar with the fill.
beats   dc.b    4,0,16,0,8,0,16,0,4,0,16,0,8,0,16,16
        dc.b    4,0,16,0,8,0,16,0,4,0,16,0,8,12,12,12
        even
wait    dc.w    1
place   dc.w    15
bar     dc.w    -1
arpAge  dc.w    31                      ; these three stay together
bassAge dc.w    31
leadAge dc.w    31
leadPeriod dc.w 284
        include "build/data.i"
        even

        section bss
oldStack ds.l   1
oldSr   ds.w    1
old     ds.b    64
shown   ds.l    1
hidden  ds.l    1
rasterAt ds.l   1
ticks   ds.w    1
frame   ds.w    1
stripe  ds.w    1
dim     ds.w    1
screens ds.b    256+2*(ROW*216+256)
