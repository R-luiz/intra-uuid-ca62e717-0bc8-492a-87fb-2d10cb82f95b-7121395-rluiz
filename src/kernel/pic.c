#include "../include/pic.h"

/* Write a single byte to an x86 I/O port.
   Used for all PIC communication since the 8259A is port-mapped, not memory-mapped. */
static inline void outb(uint16_t port, uint8_t value)
{
    __asm__ volatile ("outb %0, %1" : : "a"(value), "Nd"(port));
}

/* Read a single byte from an x86 I/O port and return it. */
static inline uint8_t inb(uint16_t port)
{
    uint8_t Value;
    __asm__ volatile ("inb %1, %0" : "=a"(Value) : "Nd"(port));
    return (Value);
}

/* Write to port 0x80 to introduce a short I/O delay after PIC commands.
   Port 0x80 is a POST diagnostic port — safe to write to with no side effects. */
static inline void io_wait(void)
{
    outb(0x80, 0);
}

/* Initialise both 8259A PICs in cascade mode and remap their IRQ vectors.
   The BIOS default maps IRQ0-7 to vectors 0x08-0x0F, which collide with CPU
   exceptions, so we remap PIC1 to vectors 32-39 and PIC2 to vectors 40-47.
   All IRQs are masked at the end; each driver unmasks only what it needs. */
void pic_init(void)
{
    outb(PIC1_COMMAND, (uint8_t)(ICW1_INIT | ICW1_ICW4));
    io_wait();
    outb(PIC2_COMMAND, (uint8_t)(ICW1_INIT | ICW1_ICW4));
    io_wait();

    outb(PIC1_DATA, 32);
    io_wait();
    outb(PIC2_DATA, 40);
    io_wait();

    outb(PIC1_DATA, 4);
    io_wait();
    outb(PIC2_DATA, 2);
    io_wait();

    outb(PIC1_DATA, ICW4_8086);
    io_wait();
    outb(PIC2_DATA, ICW4_8086);
    io_wait();

    outb(PIC1_DATA, 0xFF);
    outb(PIC2_DATA, 0xFF);
}

/* Send an End-Of-Interrupt signal so the PIC can accept the next interrupt.
   IRQs 8-15 come through the slave, so both PICs must receive the signal. */
void pic_send_eoi(uint8_t irq)
{
    if (irq >= 8)
    {
        outb(PIC2_COMMAND, PIC_EOI);
    }
    outb(PIC1_COMMAND, PIC_EOI);
}

/* Disable a specific IRQ line so it no longer triggers interrupts.
   Sets the corresponding bit in the PIC's Interrupt Mask Register. */
void pic_set_mask(uint8_t irq)
{
    uint16_t    Port;
    uint8_t     Mask;

    if (irq < 8)
    {
        Port = PIC1_DATA;
    }
    else
    {
        Port = PIC2_DATA;
        irq = (uint8_t)(irq - 8);
    }

    Mask = inb(Port);
    Mask = (uint8_t)(Mask | (1U << irq));
    outb(Port, Mask);
}

/* Enable a specific IRQ line so it can trigger interrupts again.
   Clears the corresponding bit in the PIC's Interrupt Mask Register. */
void pic_clear_mask(uint8_t irq)
{
    uint16_t    Port;
    uint8_t     Mask;

    if (irq < 8)
    {
        Port = PIC1_DATA;
    }
    else
    {
        Port = PIC2_DATA;
        irq = (uint8_t)(irq - 8);
    }

    Mask = inb(Port);
    Mask = (uint8_t)(Mask & ~(1U << irq));
    outb(Port, Mask);
}
