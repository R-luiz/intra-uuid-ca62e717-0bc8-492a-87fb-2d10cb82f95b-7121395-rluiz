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

/* Write to port 0x80 (POST diagnostic port) to introduce a short I/O delay.
   Required after sending commands to the PIC to let the chip settle. */
static inline void io_wait(void)
{
    outb(0x80, 0); // Port 0x80 is a safe "throwaway" port used purely for timing
}

/* Initialise both 8259A PICs in cascade mode and remap their IRQ vectors.
   By default the BIOS maps IRQ0-7 to vectors 0x08-0x0F which collide with
   CPU exceptions, so we remap PIC1 to vectors 32-39 and PIC2 to 40-47.
   All IRQs are masked at the end; drivers unmask only what they need. */
void pic_init(void)
{
    // ICW1: start initialisation sequence, tell each PIC that ICW4 will follow
    outb(PIC1_COMMAND, (uint8_t)(ICW1_INIT | ICW1_ICW4));
    io_wait();
    outb(PIC2_COMMAND, (uint8_t)(ICW1_INIT | ICW1_ICW4));
    io_wait();

    // ICW2: set vector offsets — PIC1 IRQs 0-7 → vectors 32-39
    outb(PIC1_DATA, 32);
    io_wait();
    // PIC2 IRQs 8-15 → vectors 40-47
    outb(PIC2_DATA, 40);
    io_wait();

    // ICW3: configure cascade — master has a slave on IR2 (bit 2 = 0b00000100)
    outb(PIC1_DATA, 4); // Master: slave connected to IR2
    io_wait();
    outb(PIC2_DATA, 2); // Slave: its cascade identity is IR2 on master
    io_wait();

    // ICW4: use 8086 mode (not MCS-80 mode)
    outb(PIC1_DATA, ICW4_8086);
    io_wait();
    outb(PIC2_DATA, ICW4_8086);
    io_wait();

    // Mask all IRQs — 0xFF means every bit is set (masked/disabled)
    outb(PIC1_DATA, 0xFF);
    outb(PIC2_DATA, 0xFF);
}

/* Send an End-Of-Interrupt signal so the PIC accepts the next interrupt.
   IRQs 8-15 come through the slave, so both PICs must be notified. */
void pic_send_eoi(uint8_t irq)
{
    if (irq >= 8)
    {
        outb(PIC2_COMMAND, PIC_EOI); // Notify slave first
    }
    outb(PIC1_COMMAND, PIC_EOI); // Always notify master
}

/* Disable (mask) a specific IRQ line so it can no longer trigger interrupts.
   Sets the corresponding bit in the PIC's Interrupt Mask Register. */
void pic_set_mask(uint8_t irq)
{
    uint16_t    Port;
    uint8_t     Mask;

    if (irq < 8)
    {
        Port = PIC1_DATA; // IRQs 0-7 belong to the master PIC
    }
    else
    {
        Port = PIC2_DATA;
        irq = (uint8_t)(irq - 8); // Normalise to slave's local pin number
    }

    Mask = inb(Port);
    Mask = (uint8_t)(Mask | (1U << irq)); // Set bit = masked (disabled)
    outb(Port, Mask);
}

/* Enable (unmask) a specific IRQ line so it can trigger interrupts again.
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
        irq = (uint8_t)(irq - 8); // Normalise to slave's local pin number
    }

    Mask = inb(Port);
    Mask = (uint8_t)(Mask & ~(1U << irq)); // Clear bit = unmasked (enabled)
    outb(Port, Mask);
}
