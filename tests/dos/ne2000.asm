; SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
;
; A small packet driver for the NE2000 card of an emulator. The DOS test
; loads it, because the emulator has the card but not a driver for it.
; It is not for a real computer: the settings are constant, it has one
; handle, and it gives all packets to that handle.
;
; Settings: packet interrupt 60h, I/O address 300h, IRQ 3.
; Build:    nasm -f bin -o NE2000.COM ne2000.asm

        cpu     186
        org     100h

PACKET_INT      equ     60h
CARD_INT        equ     0Bh             ; IRQ 3
IRQ_BIT         equ     08h
CARD            equ     300h

; The registers of the card.
COMMAND         equ     CARD            ; command
PSTART          equ     CARD + 1        ; page 0: the ring of received packets
PSTOP           equ     CARD + 2
BNRY            equ     CARD + 3        ; the last page that the driver read
TPSR            equ     CARD + 4        ; the page of the packet to send
TBCR0           equ     CARD + 5
TBCR1           equ     CARD + 6
ISTAT           equ     CARD + 7        ; interrupt status
RSAR0           equ     CARD + 8        ; the address for the data port
RSAR1           equ     CARD + 9
RBCR0           equ     CARD + 0Ah      ; the count for the data port
RBCR1           equ     CARD + 0Bh
RXCONF          equ     CARD + 0Ch
TXCONF          equ     CARD + 0Dh
DATACONF        equ     CARD + 0Eh
IMR             equ     CARD + 0Fh
PAR0            equ     CARD + 1        ; page 1: the address of the card
CURR            equ     CARD + 7        ; page 1: the page of the next packet
DPORT           equ     CARD + 10h
RESET           equ     CARD + 1Fh

TX_PAGE         equ     40h
RX_FIRST        equ     46h
RX_END          equ     80h

; Write a byte to a register of the card. Changes AL and DX.
%macro put 2
        mov     dx, %1
        mov     al, %2
        out     dx, al
%endmacro

        jmp     install

; ---- The packet interrupt -------------------------------------------------

; The programs look for "PKT DRVR" at the third byte.
packet_entry:
        jmp     near packet_call
        db      "PKT DRVR", 0

packet_call:
        cld
        cmp     ah, 1
        je      .info
        cmp     ah, 2
        je      .open
        cmp     ah, 3
        je      .close
        cmp     ah, 4
        je      .send
        cmp     ah, 6
        je      .address
        mov     dh, 11                  ; BAD_COMMAND
.fail:  push    bp
        mov     bp, sp
        or      byte [bp + 6], 1        ; the carry flag of the caller
        pop     bp
        iret
.info:  mov     bx, 1                   ; version
        mov     ch, 1                   ; class: Ethernet
        mov     dx, 54                  ; type: NE2000
        mov     cl, 0
        mov     al, 1                   ; basic functions
        push    cs
        pop     ds
        mov     si, name
        jmp     .good
.open:  cmp     word [cs:receiver + 2], 0
        mov     dh, 9                   ; NO_SPACE
        jne     .fail
        mov     [cs:receiver], di
        mov     [cs:receiver + 2], es
        mov     ax, 1                   ; the handle
        jmp     .good
.close: mov     word [cs:receiver + 2], 0
        jmp     .good
.address:
        push    si
        push    di
        push    ds
        push    cs
        pop     ds
        mov     si, address
        mov     cx, 6
        push    cx
        rep     movsb
        pop     cx
        pop     ds
        pop     di
        pop     si
        jmp     .good
.send:  call    send
.good:  push    bp
        mov     bp, sp
        and     byte [bp + 6], 0FEh
        pop     bp
        iret

; Send a packet.
;
; Input:  DS:SI = the packet, CX = its length.
send:
        pusha
        pushf
        cli                             ; the card has only one data port
.busy:  mov     dx, COMMAND
        in      al, dx
        test    al, 4
        jnz     .busy
        put     COMMAND, 22h
        mov     ax, TX_PAGE << 8
        call    set_address
        put     COMMAND, 12h                 ; write to the memory of the card
        push    cx
        inc     cx
        shr     cx, 1
        mov     dx, DPORT
        rep     outsw
        pop     cx
        call    end_data
        put     TPSR, TX_PAGE
        put     TBCR0, cl
        put     TBCR1, ch
        put     COMMAND, 26h
        popf
        popa
        ret

; Set the address and the count of the data port.
;
; Input:  AX = the address in the card, CX = the count. Changes DX.
set_address:
        push    ax
        mov     dx, RSAR0
        out     dx, al
        inc     dx
        mov     al, ah
        out     dx, al
        push    cx
        inc     cx
        and     cl, 0FEh
        put     RBCR0, cl
        put     RBCR1, ch
        pop     cx
        pop     ax
        ret

; Wait for the end of a data transfer, and clear its flag.
end_data:
        mov     dx, ISTAT
.wait:  in      al, dx
        test    al, 40h
        jz      .wait
        mov     al, 40h
        out     dx, al
        ret

; ---- The interrupt of the card --------------------------------------------

card_interrupt:
        push    ax
        mov     ax, cs
        mov     [cs:old_sp], sp
        mov     [cs:old_ss], ss
        mov     ss, ax
        mov     sp, stack_end
        pusha
        push    ds
        push    es
        mov     ds, ax
        cld
        put     IMR, 0
.again: put     ISTAT, 3Fh                ; clear all but the data flag
        call    receive
        mov     dx, ISTAT
        in      al, dx
        test    al, 11h                 ; more packets, or a full ring
        jnz     .again
        put     IMR, 11h
        mov     al, 20h
        out     20h, al
        pop     es
        pop     ds
        popa
        mov     ss, [cs:old_ss]
        mov     sp, [cs:old_sp]
        pop     ax
        iret

; Give all the packets in the ring to the program. DS must be CS.
receive:
        put     COMMAND, 62h                 ; page 1
        mov     dx, CURR
        in      al, dx
        mov     ah, al
        put     COMMAND, 22h
        mov     al, [next_page]
        cmp     al, ah
        je      .done
        ; Read the header: the status, the next page and the length.
        mov     ah, al
        xor     al, al
        mov     [packet_at], ax
        mov     cx, 4
        call    set_address
        put     COMMAND, 0Ah
        push    ds
        pop     es
        mov     di, header
        mov     cx, 2
        mov     dx, DPORT
        rep     insw
        call    end_data
        cmp     word [receiver + 2], 0
        je      .skip
        mov     cx, [header + 2]
        sub     cx, 4
        mov     [length], cx
        mov     bx, 1
        xor     ax, ax
        call    far [receiver]          ; it gives a buffer in ES:DI
        mov     ax, cs
        mov     ds, ax
        cld
        mov     ax, es
        or      ax, di
        jz      .skip
        push    di
        mov     ax, [packet_at]
        add     ax, 4
        mov     cx, [length]
        call    set_address
        put     COMMAND, 0Ah
        inc     cx
        shr     cx, 1
        mov     dx, DPORT
        rep     insw
        call    end_data
        pop     si
        push    es
        pop     ds
        mov     cx, [cs:length]
        mov     bx, 1
        mov     ax, 1
        call    far [cs:receiver]       ; the packet is there
        mov     ax, cs
        mov     ds, ax
        cld
.skip:  mov     al, [header + 1]
        mov     [next_page], al
        dec     al                      ; the card wants the page before it
        cmp     al, RX_FIRST
        jae     .set
        mov     al, RX_END - 1
.set:   mov     dx, BNRY
        out     dx, al
        jmp     receive
.done:  ret

name            db      "SolidVNC test NE2000", 0
address         times 6 db 0
receiver        dd      0
next_page       db      RX_FIRST + 1
packet_at       dw      0
length          dw      0
header          times 4 db 0
old_sp          dw      0
old_ss          dw      0
                align   2
                times 512 db 0
stack_end:

; ---- The start, which does not stay in memory ------------------------------

install:
        mov     dx, RESET
        in      al, dx
        out     dx, al
        put     COMMAND, 21h                 ; stop
        put     DATACONF, 49h                ; 16-bit data
        put     RXCONF, 20h                ; do not receive yet
        put     TXCONF, 02h
        ; The ROM has each byte of the address two times.
        mov     cx, 12
        xor     ax, ax
        call    set_address
        put     COMMAND, 0Ah
        mov     di, address
        mov     cx, 6
        mov     dx, DPORT
.rom:   in      ax, dx
        stosb
        loop    .rom
        call    end_data
        put     COMMAND, 21h
        put     PSTART, RX_FIRST
        put     PSTOP, RX_END
        put     BNRY, RX_FIRST
        put     ISTAT, 0FFh
        put     COMMAND, 61h                 ; page 1
        mov     si, address
        mov     dx, PAR0
        mov     cx, 6
.par:   lodsb
        out     dx, al
        inc     dx
        loop    .par
        put     CURR, RX_FIRST + 1
        put     COMMAND, 22h                 ; start
        put     TXCONF, 0
        put     RXCONF, 04h                ; this address and broadcasts

        mov     ax, 2500h | PACKET_INT
        mov     dx, packet_entry
        int     21h
        mov     ax, 2500h | CARD_INT
        mov     dx, card_interrupt
        int     21h
        in      al, 21h
        and     al, ~IRQ_BIT & 0FFh
        out     21h, al
        put     IMR, 11h

        mov     ah, 9
        mov     dx, message
        int     21h
        mov     dx, install             ; keep all that is before this code
        int     27h

message         db      "NE2000 packet driver for tests: interrupt 60h", 13, 10, "$"
