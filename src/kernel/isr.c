#include "kernel.h"
#include "../include/idt.h"
#include "../include/pic.h"
#include "../include/keyboard.h"
#include "../include/mouse.h"
#include "../include/vtty.h"

/* Handle a CPU exception (vectors 0-31).
   For now we halt immediately because exceptions mean the kernel is in an
   unrecoverable state — no safe way to continue. */
void isr_handler(void)
{
    __asm__ volatile ("cli; hlt");
    while (1) { __asm__ volatile ("hlt"); }
}

/* Process all queued keyboard events after an IRQ1 interrupt.
   Translates scancodes to ASCII, and routes Alt+F1-F4 to terminal switching
   instead of printing them as characters. */
static void handle_keyboard_irq(void)
{
    t_key_event Key;
    bool_t      AltHeld;

    keyboard_handler(); // Read scancode from hardware and queue the event

    while (keyboard_has_key())
    {
        Key = keyboard_get_key();
        AltHeld = keyboard_alt_pressed();

        if (AltHeld && Key.Scancode >= KEY_F1 && Key.Scancode <= KEY_F4)
        {
            // Alt+F1-F4 switches virtual terminals (F1=0, F2=1, F3=2, F4=3)
            vtty_switch((uint8_t)(Key.Scancode - KEY_F1));
        }
        else if (Key.Ascii != 0)
        {
            vtty_putchar(Key.Ascii); // Print printable characters to active terminal
        }
    }
}

/* Process all queued mouse events after an IRQ12 interrupt.
   Only handles scroll wheel movement — positive delta scrolls up, negative down.
   Button clicks and pointer movement are captured but not acted upon here. */
static void handle_mouse_irq(void)
{
    t_mouse_event Event;

    mouse_handler(); // Read packet bytes from hardware and queue the event

    while (mouse_has_event())
    {
        Event = mouse_get_event();

        if (Event.DeltaZ > 0)
        {
            vtty_scroll_up(3);   // Scroll up 3 lines per wheel tick
        }
        else if (Event.DeltaZ < 0)
        {
            vtty_scroll_down(3); // Scroll down 3 lines per wheel tick
        }
    }
}

/* Dispatch a hardware interrupt to its device handler.
   'irq_num' is the raw IDT vector (32-47); we subtract 32 to get the
   PIC-relative IRQ index (0-15) before routing. */
void irq_handler(uint32_t irq_num)
{
    uint8_t IrqIndex;

    IrqIndex = (uint8_t)(irq_num - 32); // Convert IDT vector to PIC IRQ index

    if (IrqIndex == 1)          // IRQ1 = PS/2 keyboard
    {
        handle_keyboard_irq();
    }
    else if (IrqIndex == 12)    // IRQ12 = PS/2 mouse
    {
        handle_mouse_irq();
    }
    else
    {
        pic_send_eoi(IrqIndex); // Acknowledge unhandled IRQs so the PIC is not stuck
    }
}
