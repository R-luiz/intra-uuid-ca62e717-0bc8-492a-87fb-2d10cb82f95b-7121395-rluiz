; Multiboot header flags: request page alignment and memory map from bootloader
MBOOT_PAGE_ALIGN    equ 1 << 0
MBOOT_MEM_INFO      equ 1 << 1
MBOOT_HEADER_MAGIC  equ 0x1BADB002         ; Magic number GRUB looks for
MBOOT_HEADER_FLAGS  equ MBOOT_PAGE_ALIGN | MBOOT_MEM_INFO
MBOOT_CHECKSUM      equ -(MBOOT_HEADER_MAGIC + MBOOT_HEADER_FLAGS) ; Must sum to zero

STACK_SIZE          equ 16384              ; 16 KB kernel stack

; Multiboot header: must appear in the first 8 KB of the binary so GRUB finds it
section .multiboot
align 4
    dd MBOOT_HEADER_MAGIC
    dd MBOOT_HEADER_FLAGS
    dd MBOOT_CHECKSUM

; Reserve stack space in BSS (zero-initialised, no file space consumed)
section .bss
align 16
stack_bottom:
    resb STACK_SIZE
stack_top:

; GDT: three entries — null, kernel code (0x08), kernel data (0x10)
; All segments span the full 4 GB address space (flat model, granularity=4 KB)
section .rodata
align 16
gdt_start:
    dq 0x0000000000000000   ; Null descriptor — required by x86 spec
    dw 0xFFFF               ; Code segment: limit low
    dw 0x0000               ; Code segment: base low
    db 0x00                 ; Code segment: base mid
    db 0x9A                 ; Code segment: present, DPL0, executable, readable
    db 0xCF                 ; Code segment: 4KB granularity, 32-bit, limit high 0xF
    db 0x00                 ; Code segment: base high
    dw 0xFFFF               ; Data segment: limit low
    dw 0x0000               ; Data segment: base low
    db 0x00                 ; Data segment: base mid
    db 0x92                 ; Data segment: present, DPL0, writable
    db 0xCF                 ; Data segment: 4KB granularity, 32-bit, limit high 0xF
    db 0x00                 ; Data segment: base high
gdt_end:

; GDTR pseudo-descriptor: 6-byte structure fed to lgdt
gdt_descriptor:
    dw gdt_end - gdt_start - 1  ; Limit = size - 1
    dd gdt_start                ; Linear base address of GDT

CODE_SEG equ 0x08   ; Selector for kernel code segment
DATA_SEG equ 0x10   ; Selector for kernel data segment

section .text
global _start
extern kernel_main

; _start: CPU entry point after GRUB hands off control.
; Saves multiboot registers, loads GDT, reloads segment registers,
; sets up the stack, then calls kernel_main in C.
_start:
    cli                         ; Disable interrupts while setting up GDT
    mov edi, eax                ; Save multiboot magic (passed by GRUB in eax)
    mov esi, ebx                ; Save multiboot info pointer (passed in ebx)
    lgdt [gdt_descriptor]       ; Load new GDT into GDTR
    jmp CODE_SEG:.reload_segments ; Far jump to flush the instruction pipeline

; .reload_segments: reload all segment registers after the GDT is live
.reload_segments:
    mov ax, DATA_SEG
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    mov esp, stack_top  ; Point stack pointer to top of reserved BSS region
    xor ebp, ebp        ; Clear frame pointer (marks end of call stack for backtraces)
    push esi            ; Pass multiboot info pointer as second argument
    push edi            ; Pass multiboot magic as first argument
    call kernel_main    ; Enter the C kernel — should never return

; .hang: safety net if kernel_main somehow returns — halt forever
.hang:
    cli
    hlt
    jmp .hang
