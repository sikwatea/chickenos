BITS 32
SECTION .text.entry
GLOBAL _start
EXTERN kernel_main
EXTERN __bss_start
EXTERN __bss_end

_start:
    mov edi, __bss_start
    mov ecx, __bss_end
    sub ecx, edi
    xor eax, eax
    rep stosb

    call kernel_main

.hang:
    cli
    hlt
    jmp .hang
