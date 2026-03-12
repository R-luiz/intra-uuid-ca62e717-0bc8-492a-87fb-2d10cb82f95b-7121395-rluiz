#include "../include/vtty.h"
#include "../lib/string.h"

static t_vtty           g_Terminals[VTTY_COUNT];
static uint8_t          g_CurrentTerminal;

/* Direct pointer to VGA text memory at 0xB8000; volatile prevents the
   compiler from caching writes since the GPU reads this memory too. */
static volatile uint16_t *g_VgaBuffer = (volatile uint16_t *)VGA_MEMORY_ADDRESS;

static inline uint16_t vga_entry(char c, uint8_t color)
{
    return ((uint16_t)c | ((uint16_t)color << 8));
}

static inline size_t buffer_index(size_t x, size_t y)
{
    return (y * VGA_WIDTH + x);
}

/* Copy the visible portion of the active terminal's buffer into VGA memory
   and position the hardware cursor accordingly.
   When the user has scrolled back into history, the cursor is hidden
   by placing it off-screen. */
static void vtty_refresh_display(void)
{
    t_vtty  *Term;
    size_t  DisplayStart;
    size_t  SrcIdx;
    size_t  DstIdx;
    size_t  I;

    Term = &g_Terminals[g_CurrentTerminal];

    if (Term->CursorRow < VGA_HEIGHT)
    {
        DisplayStart = 0;
    }
    else
    {
        DisplayStart = Term->CursorRow - VGA_HEIGHT + 1;
    }

    if (DisplayStart >= Term->ScrollOffset)
    {
        DisplayStart = DisplayStart - Term->ScrollOffset;
    }
    else
    {
        DisplayStart = 0;
    }

    DstIdx = 0;
    I = 0;
    while (I < VGA_HEIGHT)
    {
        SrcIdx = buffer_index(0, DisplayStart + I);
        k_memcpy((void *)&g_VgaBuffer[DstIdx], &Term->Buffer[SrcIdx],
                 VGA_WIDTH * sizeof(uint16_t));
        DstIdx += VGA_WIDTH;
        I++;
    }

    if (Term->ScrollOffset == 0)
    {
        size_t VisibleRow;
        if (Term->CursorRow >= DisplayStart)
        {
            VisibleRow = Term->CursorRow - DisplayStart;
        }
        else
        {
            VisibleRow = 0;
        }
        vga_set_cursor(Term->CursorCol, VisibleRow);
    }
    else
    {
        vga_set_cursor(VGA_WIDTH, VGA_HEIGHT);
    }
}

/* Reset all four terminals to a blank white-on-black state and show terminal 0. */
void vtty_init(void)
{
    uint8_t     I;
    size_t      J;
    uint16_t    Blank;

    g_CurrentTerminal = 0;

    Blank = vga_entry(' ', vga_make_color(VGA_COLOR_WHITE, VGA_COLOR_BLACK));

    I = 0;
    while (I < VTTY_COUNT)
    {
        g_Terminals[I].CursorRow = 0;
        g_Terminals[I].CursorCol = 0;
        g_Terminals[I].ScrollOffset = 0;
        g_Terminals[I].TotalLines = 0;
        g_Terminals[I].Color = vga_make_color(VGA_COLOR_WHITE, VGA_COLOR_BLACK);

        J = 0;
        while (J < VTTY_BUFFER_SIZE)
        {
            g_Terminals[I].Buffer[J] = Blank;
            J++;
        }

        I++;
    }

    vtty_refresh_display();
}

/* Make 'terminal' the active terminal and redraw the screen.
   Does nothing if the index is out of range or already active. */
void vtty_switch(uint8_t terminal)
{
    if (terminal >= VTTY_COUNT || terminal == g_CurrentTerminal)
    {
        return;
    }

    g_CurrentTerminal = terminal;
    vtty_refresh_display();
}

uint8_t vtty_get_current(void)
{
    return (g_CurrentTerminal);
}

/* Shift the entire terminal buffer up by one line when the cursor reaches
   the bottom of the 200-line scrollback region. The last line is cleared
   and the cursor stays at the final row. */
static void vtty_scroll_content(void)
{
    size_t      I;
    uint16_t    Blank;
    size_t      LastRowStart;
    t_vtty      *Term;

    Term = &g_Terminals[g_CurrentTerminal];

    if (Term->CursorRow < VTTY_SCROLLBACK_LINES - 1)
    {
        return;
    }

    Blank = vga_entry(' ', Term->Color);

    I = 0;
    while (I < (VTTY_SCROLLBACK_LINES - 1) * VGA_WIDTH)
    {
        Term->Buffer[I] = Term->Buffer[I + VGA_WIDTH];
        I++;
    }

    LastRowStart = (VTTY_SCROLLBACK_LINES - 1) * VGA_WIDTH;
    I = 0;
    while (I < VGA_WIDTH)
    {
        Term->Buffer[LastRowStart + I] = Blank;
        I++;
    }

    Term->CursorRow = VTTY_SCROLLBACK_LINES - 1;
}

/* Write one character to the active terminal at the current cursor position.
   Any pending scrollback is cancelled so new output is always visible.
   Handles \n, \r, \t (4-column aligned), \b; wraps lines and scrolls as needed. */
void vtty_putchar(char c)
{
    t_vtty  *Term;
    size_t  Index;

    Term = &g_Terminals[g_CurrentTerminal];

    Term->ScrollOffset = 0;

    if (c == '\n')
    {
        Term->CursorCol = 0;
        Term->CursorRow++;
        if (Term->CursorRow > Term->TotalLines)
        {
            Term->TotalLines = Term->CursorRow;
        }
    }
    else if (c == '\r')
    {
        Term->CursorCol = 0;
    }
    else if (c == '\t')
    {
        Term->CursorCol = (Term->CursorCol + 4U) & ~3U;
    }
    else if (c == '\b')
    {
        if (Term->CursorCol > 0)
        {
            Term->CursorCol--;
            Index = buffer_index(Term->CursorCol, Term->CursorRow);
            Term->Buffer[Index] = vga_entry(' ', Term->Color);
        }
    }
    else
    {
        Index = buffer_index(Term->CursorCol, Term->CursorRow);
        Term->Buffer[Index] = vga_entry(c, Term->Color);
        Term->CursorCol++;
    }

    if (Term->CursorCol >= VGA_WIDTH)
    {
        Term->CursorCol = 0;
        Term->CursorRow++;
        if (Term->CursorRow > Term->TotalLines)
        {
            Term->TotalLines = Term->CursorRow;
        }
    }

    if (Term->CursorRow >= VTTY_SCROLLBACK_LINES)
    {
        vtty_scroll_content();
    }

    vtty_refresh_display();
}

void vtty_putstr(const char *str)
{
    size_t I;

    if (str == NULL)
    {
        return;
    }

    I = 0;
    while (str[I] != '\0')
    {
        vtty_putchar(str[I]);
        I++;
    }
}

void vtty_set_color(uint8_t color)
{
    g_Terminals[g_CurrentTerminal].Color = color;
}

/* Erase all content from the active terminal and reset cursor and scroll state. */
void vtty_clear(void)
{
    size_t      I;
    uint16_t    Blank;
    t_vtty      *Term;

    Term = &g_Terminals[g_CurrentTerminal];
    Blank = vga_entry(' ', Term->Color);

    I = 0;
    while (I < VTTY_BUFFER_SIZE)
    {
        Term->Buffer[I] = Blank;
        I++;
    }

    Term->CursorRow = 0;
    Term->CursorCol = 0;
    Term->ScrollOffset = 0;
    Term->TotalLines = 0;

    vtty_refresh_display();
}

/* Scroll the view backward by 'lines' rows into history.
   Clamped so it cannot go past the oldest written line. */
void vtty_scroll_up(size_t lines)
{
    t_vtty  *Term;
    size_t  MaxOffset;

    Term = &g_Terminals[g_CurrentTerminal];

    if (Term->CursorRow >= VGA_HEIGHT)
    {
        MaxOffset = Term->CursorRow - VGA_HEIGHT + 1;
    }
    else
    {
        MaxOffset = 0;
    }

    Term->ScrollOffset += lines;
    if (Term->ScrollOffset > MaxOffset)
    {
        Term->ScrollOffset = MaxOffset;
    }

    vtty_refresh_display();
}

/* Scroll the view forward by 'lines' rows back toward live output.
   Clamped so the offset cannot go below zero. */
void vtty_scroll_down(size_t lines)
{
    t_vtty  *Term;

    Term = &g_Terminals[g_CurrentTerminal];

    if (Term->ScrollOffset >= lines)
    {
        Term->ScrollOffset -= lines;
    }
    else
    {
        Term->ScrollOffset = 0;
    }

    vtty_refresh_display();
}
