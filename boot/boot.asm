; 16-bit real-mode BIOS MBR boot sector
; Enables A20 gate, loads 32 sectors of kernel, sets up GDT, and jumps to protected mode

bits 16
ORG 0x7C00

; increased kernel sector cap from 32 (16KB) to 64 (32KB)
; changes for UI
KERNEL_SECTORS  EQU 64
KERNEL_LOAD_SEG EQU 0x1000

start:
    cli
    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x7C00
    mov [boot_drive], dl
    sti

    mov si, msg_boot
    call print_rm

    in al, 0x92
    or al, 2
    out 0x92, al

   ; mov ah, 0x02
   ; mov al, KERNEL_SECTORS
   ; mov ch, 0x00
   ; mov cl, 0x02
   ; mov dh, 0x00
   ; mov dl, [boot_drive]
   ; mov bx, KERNEL_LOAD_SEG
   ; mov es, bx
   ; xor bx, bx

    ;modified starting here
    ; Set kernel destination address
    mov ax, KERNEL_LOAD_SEG
    mov es, ax
    xor bx, bx

    ; Initial floppy position: cylinder 0, head 0, sector 2
    mov byte [read_sector], 2
    mov byte [read_head], 0
    mov byte [read_cylinder], 0

    mov word [sectors_left], KERNEL_SECTORS

read_kernel:
    mov ah, 0x02
    mov al, 1
    mov ch, [read_cylinder]
    mov cl, [read_sector]
    mov dh, [read_head]
    mov dl, [boot_drive]

    int 0x13
    jc disk_error

    ; Advance destination by 512 bytes
    add bx, 512

    ; Advance sector
    inc byte [read_sector]
    cmp byte [read_sector], 19
    jb next_sector

    ; Next head
    mov byte [read_sector], 1
    inc byte [read_head]
    cmp byte [read_head], 2
    jb next_sector

    ; Next cylinder
    mov byte [read_head], 0
    inc byte [read_cylinder]

next_sector:
    dec word [sectors_left]
    jnz read_kernel

    ; modified till here 

    ; int 0x13
    ; jc disk_error

    mov si, msg_ok
    call print_rm

    ; change text console to 80x50
    mov ax, 0x1112
    xor bl, bl
    int 0x10

    cli
    lgdt [gdt_descriptor]
    mov eax, cr0
    or eax, 0x1
    mov cr0, eax
    jmp CODE_SEG:init_pm

disk_error:
    mov si, msg_err
    call print_rm
.halt:
    hlt
    jmp .halt

print_rm:
    push ax
    push bx
    mov ah, 0x0E
    mov bh, 0x00
.loop:
    lodsb
    test al, al
    jz .done
    int 0x10
    jmp .loop
.done:
    pop bx
    pop ax
    ret

boot_drive: db 0
msg_boot:   db "CHiCKenOS is hatching...", 13, 10, 0
msg_err:    db "Disk read error!", 13, 10, 0
msg_ok: db "Kernel loaded, switching...", 13, 10, 0

read_sector:    db 0
read_head:      db 0
read_cylinder:  db 0
sectors_left:   dw 0

gdt_start:
    dq 0x0000000000000000
gdt_code:
    dw 0xFFFF
    dw 0x0000
    db 0x00
    db 10011010b
    db 11001111b
    db 0x00
gdt_data:
    dw 0xFFFF
    dw 0x0000
    db 0x00
    db 10010010b
    db 11001111b
    db 0x00
gdt_end:

gdt_descriptor:
    dw gdt_end - gdt_start - 1
    dd gdt_start

CODE_SEG EQU gdt_code - gdt_start
DATA_SEG EQU gdt_data - gdt_start

BITS 32
init_pm:
    mov ax, DATA_SEG
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    mov esp, 0x0009FC00
    mov eax, 0x00010000 ;add
    jmp eax

times 510 - ($ - $$) db 0
dw 0xAA55
