#ifndef VTTY_H
#define VTTY_H

#include "types.h"
#include "../drivers/vga.h"

#define VTTY_COUNT              4
#define VTTY_SCROLLBACK_LINES   200
#define VTTY_BUFFER_SIZE        (VGA_WIDTH * VTTY_SCROLLBACK_LINES)
#define VTTY_VISIBLE_SIZE       (VGA_WIDTH * VGA_HEIGHT)

typedef struct s_vtty
{
    uint16_t    Buffer[VTTY_BUFFER_SIZE];
    size_t      CursorRow;
    size_t      CursorCol;
    size_t      ScrollOffset;
    size_t      TotalLines;
    uint8_t     Color;
}   t_vtty;

void    vtty_init(void);
void    vtty_switch(uint8_t terminal);
uint8_t vtty_get_current(void);
void    vtty_putchar(char c);
void    vtty_putstr(const char *str);
void    vtty_set_color(uint8_t color);
void    vtty_clear(void);
void    vtty_scroll_up(size_t lines);
void    vtty_scroll_down(size_t lines);

#endif
