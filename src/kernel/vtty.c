#include "../include/vtty.h"
#include "../lib/string.h"

/* Four independent virtual terminals, each with a 200-line scrollback buffer. */
static t_vtty           g_Terminals[VTTY_COUNT];

/* Index of the terminal currently shown on screen (0-3). */
static uint8_t          g_CurrentTerminal;

/* Direct pointer to VGA text memory at 0xB8000; volatile prevents the
   compiler from caching writes since the GPU reads this memory too. */
static volatile uint16_t *g_VgaBuffer = (volatile uint16_t *)VGA_MEMORY_ADDRESS;

/* Pack a character and colour into the 16-bit format the VGA buffer expects. */
static inline uint16_t vga_entry(char c, uint8_t color)
{
    return ((uint16_t)c | ((uint16_t)color << 8));
}

/* Convert 2D terminal buffer coordinates to a linear index. */
static inline size_t buffer_index(size_t x, size_t y)
{
    return (y * VGA_WIDTH + x);
}

/* Copy the visible portion of the current terminal's buffer into VGA memory
   and move the hardware cursor to the right spot.
   When the user has scrolled back, the cursor is hidden by placing it
   off-screen so it does not appear on old content. */
static void vtty_refresh_display(void)
{
    t_vtty  *Term;
    size_t  DisplayStart;
    size_t  SrcIdx;
    size_t  DstIdx;
    size_t  I;

    Term = &g_Terminals[g_CurrentTerminal];

    // Find which buffer row should appear at the top of the visible area
    if (Term->CursorRow < VGA_HEIGHT)
    {
        DisplayStart = 0;
    }
    else
    {
        DisplayStart = Term->CursorRow - VGA_HEIGHT + 1;
    }

    // Apply user scroll: pull DisplayStart back by ScrollOffset rows
    if (DisplayStart >= Term->ScrollOffset)
    {
        DisplayStart = DisplayStart - Term->ScrollOffset;
    }
    else
    {
        DisplayStart = 0;
    }

    // Copy VGA_HEIGHT rows from the terminal buffer into VGA memory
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
        // No scrollback active — show cursor at its real position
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
        // User is viewing history — hide cursor so it does not overlap old text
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

/* Return the index of the currently displayed terminal. */
uint8_t vtty_get_current(void)
{
    return (g_CurrentTerminal);
}

/* Scroll the terminal buffer up by one line when the cursor hits the bottom
   of the 200-line scrollback region.  Every line is moved one row earlier,
   the last line is cleared, and the cursor row is kept at the last valid line. */
static void vtty_scroll_content(void)
{
    size_t      I;
    uint16_t    Blank;
    size_t      LastRowStart;
    t_vtty      *Term;

    Term = &g_Terminals[g_CurrentTerminal];

    if (Term->CursorRow < VTTY_SCROLLBACK_LINES - 1)
    {
        return; // Still room — no need to scroll yet
    }

    Blank = vga_entry(' ', Term->Color);

    // Shift every line one row up in the buffer
    I = 0;
    while (I < (VTTY_SCROLLBACK_LINES - 1) * VGA_WIDTH)
    {
        Term->Buffer[I] = Term->Buffer[I + VGA_WIDTH];
        I++;
    }

    // Clear the new blank last row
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
   Cancels any user scrollback so new output is always visible.
   Handles \n, \r, \t, \b; wraps lines and scrolls when needed. */
void vtty_putchar(char c)
{
    t_vtty  *Term;
    size_t  Index;

    Term = &g_Terminals[g_CurrentTerminal];

    Term->ScrollOffset = 0; // New output snaps the view back to the bottom

    if (c == '\n')
    {
        Term->CursorCol = 0;
        Term->CursorRow++;
        if (Term->CursorRow > Term->TotalLines)
        {
            Term->TotalLines = Term->CursorRow; // Track the highest row ever written
        }
    }
    else if (c == '\r')
    {
        Term->CursorCol = 0;
    }
    else if (c == '\t')
    {
        Term->CursorCol = (Term->CursorCol + 4U) & ~3U; // Align to 4-column boundary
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

    if (Term->CursorCol >= VGA_WIDTH) // Wrap at end of line
    {
        Term->CursorCol = 0;
        Term->CursorRow++;
        if (Term->CursorRow > Term->TotalLines)
        {
            Term->TotalLines = Term->CursorRow;
        }
    }

    if (Term->CursorRow >= VTTY_SCROLLBACK_LINES) // Scroll when buffer is full
    {
        vtty_scroll_content();
    }

    vtty_refresh_display();
}

/* Write every character of a null-terminated string to the active terminal. */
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

/* Set the text colour for all subsequent writes to the active terminal. */
void vtty_set_color(uint8_t color)
{
    g_Terminals[g_CurrentTerminal].Color = color;
}

/* Erase all content from the active terminal and reset its cursor and scroll state. */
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

/* Scroll the view backward by 'lines' rows so the user can read older output.
   Clamped to not scroll past the oldest content. */
void vtty_scroll_up(size_t lines)
{
    t_vtty  *Term;
    size_t  MaxOffset;

    Term = &g_Terminals[g_CurrentTerminal];

    // Maximum we can scroll back is (total rows written) - (visible rows)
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
        Term->ScrollOffset = MaxOffset; // Clamp at oldest visible row
    }

    vtty_refresh_display();
}

/* Scroll the view forward by 'lines' rows back toward the most recent output.
   Clamped so the offset does not go below zero. */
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
        Term->ScrollOffset = 0; // Clamp at bottom (live view)
    }

    vtty_refresh_display();
}
