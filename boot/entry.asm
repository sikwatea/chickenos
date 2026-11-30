BITS 32
SECTION .text.entry
GLOBAL _start
EXTERN kernel_main
EXTERN __bss_start
EXTERN __bss_end

_start:

    cli ;added

    mov edi, __bss_start
    mov ecx, __bss_end
    sub ecx, edi
    xor eax, eax
    rep stosb

    ; print debug to check display
    ;mov word [0xB8000], 0x0E42   ; yellow 'B' at top-left
    call kernel_main

.hang:
    cli
    hlt
    jmp .hang
