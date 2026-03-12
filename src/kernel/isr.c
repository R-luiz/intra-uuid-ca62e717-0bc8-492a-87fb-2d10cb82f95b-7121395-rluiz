#include "kernel.h"
#include "../include/idt.h"
#include "../include/pic.h"
#include "../include/keyboard.h"
#include "../include/mouse.h"
#include "../include/vtty.h"

/* Handle a CPU exception (vectors 0-31).
   Halts immediately — exceptions mean the kernel is in an unrecoverable state. */
void isr_handler(void)
{
    __asm__ volatile ("cli; hlt");
    while (1) { __asm__ volatile ("hlt"); }
}

/* Process all queued keyboard events after an IRQ1 interrupt.
   Alt+F1-F4 switches virtual terminals; all other printable keys go to the
   active terminal. */
static void handle_keyboard_irq(void)
{
    t_key_event Key;
    bool_t      AltHeld;

    keyboard_handler();

    while (keyboard_has_key())
    {
        Key = keyboard_get_key();
        AltHeld = keyboard_alt_pressed();

        if (AltHeld && Key.Scancode >= KEY_F1 && Key.Scancode <= KEY_F4)
        {
            vtty_switch((uint8_t)(Key.Scancode - KEY_F1));
        }
        else if (Key.Ascii != 0)
        {
            vtty_putchar(Key.Ascii);
        }
    }
}

/* Process all queued mouse events after an IRQ12 interrupt.
   Only the scroll wheel is acted upon; button and motion data are consumed
   but not forwarded further. */
static void handle_mouse_irq(void)
{
    t_mouse_event Event;

    mouse_handler();

    while (mouse_has_event())
    {
        Event = mouse_get_event();

        if (Event.DeltaZ > 0)
        {
            vtty_scroll_up(3);
        }
        else if (Event.DeltaZ < 0)
        {
            vtty_scroll_down(3);
        }
    }
}

/* Dispatch a hardware interrupt to the right device handler.
   irq_num is the raw IDT vector (32-47); subtracting 32 gives the PIC-relative
   IRQ index used by the hardware. */
void irq_handler(uint32_t irq_num)
{
    uint8_t IrqIndex;

    IrqIndex = (uint8_t)(irq_num - 32);

    if (IrqIndex == 1)
    {
        handle_keyboard_irq();
    }
    else if (IrqIndex == 12)
    {
        handle_mouse_irq();
    }
    else
    {
        pic_send_eoi(IrqIndex);
    }
}
