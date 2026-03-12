#include "kernel.h"
#include "../include/idt.h"
#include "../include/pic.h"
#include "../include/keyboard.h"
#include "../include/mouse.h"
#include "../include/vtty.h"

/* Wrap GCC's built-in variadic argument macros so we do not depend on
   <stdarg.h>, which is not available in a freestanding environment. */
typedef __builtin_va_list   va_list;
#define va_start(ap, last)  __builtin_va_start(ap, last)
#define va_arg(ap, type)    __builtin_va_arg(ap, type)
#define va_end(ap)          __builtin_va_end(ap)

/* Display a red-screen error message and halt the CPU permanently.
   Called via the KERNEL_PANIC() macro which injects __FILE__ and __LINE__
   so the crash location is always shown. Never returns. */
void NORETURN kernel_panic(const char *file, int line, const char *msg)
{
    char LineStr[12]; // Enough for any 32-bit decimal number + null

    vga_set_color(vga_make_color(VGA_COLOR_WHITE, VGA_COLOR_RED));
    vga_clear();

    vga_putstr("\n\n");
    vga_putstr("  =============================================\n");
    vga_putstr("              KERNEL PANIC\n");
    vga_putstr("  =============================================\n\n");
    vga_putstr("  File: ");
    vga_putstr(file);
    vga_putstr("\n");
    vga_putstr("  Line: ");
    k_itoa(line, LineStr, 10);
    vga_putstr(LineStr);
    vga_putstr("\n\n");
    vga_putstr("  Message: ");
    vga_putstr(msg);
    vga_putstr("\n\n");
    vga_putstr("  System halted.\n");

    while (1) // Disable interrupts and halt; loop so the compiler knows we do not return
    {
        __asm__ volatile ("cli");
        __asm__ volatile ("hlt");
    }
}

/* Convert a number to a string and print it via vga_putstr.
   Supports signed (base 10) and unsigned integers in any base 2-16.
   When base is 16 and uppercase is 0 the hex digits a-f are lowercased. */
static void printk_putnum(uint32_t num, int base, int is_signed, int uppercase)
{
    char DigitBuf[33]; // 32 binary digits + null terminator

    if (is_signed)
    {
        k_itoa((int32_t)num, DigitBuf, base);
    }
    else
    {
        k_utoa(num, DigitBuf, base);
    }
    if (!uppercase && base == 16)
    {
        // k_itoa/k_utoa produce uppercase hex — convert A-F to a-f
        size_t I = 0;
        while (DigitBuf[I] != '\0')
        {
            if (DigitBuf[I] >= 'A' && DigitBuf[I] <= 'F')
            {
                DigitBuf[I] = DigitBuf[I] + ('a' - 'A');
            }
            I++;
        }
    }
    vga_putstr(DigitBuf);
}

/* Kernel printf: format and print to the VGA screen.
   Supported specifiers: %s %c %d %i %u %x %X %p %%.
   NULL string pointers print as "(null)". */
void printk(const char *format, ...)
{
    va_list Args;
    size_t  I;
    char    FormatChar;

    if (format == NULL)
    {
        return;
    }
    va_start(Args, format);
    I = 0;
    while (format[I] != '\0')
    {
        if (format[I] == '%' && format[I + 1] != '\0')
        {
            I++;
            FormatChar = format[I];
            if (FormatChar == 's')
            {
                const char *s = va_arg(Args, const char *);
                vga_putstr(s != NULL ? s : "(null)");
            }
            else if (FormatChar == 'c')
            {
                char ch = (char)va_arg(Args, int);
                vga_putchar(ch);
            }
            else if (FormatChar == 'd' || FormatChar == 'i')
            {
                int32_t num = va_arg(Args, int32_t);
                printk_putnum((uint32_t)num, 10, 1, 0);
            }
            else if (FormatChar == 'u')
            {
                uint32_t num = va_arg(Args, uint32_t);
                printk_putnum(num, 10, 0, 0);
            }
            else if (FormatChar == 'x')
            {
                uint32_t num = va_arg(Args, uint32_t);
                printk_putnum(num, 16, 0, 0); // Lowercase hex
            }
            else if (FormatChar == 'X')
            {
                uint32_t num = va_arg(Args, uint32_t);
                printk_putnum(num, 16, 0, 1); // Uppercase hex
            }
            else if (FormatChar == 'p')
            {
                uint32_t ptr = (uint32_t)va_arg(Args, void *);
                vga_putstr("0x");
                printk_putnum(ptr, 16, 0, 0); // Pointer as lowercase hex with 0x prefix
            }
            else if (FormatChar == '%')
            {
                vga_putchar('%'); // Escaped percent literal
            }
            else
            {
                vga_putchar('%'); // Unknown specifier — print verbatim
                vga_putchar(FormatChar);
            }
        }
        else
        {
            vga_putchar(format[I]);
        }
        I++;
    }
    va_end(Args);
}

/* Print the ASCII art "42" logo in light cyan. */
static void display_42_banner(void)
{
    vtty_set_color(vga_make_color(VGA_COLOR_LIGHT_CYAN, VGA_COLOR_BLACK));
    vtty_putstr("\n");
    vtty_putstr("        ##   #####  \n");
    vtty_putstr("        ##  ##   ## \n");
    vtty_putstr("        ## ##     ##\n");
    vtty_putstr("   ##   ##       ## \n");
    vtty_putstr("   ##   ##      ##  \n");
    vtty_putstr("   ##   ##     ##   \n");
    vtty_putstr("   #######    ##    \n");
    vtty_putstr("        ##   ##     \n");
    vtty_putstr("        ##  ####### \n");
    vtty_putstr("\n");
}

/* Entry point called from boot.asm after the GDT and stack are set up.
   Initialises all hardware subsystems in dependency order, prints the
   startup banner, enables interrupts, then idles in a loop waiting for
   keyboard and mouse events to be processed by the interrupt handlers. */
void kernel_main(void)
{
    vga_init();    // VGA must come first so panic screens work

    pic_init();    // Remap IRQ vectors and mask all interrupts
    idt_init();    // Register all 256 interrupt/exception handlers

    keyboard_init(); // Unmask IRQ1
    mouse_init();    // Unmask IRQ2 and IRQ12

    vtty_init();   // Initialise 4 virtual terminals (depends on VGA being ready)

    vtty_set_color(vga_make_color(VGA_COLOR_LIGHT_GREEN, VGA_COLOR_BLACK));
    vtty_putstr("===========================================\n");
    vtty_putstr("  ");
    vtty_putstr(KERNEL_NAME);
    vtty_putstr(" v");
    vtty_putstr(KERNEL_VERSION);
    vtty_putstr(" - ");
    vtty_putstr(KERNEL_AUTHOR);
    vtty_putstr("\n");
    vtty_putstr("===========================================\n");

    display_42_banner();

    __asm__ volatile ("sti"); // Enable interrupts — keyboard/mouse handlers can now fire

    vtty_set_color(vga_make_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK));

    while (1) // Idle: the CPU sleeps between interrupts, consuming minimal power
    {
        __asm__ volatile ("hlt");
    }
}
