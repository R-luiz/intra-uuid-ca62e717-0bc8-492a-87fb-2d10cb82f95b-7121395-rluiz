#include "vga.h"
#include "../lib/string.h"

/* Single global state for the VGA text-mode terminal (80×25 cells). */
static t_vga_terminal g_Terminal;

/* Write one byte to an x86 I/O port — the only way to talk to VGA registers. */
static inline void outb(uint16_t port, uint8_t value)
{
    __asm__ volatile ("outb %0, %1" : : "a"(value), "Nd"(port));
}

/* Read one byte from an x86 I/O port and return it. */
static inline uint8_t inb(uint16_t port)
{
    uint8_t Value;

    __asm__ volatile ("inb %1, %0" : "=a"(Value) : "Nd"(port));
    return (Value);
}

/* Pack a character and its colour attribute into the 16-bit value the VGA
   buffer expects: low byte = ASCII code, high byte = colour. */
static inline uint16_t vga_entry(char c, uint8_t color)
{
    return ((uint16_t)c | ((uint16_t)color << 8));
}

/* Convert 2D screen coordinates to a linear index into the VGA buffer. */
static inline size_t vga_index(size_t x, size_t y)
{
    return (y * VGA_WIDTH + x);
}

/* Initialise the VGA driver: point the buffer at 0xB8000, clear the screen,
   and enable the hardware cursor on scan lines 14-15 (standard underline). */
void vga_init(void)
{
    g_Terminal.CursorRow = 0;
    g_Terminal.CursorCol = 0;
    g_Terminal.CurrentColor = vga_make_color(VGA_COLOR_WHITE, VGA_COLOR_BLACK);
    g_Terminal.Buffer = (volatile uint16_t *)VGA_MEMORY_ADDRESS; // 0xB8000 = VGA text buffer
    vga_clear();
    vga_enable_cursor(14, 15); // Scan lines 14-15 give a thin underline cursor
}

/* Combine foreground and background colours into one attribute byte.
   The low nibble holds the foreground colour, the high nibble the background. */
uint8_t vga_make_color(t_vga_color fg, t_vga_color bg)
{
    return ((uint8_t)(fg | (bg << 4)));
}

/* Set the colour used for all subsequent character writes. */
void vga_set_color(uint8_t color)
{
    g_Terminal.CurrentColor = color;
}

/* Fill every cell with a space in the current colour and move the cursor home. */
void vga_clear(void)
{
    size_t      I;
    uint16_t    Blank;

    Blank = vga_entry(' ', g_Terminal.CurrentColor);
    I = 0;
    while (I < VGA_SIZE)
    {
        g_Terminal.Buffer[I] = Blank;
        I++;
    }
    g_Terminal.CursorRow = 0;
    g_Terminal.CursorCol = 0;
    vga_update_cursor();
}

/* Shift every line up by one row and blank the bottom line.
   Called when the cursor would move past the last visible row. */
void vga_scroll(void)
{
    size_t      I;
    uint16_t    Blank;
    size_t      LastRowStart;

    I = 0;
    while (I < (VGA_HEIGHT - 1) * VGA_WIDTH)
    {
        g_Terminal.Buffer[I] = g_Terminal.Buffer[I + VGA_WIDTH];
        I++;
    }

    Blank = vga_entry(' ', g_Terminal.CurrentColor);
    LastRowStart = (VGA_HEIGHT - 1) * VGA_WIDTH;
    I = 0;
    while (I < VGA_WIDTH)
    {
        g_Terminal.Buffer[LastRowStart + I] = Blank;
        I++;
    }
}

/* Write character 'c' with the given colour at exact coordinates (x, y).
   Out-of-bounds positions are silently ignored. */
void vga_putchar_at(char c, uint8_t color, size_t x, size_t y)
{
    size_t Index;

    if (x >= VGA_WIDTH || y >= VGA_HEIGHT)
    {
        return;
    }
    Index = vga_index(x, y);
    g_Terminal.Buffer[Index] = vga_entry(c, color);
}

/* Write one character at the current cursor position, advancing the cursor.
   Handles control characters: \n (newline), \r (carriage return),
   \t (tab, aligned to 4-column boundaries), \b (backspace).
   Scrolls the screen automatically when the last row is exceeded. */
void vga_putchar(char c)
{
    if (c == '\n')
    {
        g_Terminal.CursorCol = 0;
        g_Terminal.CursorRow++;
    }
    else if (c == '\r')
    {
        g_Terminal.CursorCol = 0;
    }
    else if (c == '\t')
    {
        // Round column up to the next multiple of 4
        g_Terminal.CursorCol = (g_Terminal.CursorCol + 4U) & ~3U;
    }
    else if (c == '\b')
    {
        if (g_Terminal.CursorCol > 0)
        {
            g_Terminal.CursorCol--;
            vga_putchar_at(' ', g_Terminal.CurrentColor,
                g_Terminal.CursorCol, g_Terminal.CursorRow);
        }
    }
    else
    {
        vga_putchar_at(c, g_Terminal.CurrentColor,
            g_Terminal.CursorCol, g_Terminal.CursorRow);
        g_Terminal.CursorCol++;
    }

    if (g_Terminal.CursorCol >= VGA_WIDTH) // Wrap at end of line
    {
        g_Terminal.CursorCol = 0;
        g_Terminal.CursorRow++;
    }

    if (g_Terminal.CursorRow >= VGA_HEIGHT) // Scroll when past bottom
    {
        vga_scroll();
        g_Terminal.CursorRow = VGA_HEIGHT - 1;
    }
    vga_update_cursor();
}

/* Write every character of a null-terminated string to the screen. */
void vga_putstr(const char *str)
{
    size_t I;

    if (str == NULL)
    {
        return;
    }
    I = 0;
    while (str[I] != '\0')
    {
        vga_putchar(str[I]);
        I++;
    }
}

/* VGA CRT controller registers are accessed via an index/data pair.
   Write the register index to 0x3D4, then read or write data via 0x3D5. */
#define VGA_CTRL_REGISTER   0x3D4
#define VGA_DATA_REGISTER   0x3D5

/* Enable and configure the hardware cursor.
   'cursor_start' and 'cursor_end' are scan line numbers within a character cell
   (0-15 for a standard 16-pixel-tall cell). Scan lines 14-15 give an underline. */
void vga_enable_cursor(uint8_t cursor_start, uint8_t cursor_end)
{
    outb(VGA_CTRL_REGISTER, 0x0A); // Select cursor start register
    // Preserve reserved bits 6-7, set start scan line
    outb(VGA_DATA_REGISTER, (inb(VGA_DATA_REGISTER) & 0xC0) | cursor_start);
    outb(VGA_CTRL_REGISTER, 0x0B); // Select cursor end register
    // Preserve reserved bits 5-7, set end scan line
    outb(VGA_DATA_REGISTER, (inb(VGA_DATA_REGISTER) & 0xE0) | cursor_end);
}

/* Hide the hardware cursor by setting bit 5 of the cursor start register,
   which is the "cursor disabled" flag. */
void vga_disable_cursor(void)
{
    outb(VGA_CTRL_REGISTER, 0x0A);
    outb(VGA_DATA_REGISTER, 0x20); // Bit 5 = cursor disabled
}

/* Sync the VGA hardware cursor position to the current software cursor state.
   The cursor position is a 16-bit linear cell index, written as two bytes to
   VGA registers 0x0E (high byte) and 0x0F (low byte). */
void vga_update_cursor(void)
{
    uint16_t Position;

    Position = (uint16_t)(g_Terminal.CursorRow * VGA_WIDTH + g_Terminal.CursorCol);
    outb(VGA_CTRL_REGISTER, 0x0F); // Select cursor location low register
    outb(VGA_DATA_REGISTER, (uint8_t)(Position & 0xFF));
    outb(VGA_CTRL_REGISTER, 0x0E); // Select cursor location high register
    outb(VGA_DATA_REGISTER, (uint8_t)((Position >> 8) & 0xFF));
}

/* Move the cursor to (x, y), clamping to valid screen bounds.
   Both the software state and the hardware cursor register are updated. */
void vga_set_cursor(size_t x, size_t y)
{
    if (x >= VGA_WIDTH)
    {
        x = VGA_WIDTH - 1;
    }
    if (y >= VGA_HEIGHT)
    {
        y = VGA_HEIGHT - 1;
    }
    g_Terminal.CursorCol = x;
    g_Terminal.CursorRow = y;
    vga_update_cursor();
}
