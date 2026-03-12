extern isr_handler
extern irq_handler

; ISR_NOERRCODE: stub for CPU exceptions that do NOT push an error code.
; Pushes a dummy zero so the stack layout matches ISR_ERRCODE, then the
; interrupt number, and jumps to the shared handler.
%macro ISR_NOERRCODE 1
global isr_stub_%1
isr_stub_%1:
    cli
    push dword 0    ; Dummy error code — keeps stack layout uniform
    push dword %1   ; Interrupt number passed to isr_handler
    jmp isr_common_stub
%endmacro

; ISR_ERRCODE: stub for CPU exceptions that DO push an error code automatically.
; The CPU already placed the error code on the stack, so we just push the number.
%macro ISR_ERRCODE 1
global isr_stub_%1
isr_stub_%1:
    cli
    push dword %1   ; Interrupt number (error code already on stack from CPU)
    jmp isr_common_stub
%endmacro

; IRQ_STUB: stub for hardware interrupts (IRQs 0-15).
; Adds 32 to the IRQ number because the PIC remaps IRQs to vectors 32-47.
%macro IRQ_STUB 1
global irq_stub_%1
irq_stub_%1:
    cli
    push dword 0            ; Dummy — keeps stack layout consistent with ISR stubs
    push dword (%1 + 32)    ; Vector number = IRQ + 32 (PIC offset)
    jmp irq_common_stub
%endmacro

; CPU exceptions 0-31 — Intel-defined, see IA-32 manual vol. 3 chapter 6
; Exceptions 8, 10-14, 17, 30 have CPU-generated error codes; the rest do not
ISR_NOERRCODE 0     ; #DE Divide Error
ISR_NOERRCODE 1     ; #DB Debug
ISR_NOERRCODE 2     ;    NMI
ISR_NOERRCODE 3     ; #BP Breakpoint
ISR_NOERRCODE 4     ; #OF Overflow
ISR_NOERRCODE 5     ; #BR BOUND range exceeded
ISR_NOERRCODE 6     ; #UD Invalid Opcode
ISR_NOERRCODE 7     ; #NM Device Not Available
ISR_ERRCODE 8       ; #DF Double Fault (error code always 0)
ISR_NOERRCODE 9     ;    Coprocessor Segment Overrun (reserved)
ISR_ERRCODE 10      ; #TS Invalid TSS
ISR_ERRCODE 11      ; #NP Segment Not Present
ISR_ERRCODE 12      ; #SS Stack-Segment Fault
ISR_ERRCODE 13      ; #GP General Protection Fault
ISR_ERRCODE 14      ; #PF Page Fault
ISR_NOERRCODE 15    ;    Reserved
ISR_NOERRCODE 16    ; #MF x87 FPU Floating-Point Error
ISR_ERRCODE 17      ; #AC Alignment Check
ISR_NOERRCODE 18    ; #MC Machine Check
ISR_NOERRCODE 19    ; #XM SIMD Floating-Point Exception
ISR_NOERRCODE 20    ; #VE Virtualisation Exception
ISR_NOERRCODE 21    ;    Reserved
ISR_NOERRCODE 22    ;    Reserved
ISR_NOERRCODE 23    ;    Reserved
ISR_NOERRCODE 24    ;    Reserved
ISR_NOERRCODE 25    ;    Reserved
ISR_NOERRCODE 26    ;    Reserved
ISR_NOERRCODE 27    ;    Reserved
ISR_NOERRCODE 28    ;    Reserved
ISR_NOERRCODE 29    ;    Reserved
ISR_ERRCODE 30      ; #SX Security Exception
ISR_NOERRCODE 31    ;    Reserved

; Hardware IRQs 0-15 (mapped to IDT vectors 32-47 after PIC remapping)
IRQ_STUB 0      ; Timer (PIT)
IRQ_STUB 1      ; Keyboard
IRQ_STUB 2      ; Cascade from slave PIC
IRQ_STUB 3      ; COM2
IRQ_STUB 4      ; COM1
IRQ_STUB 5      ; LPT2 / Sound card
IRQ_STUB 6      ; Floppy disk
IRQ_STUB 7      ; LPT1
IRQ_STUB 8      ; Real-time clock
IRQ_STUB 9      ; Free / ACPI
IRQ_STUB 10     ; Free
IRQ_STUB 11     ; Free
IRQ_STUB 12     ; PS/2 Mouse
IRQ_STUB 13     ; FPU / Coprocessor
IRQ_STUB 14     ; Primary ATA hard disk
IRQ_STUB 15     ; Secondary ATA hard disk

; isr_common_stub: shared tail for all CPU exception handlers.
; Saves all general-purpose registers, switches to the kernel data segment,
; calls the C handler, then restores everything and returns with iret.
isr_common_stub:
    pusha               ; Save eax ecx edx ebx esp ebp esi edi

    xor eax, eax
    mov ax, ds          ; Save current data segment selector
    push eax

    mov ax, 0x10        ; 0x10 = kernel data segment selector
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax

    call isr_handler    ; Call C function — stack holds error code + int number

    pop eax             ; Restore original data segment
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax

    popa
    add esp, 8          ; Discard error code and interrupt number pushed before pusha
    iret                ; Restore eip, cs, eflags (and esp/ss if privilege changed)


; irq_common_stub: shared tail for all hardware interrupt handlers.
; Same as isr_common_stub but also extracts the IRQ vector number from the
; stack and passes it to irq_handler as an argument.
irq_common_stub:
    pusha

    xor eax, eax
    mov ax, ds          ; Save data segment
    push eax

    mov ax, 0x10        ; Switch to kernel data segment
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax

    ; Extract the IRQ vector number that was pushed before pusha.
    ; Stack layout at this point (from top): saved_ds (4), pusha regs (32),
    ; irq_vector (4), dummy 0 (4) — so irq_vector is at esp + 36.
    mov eax, [esp + 36]
    push eax            ; Push as argument to irq_handler

    call irq_handler    ; void irq_handler(uint32_t irq_num)

    add esp, 4          ; Clean up irq_num argument

    pop eax             ; Restore data segment
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax

    popa
    add esp, 8          ; Discard dummy 0 and irq vector
    iret


; default_int_stub: silently ignores any unhandled interrupt vector (48-255).
global default_int_stub
default_int_stub:
    iret
