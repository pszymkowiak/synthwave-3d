; The synthwave scene for a 286 under DOS, with a VGA card and an AdLib card.
;
; - The screen is 320 x 200, split in four planes: one write paints four pixels, and the card copies four pixels
;   at a time by itself. Three pages: two shown in turn, one with the background.
; - The stripes of the sun only change the palette, not one pixel is drawn again.
; - The waves are computed in advance by gen.ltk. A new picture every two frames: 35 per second.
; Any key quits.

        cpu 286
        bits 16
        org 100h

BACK    equ 8000h               ; page of the background
ROW     equ 80                  ; bytes per row: four pixels each
SEA     equ 128
FIRST   equ 16                  ; first row of the sea that moves
FRAMES  equ 192
RATE    equ 1193182/240         ; 240 interrupts per second

start:  cld
        mov ax, 13h
        int 10h
        mov dx, 3C4h            ; four planes
        mov ax, 0604h
        out dx, ax
        mov dx, 3D4h
        mov ax, 0014h
        out dx, ax
        mov ax, 0E317h
        out dx, ax

        mov dx, 3C8h            ; black while the picture is being drawn
        xor al, al
        out dx, al
        inc dx
        mov cx, 768
.black: out dx, al
        loop .black
        mov ax, 0A000h
        mov es, ax
        call unpack
        mov si, BACK
        xor di, di
        mov cx, 200*ROW
        call copy
        mov si, BACK
        mov di, 4000h
        mov cx, 200*ROW
        call copy

        mov dx, 3C8h
        xor al, al
        out dx, al
        inc dx
        mov si, palette
        mov cx, 24
        rep outsb
        mov cx, 4*3             ; stars
        mov al, 63
.stars: out dx, al
        loop .stars
        call stripes

        call musicOn
main:   call draw
        call show
        mov ah, 1
        int 16h
        jz main
        xor ah, ah
        int 16h
        call musicOff
        mov ax, 3
        int 10h
        mov ax, 4C00h
        int 21h

; ---- Picture ---------------------------------------------------------------------------------------------------

; Runs of pixels (length, color) to the page of the background, row after row, plane after plane.
unpack: mov si, picture
        mov bp, BACK
        xor cx, cx              ; pixels left in the run
        mov bx, 200
.row:   push bx
        push es
        push ds
        pop es
        mov di, line
        mov bx, 320
.pixel: test cx, cx
        jnz .same
        lodsb
        mov cl, al
        lodsb
.same:  stosb
        dec cx
        dec bx
        jnz .pixel
        pop es
        push si
        push cx
        push ax
        mov cl, 1
        mov bx, line
.plane: mov dx, 3C4h
        mov al, 2
        mov ah, cl
        out dx, ax
        mov si, bx
        mov di, bp
        mov dl, ROW
.byte:  mov al, [si]
        add si, 4
        stosb
        dec dl
        jnz .byte
        inc bx
        shl cl, 1
        cmp cl, 16
        jne .plane
        pop ax
        pop cx
        pop si
        pop bx
        add bp, ROW
        dec bx
        jnz .row
        ret

; The card copies CX bytes from SI to DI inside its own memory, four pixels per byte.
copy:   mov dx, 3C4h
        mov ax, 0F02h
        out dx, ax
        mov dx, 3CEh
        mov ax, 4105h           ; keep the 256 color mode, copy from the latches
        out dx, ax
        push ds
        push es
        pop ds
        rep movsb
        pop ds
        mov ax, 4005h
        out dx, ax
        ret

; ---- One picture in the hidden page ------------------------------------------------------------------------------

; A line that goes up or down by %1 rows over 16 pixels: pink, with a purple row below it if %2 is 1.
%macro  piece 2
%assign i 0
%rep 4
%assign r (%1*(i*4+2)+8+64)/16-4
        mov [es:di+r*ROW+i], al
%if %2
        mov [es:di+(r+1)*ROW+i], ah
%endif
%assign i i+1
%endrep
        jmp nextPiece
%endmacro

draw:   mov ax, FIRST*ROW+SEA*ROW
        mov di, [page]
        add di, ax
        mov si, BACK
        add si, ax
        mov cx, (72-FIRST)*ROW
        call copy

        mov ax, [frame]         ; the lines of the grid, from the far ones to the near ones
        imul ax, ax, 147
        add ax, waves+6
        mov si, ax
        mov cx, 7
.line:  push cx
        push si
        mov bp, [page]
        add bp, SEA*ROW
        mov cx, 20
nextLine:
        xor bx, bx
        mov bl, [si]            ; row of this point
        xor ax, ax
        mov al, [si+7]          ; row of the next one, 16 pixels to the right
        sub ax, bx
        mov di, bx
        shl di, 6
        shl bx, 4
        add di, bx
        add di, bp
        mov bx, ax
        add bx, bx
        mov ax, 0304h
        cmp byte [si], 34
        jbe .thin
        jmp [thick+bx+6]
.thin:  jmp [fine+bx+6]
nextPiece:
        add bp, 4
        add si, 7
        loop nextLine
        pop si
        dec si
        pop cx
        loop draw.line

        mov ax, [frame]         ; reflections of the sun on the ripples
        imul ax, ax, 41
        add ax, ripples
        mov si, ax
        mov bp, [page]
        add bp, (SEA+31)*ROW
        mov dx, 3C4h
        mov al, 2
        out dx, al
        inc dx
        mov ch, 0
        mov word [rows], 41
.ripple:
        lodsb
        test al, al
        jz .none
        mov bl, al              ; the two high bits: side it leans to
        shr bl, 6
        shl bl, 2
        add bl, 154
        and al, 63
        mov bh, bl
        sub bl, al              ; first pixel
        add bh, al
        dec bh                  ; last pixel
        mov cl, bl
        and cl, 3
        mov al, 15
        shl al, cl
        and al, 15
        out dx, al
        mov al, bl
        shr al, 2
        xor ah, ah
        mov di, ax
        add di, bp
        mov byte [es:di], 4
        inc di
        mov al, 15
        out dx, al
        mov cl, bh
        shr cl, 2
        shr bl, 2
        sub cl, bl
        dec cl
        mov al, 4
        rep stosb
        mov cl, bh
        and cl, 3
        xor cl, 3
        mov al, 15
        shr al, cl
        out dx, al
        mov byte [es:di], 4
        xor cx, cx
.none:  add bp, ROW
        dec word [rows]
        jnz .ripple
        mov al, 15
        out dx, al
        ret

down3:  piece 3, 1
down2:  piece 2, 1
down1:  piece 1, 1
flat:   piece 0, 1
up1:    piece -1, 1
up2:    piece -2, 1
up3:    piece -3, 1
fdown3: piece 3, 0
fdown2: piece 2, 0
fdown1: piece 1, 0
fflat:  piece 0, 0
fup1:   piece -1, 0
fup2:   piece -2, 0
fup3:   piece -3, 0
thick   dw up3, up2, up1, flat, down1, down2, down3
fine    dw fup3, fup2, fup1, fflat, fdown1, fdown2, fdown3

; Shows the hidden page when the beam goes back to the top, 35 times per second at most.
show:   mov dx, 3D4h
        mov al, 0Ch
        mov ah, [page+1]
        out dx, ax
.again: call beam
        mov ax, [ticks]
        sub ax, [shown]
        cmp ax, 5
        jb .again
        add [shown], ax
        xor word [page], 4000h
        mov ax, [frame]
        inc ax
        cmp ax, FRAMES
        jne .in
        xor ax, ax
.in:    mov [frame], ax
        test al, 7
        jnz .stars
        inc byte [stripe]
        and byte [stripe], 31
        call stripes
.stars: mov ax, [frame]         ; the stars dim in turn
        and ax, 15
        jnz star.done
        mov bl, 63
        call star
        inc byte [dim]
        and byte [dim], 3
        mov bl, 30
star:   mov dx, 3C8h
        mov al, [dim]
        add al, 8
        out dx, al
        inc dx
        mov al, bl
        out dx, al
        out dx, al
        mov al, 63
        cmp bl, al
        je .full
        mov al, 45
.full:  out dx, al
.done:  ret

beam:   mov dx, 3DAh
.out:   in al, dx
        test al, 8
        jnz .out
.in:    in al, dx
        test al, 8
        jz .in
        ret

; Colors of the sun: its own, or those of the sky where a stripe goes.
stripes:
        push es
        push ds
        pop es
        mov si, sunColor
        mov di, line
        mov cx, 243
        rep movsb
        mov bl, [stripe]
        xor bh, bh
        mov dl, 6
.next:  xor ax, ax
        mov al, [stripeFrom+bx]
        mov cl, [stripeTo+bx]
        sub cl, al
        jbe .empty
        xor ch, ch
        mov si, ax
        add ax, ax
        add si, ax
        mov di, si
        add si, skyColor
        add di, line
        mov ax, cx
        add cx, cx
        add cx, ax
        rep movsb
.empty: add bx, 32
        dec dl
        jnz .next
        pop es
        mov dx, 3C8h
        mov al, 16
        out dx, al
        inc dx
        mov si, line
        mov cx, 243
        rep outsb
        ret

; ---- Music: same notes as the web version, on the nine voices of the AdLib card -------------------------------------

; Register AL gets AH. The chip needs time after each write.
adlib:  push dx
        push cx
        push ax
        mov dx, 388h
        out dx, al
        mov cx, 6
.a:     in al, dx
        loop .a
        inc dx
        mov al, ah
        out dx, al
        dec dx
        mov cx, 35
.b:     in al, dx
        loop .b
        pop ax
        pop cx
        pop dx
        ret

musicOn:
        mov ax, 2001h
        call adlib
        mov si, sounds
.sound: lodsb                   ; register, value, until 0
        test al, al
        jz .clock
        mov ah, [si]
        inc si
        call adlib
        jmp .sound
.clock: mov ax, 3508h
        push es
        int 21h
        mov [oldClock], bx
        mov [oldClock+2], es
        pop es
        mov dx, clock
        mov ax, 2508h
        int 21h
        mov bx, RATE
setClock:
        cli
        mov al, 36h
        out 43h, al
        mov al, bl
        out 40h, al
        mov al, bh
        out 40h, al
        sti
        ret

musicOff:
        xor bx, bx
        call setClock
        push ds
        mov dx, [oldClock]
        mov ds, [oldClock+2]
        mov ax, 2508h
        int 21h
        pop ds
        mov cx, 0F5h            ; silence
.off:   mov al, cl
        xor ah, ah
        call adlib
        loop .off
        ret

clock:  pusha
        push ds
        push es
        push cs
        pop ds
        cld
        inc word [ticks]
        dec byte [quarter]
        jnz .tune
        mov byte [quarter], 4*9 ; a sixteenth note: 100 beats per minute
        call note
.tune:  add word [dos], RATE    ; DOS still gets its 18 ticks per second
        jnc .mine
        pushf
        call far [oldClock]
        jmp .end
.mine:  mov al, 20h
        out 20h, al
.end:   pop es
        pop ds
        popa
        iret

; Voice CL plays note BL (MIDI number).
play:   xor bh, bh
        mov al, 0B0h
        add al, cl
        mov ah, [noteHigh+bx-24]
        call adlib              ; released first
        mov al, 0A0h
        add al, cl
        mov ah, [noteLow+bx-24]
        call adlib
        mov al, 0B0h
        add al, cl
        mov ah, [noteHigh+bx-24]
        or ah, 20h
        jmp adlib

note:   inc byte [place]
        and byte [place], 15
        jnz .same
        inc byte [bar]
        cmp byte [bar], 68
        jne .same
        mov byte [bar], 4
.same:  xor bx, bx
        mov bl, [bar]
        mov ax, bx
        and al, 7
        mov [harmony], al
        shr bx, 2
        mov dl, [song+bx]       ; what plays: 1 drums, 2 bass, 4 and 8 melody, 16 high arpeggio

        cmp byte [place], 0     ; chord, one per bar
        jne .arp
        mov si, ax
        shl si, 2
        add si, chords
        mov cl, 3
.chord: lodsb
        mov bl, al
        call play
        inc cx
        cmp cl, 6
        jne .chord

.arp:   mov bl, [place]
        xor bh, bh
        mov bl, [arpOrder+bx]
        mov al, [harmony]
        shl al, 2
        add bl, al
        mov bl, [chords+bx]
        add bl, 12
        test dl, 16
        jz .low
        add bl, 12
.low:   mov cl, 0
        call play

        test byte [place], 1
        jnz .drums
        test dl, 2
        jz .lead
        mov bl, [harmony]
        xor bh, bh
        mov bl, [roots+bx]
        test byte [place], 2
        jz .root
        add bl, 12
.root:  mov cl, 1
        call play

.lead:  mov al, dl
        and al, 12
        jz .quiet
        mov bl, [harmony]
        xor bh, bh
        shl bl, 3
        mov ah, [place]
        shr ah, 1
        add bl, ah
        cmp al, 8
        jne .first
        add bl, 64
.first: mov bl, [leads+bx]
        test bl, bl
        jz .drums
        js .quiet
        mov cl, 2
        call play
        jmp .drums
.quiet: mov ax, 00B2h
        call adlib

.drums: test dl, 1
        jz .done
        mov bl, [place]
        xor bh, bh
        mov al, [bar]
        and al, 3
        cmp al, 3
        jne .usual
        add bl, 16              ; a short fill every fourth bar
.usual: mov bl, [beats+bx]
        test bl, bl
        jz .done
        mov ax, 20BDh
        call adlib
        mov ah, bl
        or ah, 20h
        call adlib
.done:  ret

song    db 0, 3, 7, 7, 23, 23, 18, 16, 19, 11, 11, 27, 27, 10, 3, 23, 23
; One chord per bar: Am F C G Am F Dm E.
chords  db 57,60,64,69, 53,57,60,65, 55,60,64,67, 55,59,62,67, 57,60,64,69, 53,57,60,65, 53,57,62,65, 52,56,59,64
roots   db 33, 29, 36, 31, 33, 29, 38, 28
arpOrder db 0, 1, 2, 3, 2, 1, 2, 3, 0, 1, 2, 3, 2, 3, 2, 1
; Two melodies, one entry per eighth note: 0 = hold, 255 = silence.
leads   db 76,0,0,74,72,0,69,0, 72,0,0,69,65,0,69,0, 67,0,0,72,76,0,0,0, 74,0,0,0,0,0,71,255
        db 76,0,0,79,81,0,0,0, 81,0,79,0,77,0,72,0, 74,0,0,77,81,0,77,0, 76,0,0,0,71,0,255,255
        db 72,0,76,0,81,0,0,0, 81,0,79,77,0,0,72,0, 79,0,76,0,72,0,0,0, 71,0,74,0,79,0,0,255
        db 76,0,0,72,69,0,0,0, 77,0,76,72,0,0,69,0, 74,0,77,0,81,0,77,0, 80,0,0,0,83,0,255,255
; 10h = bass drum, 8 = snare, 1 = hi-hat; then the bar with the fill.
beats   db 10h,0,1,0, 18h,0,1,0, 10h,0,1,0, 18h,0,1,1
        db 10h,0,1,0, 18h,0,1,0, 10h,0,1,0, 18h,8,8,8

; Registers of the card: the two halves of each voice, then its feedback.
%macro  sound 13                ; voice, first half, five values, five values, feedback
        db 20h+%2, %3, 40h+%2, %4, 60h+%2, %5, 80h+%2, %6, 0E0h+%2, %7
        db 23h+%2, %8, 43h+%2, %9, 63h+%2, %10, 83h+%2, %11, 0E3h+%2, %12, 0C0h+%1, %13
%endmacro
sounds  sound 0, 00h, 01h, 18h, 0F5h, 0F7h, 0, 01h, 0Ch, 0F6h, 0F7h, 0, 0Ah     ; arpeggio
        sound 1, 01h, 01h, 12h, 0F5h, 0F6h, 0, 01h, 04h, 0F5h, 0F7h, 0, 0Eh     ; bass
        sound 2, 02h, 21h, 1Ah, 0F2h, 027h, 0, 61h, 08h, 0A2h, 037h, 0, 0Ah     ; melody
        sound 3, 08h, 21h, 20h, 031h, 015h, 0, 21h, 1Ch, 033h, 026h, 0, 08h     ; chord
        sound 4, 09h, 21h, 20h, 031h, 015h, 0, 21h, 1Ch, 033h, 026h, 0, 08h
        sound 5, 0Ah, 21h, 20h, 031h, 015h, 0, 21h, 1Ch, 033h, 026h, 0, 08h
        sound 6, 10h, 00h, 0Bh, 0A8h, 04Ch, 0, 00h, 00h, 0D6h, 04Fh, 0, 00h     ; bass drum
        sound 7, 11h, 01h, 0Eh, 0F8h, 0B5h, 1, 0Ch, 04h, 0F8h, 0B5h, 0, 00h     ; hi-hat, snare
        db 0A6h, 57h, 0B6h, 09h, 0A7h, 03h, 0B7h, 0Ah, 0A8h, 57h, 0B8h, 09h
        db 0BDh, 20h, 0

page    dw 4000h                ; the hidden one
frame   dw 0
shown   dw 0
ticks   dw 0
dos     dw 0
quarter db 1
place   db 255
bar     db 255
harmony db 0
stripe  db 0
dim     db 0

        %include "build/data.inc"

        section .bss
rows    resw 1
oldClock resd 1
line    resb 320
