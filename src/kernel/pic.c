#include "../include/pic.h"

static inline void outb(uint16_t port, uint8_t value)
{
    __asm__ volatile ("outb %0, %1" : : "a"(value), "Nd"(port));
}

static inline uint8_t inb(uint16_t port)
{
    uint8_t ret;
    __asm__ volatile ("inb %1, %0" : "=a"(ret) : "Nd"(port));
    return (ret);
}

static inline void io_wait(void)
{
    outb(0x80, 0);
}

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

void pic_send_eoi(uint8_t irq)
{
    if (irq >= 8)
    {
        outb(PIC2_COMMAND, PIC_EOI);
    }
    outb(PIC1_COMMAND, PIC_EOI);
}

void pic_set_mask(uint8_t irq)
{
    uint16_t    port;
    uint8_t     value;

    if (irq < 8)
    {
        port = PIC1_DATA;
    }
    else
    {
        port = PIC2_DATA;
        irq = (uint8_t)(irq - 8);
    }

    value = inb(port);
    value = (uint8_t)(value | (1U << irq));
    outb(port, value);
}

void pic_clear_mask(uint8_t irq)
{
    uint16_t    port;
    uint8_t     value;

    if (irq < 8)
    {
        port = PIC1_DATA;
    }
    else
    {
        port = PIC2_DATA;
        irq = (uint8_t)(irq - 8);
    }

    value = inb(port);
    value = (uint8_t)(value & ~(1U << irq));
    outb(port, value);
}
