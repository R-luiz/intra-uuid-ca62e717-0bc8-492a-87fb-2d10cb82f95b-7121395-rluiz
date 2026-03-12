#include "../include/idt.h"
#include "../lib/string.h"

/* IDT array: 256 entries covering all possible interrupt vectors.
   Aligned to 16 bytes because the LIDT instruction requires it. */
static t_idt_entry  g_Idt[IDT_ENTRIES] ALIGNED(16);

/* IDTR pseudo-descriptor: the 6-byte structure loaded into the CPU's IDTR register. */
static t_idt_ptr    g_IdtPtr;

/* Write a single gate descriptor into the IDT at slot 'num'.
   'base' is the address of the handler function, 'sel' is the code segment
   selector (always 0x08 for kernel code), and 'flags' encodes the gate type
   and privilege level. */
void idt_set_gate(uint8_t num, uint32_t base, uint16_t sel, uint8_t flags)
{
    // Split the 32-bit handler address across the two offset fields of the descriptor
    g_Idt[num].OffsetLow = (uint16_t)(base & 0xFFFF);
    g_Idt[num].OffsetHigh = (uint16_t)((base >> 16) & 0xFFFF);
    g_Idt[num].Selector = sel;
    g_Idt[num].Reserved = 0; // Must always be zero per Intel spec
    g_Idt[num].TypeAttr = flags;
}

/* Populate all 256 IDT entries and load the IDT into the CPU.
   Vectors 0-31 handle CPU exceptions, 32-47 handle PIC hardware IRQs,
   and 48-255 get a default stub that simply returns from the interrupt. */
void idt_init(void)
{
    uint16_t    I;
    uint8_t     Flags;

    k_memset(g_Idt, 0, sizeof(g_Idt));

    // Limit = size - 1 (standard IDTR encoding)
    g_IdtPtr.Limit = (uint16_t)(sizeof(g_Idt) - 1);
    g_IdtPtr.Base = (uint32_t)&g_Idt;

    // 0x8E = PRESENT | DPL0 | 32-bit interrupt gate
    Flags = (uint8_t)(IDT_FLAG_PRESENT | IDT_FLAG_DPL0 | IDT_GATE_INT32);

    // Vectors 0-31: CPU exceptions (division by zero, page fault, etc.)
    idt_set_gate(0, (uint32_t)isr_stub_0, 0x08, Flags);
    idt_set_gate(1, (uint32_t)isr_stub_1, 0x08, Flags);
    idt_set_gate(2, (uint32_t)isr_stub_2, 0x08, Flags);
    idt_set_gate(3, (uint32_t)isr_stub_3, 0x08, Flags);
    idt_set_gate(4, (uint32_t)isr_stub_4, 0x08, Flags);
    idt_set_gate(5, (uint32_t)isr_stub_5, 0x08, Flags);
    idt_set_gate(6, (uint32_t)isr_stub_6, 0x08, Flags);
    idt_set_gate(7, (uint32_t)isr_stub_7, 0x08, Flags);
    idt_set_gate(8, (uint32_t)isr_stub_8, 0x08, Flags);
    idt_set_gate(9, (uint32_t)isr_stub_9, 0x08, Flags);
    idt_set_gate(10, (uint32_t)isr_stub_10, 0x08, Flags);
    idt_set_gate(11, (uint32_t)isr_stub_11, 0x08, Flags);
    idt_set_gate(12, (uint32_t)isr_stub_12, 0x08, Flags);
    idt_set_gate(13, (uint32_t)isr_stub_13, 0x08, Flags);
    idt_set_gate(14, (uint32_t)isr_stub_14, 0x08, Flags);
    idt_set_gate(15, (uint32_t)isr_stub_15, 0x08, Flags);
    idt_set_gate(16, (uint32_t)isr_stub_16, 0x08, Flags);
    idt_set_gate(17, (uint32_t)isr_stub_17, 0x08, Flags);
    idt_set_gate(18, (uint32_t)isr_stub_18, 0x08, Flags);
    idt_set_gate(19, (uint32_t)isr_stub_19, 0x08, Flags);
    idt_set_gate(20, (uint32_t)isr_stub_20, 0x08, Flags);
    idt_set_gate(21, (uint32_t)isr_stub_21, 0x08, Flags);
    idt_set_gate(22, (uint32_t)isr_stub_22, 0x08, Flags);
    idt_set_gate(23, (uint32_t)isr_stub_23, 0x08, Flags);
    idt_set_gate(24, (uint32_t)isr_stub_24, 0x08, Flags);
    idt_set_gate(25, (uint32_t)isr_stub_25, 0x08, Flags);
    idt_set_gate(26, (uint32_t)isr_stub_26, 0x08, Flags);
    idt_set_gate(27, (uint32_t)isr_stub_27, 0x08, Flags);
    idt_set_gate(28, (uint32_t)isr_stub_28, 0x08, Flags);
    idt_set_gate(29, (uint32_t)isr_stub_29, 0x08, Flags);
    idt_set_gate(30, (uint32_t)isr_stub_30, 0x08, Flags);
    idt_set_gate(31, (uint32_t)isr_stub_31, 0x08, Flags);

    // Vectors 32-47: hardware IRQs remapped from PIC (IRQ0=32, IRQ15=47)
    idt_set_gate(32, (uint32_t)irq_stub_0, 0x08, Flags);
    idt_set_gate(33, (uint32_t)irq_stub_1, 0x08, Flags);
    idt_set_gate(34, (uint32_t)irq_stub_2, 0x08, Flags);
    idt_set_gate(35, (uint32_t)irq_stub_3, 0x08, Flags);
    idt_set_gate(36, (uint32_t)irq_stub_4, 0x08, Flags);
    idt_set_gate(37, (uint32_t)irq_stub_5, 0x08, Flags);
    idt_set_gate(38, (uint32_t)irq_stub_6, 0x08, Flags);
    idt_set_gate(39, (uint32_t)irq_stub_7, 0x08, Flags);
    idt_set_gate(40, (uint32_t)irq_stub_8, 0x08, Flags);
    idt_set_gate(41, (uint32_t)irq_stub_9, 0x08, Flags);
    idt_set_gate(42, (uint32_t)irq_stub_10, 0x08, Flags);
    idt_set_gate(43, (uint32_t)irq_stub_11, 0x08, Flags);
    idt_set_gate(44, (uint32_t)irq_stub_12, 0x08, Flags);
    idt_set_gate(45, (uint32_t)irq_stub_13, 0x08, Flags);
    idt_set_gate(46, (uint32_t)irq_stub_14, 0x08, Flags);
    idt_set_gate(47, (uint32_t)irq_stub_15, 0x08, Flags);

    // Vectors 48-255: unused — assigned a minimal handler to avoid triple faults
    I = 48;
    while (I < IDT_ENTRIES)
    {
        idt_set_gate((uint8_t)I, (uint32_t)default_int_stub, 0x08, Flags);
        I++;
    }

    idt_load();
}

/* Load g_IdtPtr into the CPU's IDTR register using the LIDT instruction.
   After this the CPU will look up interrupt handlers in g_Idt. */
void idt_load(void)
{
    __asm__ volatile ("lidt %0" : : "m"(g_IdtPtr));
}
