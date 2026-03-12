#ifndef IDT_H
#define IDT_H

#include "types.h"

#define IDT_ENTRIES         256
#define IDT_ENTRY_SIZE      8

#define IRQ_BASE            32
#define IRQ_KEYBOARD        (IRQ_BASE + 1)
#define IRQ_TIMER           (IRQ_BASE + 0)

#define IDT_GATE_TASK       0x5
#define IDT_GATE_INT16      0x6
#define IDT_GATE_TRAP16     0x7
#define IDT_GATE_INT32      0xE
#define IDT_GATE_TRAP32     0xF

#define IDT_FLAG_PRESENT    0x80
#define IDT_FLAG_DPL0       0x00
#define IDT_FLAG_DPL3       0x60

typedef struct s_idt_entry
{
    uint16_t    OffsetLow;
    uint16_t    Selector;
    uint8_t     Reserved;
    uint8_t     TypeAttr;
    uint16_t    OffsetHigh;
}   PACKED t_idt_entry;

typedef struct s_idt_ptr
{
    uint16_t    Limit;
    uint32_t    Base;
}   PACKED t_idt_ptr;

typedef struct s_interrupt_frame
{
    uint32_t    Eip;
    uint32_t    Cs;
    uint32_t    EFlags;
    uint32_t    Esp;
    uint32_t    Ss;
}   t_interrupt_frame;

void    idt_init(void);
void    idt_set_gate(uint8_t num, uint32_t base, uint16_t sel, uint8_t flags);
void    idt_load(void);

extern void isr_stub_0(void);
extern void isr_stub_1(void);
extern void isr_stub_2(void);
extern void isr_stub_3(void);
extern void isr_stub_4(void);
extern void isr_stub_5(void);
extern void isr_stub_6(void);
extern void isr_stub_7(void);
extern void isr_stub_8(void);
extern void isr_stub_9(void);
extern void isr_stub_10(void);
extern void isr_stub_11(void);
extern void isr_stub_12(void);
extern void isr_stub_13(void);
extern void isr_stub_14(void);
extern void isr_stub_15(void);
extern void isr_stub_16(void);
extern void isr_stub_17(void);
extern void isr_stub_18(void);
extern void isr_stub_19(void);
extern void isr_stub_20(void);
extern void isr_stub_21(void);
extern void isr_stub_22(void);
extern void isr_stub_23(void);
extern void isr_stub_24(void);
extern void isr_stub_25(void);
extern void isr_stub_26(void);
extern void isr_stub_27(void);
extern void isr_stub_28(void);
extern void isr_stub_29(void);
extern void isr_stub_30(void);
extern void isr_stub_31(void);

extern void irq_stub_0(void);
extern void irq_stub_1(void);
extern void irq_stub_2(void);
extern void irq_stub_3(void);
extern void irq_stub_4(void);
extern void irq_stub_5(void);
extern void irq_stub_6(void);
extern void irq_stub_7(void);
extern void irq_stub_8(void);
extern void irq_stub_9(void);
extern void irq_stub_10(void);
extern void irq_stub_11(void);
extern void irq_stub_12(void);
extern void irq_stub_13(void);
extern void irq_stub_14(void);
extern void irq_stub_15(void);

extern void default_int_stub(void);

void    isr_handler(void);
void    irq_handler(uint32_t irq_num);

#endif
