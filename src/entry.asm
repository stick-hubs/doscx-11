; DOS/CX-11 kernel entry: clear memory for variables, then start kmain().
[bits 32]
section .text.entry
global _start
extern kmain
extern __bss_start
extern __bss_end
_start:
    mov edi, __bss_start
    mov ecx, __bss_end
    sub ecx, edi
    xor eax, eax
    rep stosb
    call kmain
.h: cli
    hlt
    jmp .h
