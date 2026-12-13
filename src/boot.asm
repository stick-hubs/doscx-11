; DOS/CX-11 boot sector. The computer runs these 512 bytes first.
; It reads the memory size, loads the kernel from the disk, switches to 32-bit mode and starts it.
[org 0x7c00]
[bits 16]
start:
    cli
    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x7c00
    sti
    mov [drive], dl
    mov si, msg
    call print

    ; how much memory? (saved at 0x500 for the kernel)
    mov word [0x508], 0
    mov ax, 0xE801
    int 0x15
    jc .mem_done
    mov [0x500], ax
    mov [0x502], bx
    mov [0x504], cx
    mov [0x506], dx
    mov word [0x508], 1
.mem_done:

    ; load the kernel: KSECT sectors from sector 1 to 0x1000:0000 (address 0x10000)
    mov si, dap
    mov ah, 0x42
    mov dl, [drive]
    int 0x13
    jc disk_error

    ; A20 on, then 32-bit protected mode
    in al, 0x92
    or al, 2
    out 0x92, al
    cli
    lgdt [gdt_desc]
    mov eax, cr0
    or eax, 1
    mov cr0, eax
    jmp 0x08:pm

disk_error:
    mov si, err
    call print
.h: hlt
    jmp .h

print:
    lodsb
    or al, al
    jz .d
    mov ah, 0x0e
    int 0x10
    jmp print
.d: ret

[bits 32]
pm:
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    mov esp, 0x90000
    jmp 0x08:0x10000

drive: db 0
msg: db "Loading DOS/CX-11...", 13, 10, 0
err: db "Disk error. DOS/CX-11 can't start.", 13, 10, 0

align 4
dap:
    db 16, 0
    dw KSECT
    dw 0x0000, 0x1000
    dq 1

gdt:
    dq 0
    dq 0x00CF9A000000FFFF   ; code
    dq 0x00CF92000000FFFF   ; data
gdt_desc:
    dw gdt_desc - gdt - 1
    dd gdt

times 510 - ($ - $$) db 0
dw 0xAA55
