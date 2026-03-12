; Multiboot header flags: request page alignment and a memory map from GRUB
MBOOT_PAGE_ALIGN    equ 1 << 0
MBOOT_MEM_INFO      equ 1 << 1
MBOOT_HEADER_MAGIC  equ 0x1BADB002
MBOOT_HEADER_FLAGS  equ MBOOT_PAGE_ALIGN | MBOOT_MEM_INFO
MBOOT_CHECKSUM      equ -(MBOOT_HEADER_MAGIC + MBOOT_HEADER_FLAGS)

STACK_SIZE          equ 16384   ; 16 KB

; Multiboot header must appear in the first 8 KB of the binary
section .multiboot
align 4
    dd MBOOT_HEADER_MAGIC
    dd MBOOT_HEADER_FLAGS
    dd MBOOT_CHECKSUM

section .bss
align 16
stack_bottom:
    resb STACK_SIZE
stack_top:

; GDT: null descriptor, kernel code (0x08), kernel data (0x10)
; Flat 4 GB model, 4 KB granularity, 32-bit segments
section .rodata
align 16
gdt_start:
    dq 0x0000000000000000   ; Null descriptor — required by x86 spec
    dw 0xFFFF               ; Code: limit low
    dw 0x0000               ; Code: base low
    db 0x00                 ; Code: base mid
    db 0x9A                 ; Code: present, DPL0, executable, readable
    db 0xCF                 ; Code: 4 KB granularity, 32-bit, limit high 0xF
    db 0x00                 ; Code: base high
    dw 0xFFFF               ; Data: limit low
    dw 0x0000               ; Data: base low
    db 0x00                 ; Data: base mid
    db 0x92                 ; Data: present, DPL0, writable
    db 0xCF                 ; Data: 4 KB granularity, 32-bit, limit high 0xF
    db 0x00                 ; Data: base high
gdt_end:

gdt_descriptor:
    dw gdt_end - gdt_start - 1
    dd gdt_start

CODE_SEG equ 0x08
DATA_SEG equ 0x10

section .text
global _start
extern kernel_main

; Entry point after GRUB loads the kernel. Saves multiboot registers,
; loads the GDT, reloads segment registers, sets up the stack, then
; calls kernel_main. Never returns.
_start:
    cli
    mov edi, eax
    mov esi, ebx
    lgdt [gdt_descriptor]
    jmp CODE_SEG:.reload_segments

.reload_segments:
    mov ax, DATA_SEG
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    mov esp, stack_top
    xor ebp, ebp
    push esi
    push edi
    call kernel_main

.hang:
    cli
    hlt
    jmp .hang
