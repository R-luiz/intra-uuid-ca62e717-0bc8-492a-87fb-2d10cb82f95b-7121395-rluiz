#include "../include/keyboard.h"
#include "../include/pic.h"

/* Read one byte from an x86 I/O port and return it. */
static inline uint8_t inb(uint16_t port)
{
    uint8_t Value;
    __asm__ volatile ("inb %1, %0" : "=a"(Value) : "Nd"(port));
    return (Value);
}

/* PS/2 Set 1 scancode-to-ASCII table (unshifted).
   Index = scancode byte; value = ASCII character, 0 for non-printable keys. */
static const char g_scancode_to_ascii[128] = {
    0,    27,  '1',  '2',  '3',  '4',  '5',  '6',
    '7',  '8',  '9',  '0',  '-',  '=',  '\b', '\t',
    'q',  'w',  'e',  'r',  't',  'y',  'u',  'i',
    'o',  'p',  '[',  ']',  '\n', 0,    'a',  's',
    'd',  'f',  'g',  'h',  'j',  'k',  'l',  ';',
    '\'', '`',  0,    '\\', 'z',  'x',  'c',  'v',
    'b',  'n',  'm',  ',',  '.',  '/',  0,    '*',
    0,    ' ',  0,    0,    0,    0,    0,    0,
    0,    0,    0,    0,    0,    0,    0,    '7',
    '8',  '9',  '-',  '4',  '5',  '6',  '+',  '1',
    '2',  '3',  '0',  '.',  0,    0,    0,    0,
    0,    0,    0,    0,    0,    0,    0,    0
};

/* Same table with shift held: uppercase letters and shifted symbols. */
static const char g_scancode_to_ascii_shift[128] = {
    0,    27,  '!',  '@',  '#',  '$',  '%',  '^',
    '&',  '*',  '(',  ')',  '_',  '+',  '\b', '\t',
    'Q',  'W',  'E',  'R',  'T',  'Y',  'U',  'I',
    'O',  'P',  '{',  '}',  '\n', 0,    'A',  'S',
    'D',  'F',  'G',  'H',  'J',  'K',  'L',  ':',
    '"',  '~',  0,    '|',  'Z',  'X',  'C',  'V',
    'B',  'N',  'M',  '<',  '>',  '?',  0,    '*',
    0,    ' ',  0,    0,    0,    0,    0,    0,
    0,    0,    0,    0,    0,    0,    0,    '7',
    '8',  '9',  '-',  '4',  '5',  '6',  '+',  '1',
    '2',  '3',  '0',  '.',  0,    0,    0,    0,
    0,    0,    0,    0,    0,    0,    0,    0
};

static t_keyboard_state g_KbState;                       /* Current modifier key state */
static t_key_event      g_KeyBuffer[KEYBOARD_BUFFER_SIZE]; /* Circular event queue */
static size_t           g_BufferRead;                    /* Next-to-read index */
static size_t           g_BufferWrite;                   /* Next-to-write index */
static size_t           g_BufferCount;                   /* Events waiting in queue */
static uint8_t          g_LastScancode;                  /* Previous scancode for debounce */
static uint32_t         g_DebounceCounter;               /* Consecutive identical key count */

/* Initialise the keyboard driver: clear all state, zero the event buffer,
   then unmask IRQ1 on the PIC so keyboard interrupts can fire. */
void keyboard_init(void)
{
    size_t I;

    g_KbState.ShiftPressed = FALSE;
    g_KbState.CtrlPressed = FALSE;
    g_KbState.AltPressed = FALSE;
    g_KbState.CapsLock = FALSE;

    g_BufferRead = 0;
    g_BufferWrite = 0;
    g_BufferCount = 0;
    g_LastScancode = 0;
    g_DebounceCounter = 0;

    I = 0;
    while (I < KEYBOARD_BUFFER_SIZE)
    {
        g_KeyBuffer[I].Scancode = 0;
        g_KeyBuffer[I].Ascii = 0;
        g_KeyBuffer[I].IsPressed = FALSE;
        I++;
    }

    pic_clear_mask(1); // IRQ1 = PS/2 keyboard
}

/* Look up the ASCII character for a scancode, accounting for Shift and Caps Lock.
   Shift XOR CapsLock determines whether to use the uppercase table.
   Returns 0 for scancodes that have no ASCII equivalent (function keys, modifiers). */
static char scancode_to_ascii(uint8_t Scancode)
{
    char    Ch;
    bool_t  IsUppercase;

    if (Scancode >= 128) // Release codes (≥ 0x80) — no ASCII
    {
        return (0);
    }

    // XOR: shift alone → uppercase, caps alone → uppercase, both → lowercase (toggle)
    IsUppercase = (bool_t)(g_KbState.ShiftPressed ^ g_KbState.CapsLock);

    if (IsUppercase)
    {
        Ch = g_scancode_to_ascii_shift[Scancode];
    }
    else
    {
        Ch = g_scancode_to_ascii[Scancode];
    }

    return (Ch);
}

/* Track the state of modifier keys (Shift, Ctrl, Alt, Caps Lock) based on
   press and release events.  Caps Lock toggles on each key press. */
static void update_keyboard_state(uint8_t Scancode, bool_t IsPressed)
{
    if (Scancode == KEY_LSHIFT || Scancode == KEY_RSHIFT)
    {
        g_KbState.ShiftPressed = IsPressed;
    }
    else if (Scancode == KEY_CTRL)
    {
        g_KbState.CtrlPressed = IsPressed;
    }
    else if (Scancode == KEY_ALT)
    {
        g_KbState.AltPressed = IsPressed;
    }
    else if (Scancode == KEY_CAPS && IsPressed)
    {
        g_KbState.CapsLock = (bool_t)(!g_KbState.CapsLock); // Toggle on press only
    }
}

/* Add a key event to the circular buffer.
   Silently drops the event if the buffer is full — oldest events are kept. */
static void buffer_add_key(t_key_event Event)
{
    if (g_BufferCount >= KEYBOARD_BUFFER_SIZE)
    {
        return; // Buffer full — discard this event
    }

    g_KeyBuffer[g_BufferWrite] = Event;
    g_BufferWrite = (g_BufferWrite + 1) % KEYBOARD_BUFFER_SIZE;
    g_BufferCount++;
}

/* IRQ1 handler: reads one scancode from port 0x60, determines if it is a
   press or release, updates modifier state, applies a 5-event debounce filter
   for held keys, then enqueues the event and sends EOI to the PIC. */
void keyboard_handler(void)
{
    uint8_t         Scancode;
    bool_t          IsPressed;
    t_key_event     Event;
    bool_t          IsDuplicate;

    Scancode = inb(KEYBOARD_DATA_PORT); // Port 0x60 = keyboard data register
    // Bit 7 set means key release; clear = key press
    IsPressed = (bool_t)((Scancode & KEY_RELEASED_OFFSET) == 0);

    if (!IsPressed)
    {
        // Strip the release bit to get the base scancode
        Scancode = (uint8_t)(Scancode & ~KEY_RELEASED_OFFSET);
        g_LastScancode = 0;       // Reset debounce on any release
        g_DebounceCounter = 0;
    }

    update_keyboard_state(Scancode, IsPressed);

    // Ignore the first 5 repeats of a held key to avoid flooding the buffer
    IsDuplicate = (bool_t)(IsPressed && Scancode == g_LastScancode &&
                            g_DebounceCounter < 5);

    if (IsDuplicate)
    {
        g_DebounceCounter++;
        pic_send_eoi(1);
        return;
    }

    Event.Scancode = Scancode;
    Event.Ascii = scancode_to_ascii(Scancode);
    Event.IsPressed = IsPressed;

    if (IsPressed)
    {
        buffer_add_key(Event);
        g_LastScancode = Scancode;
        g_DebounceCounter = 0;
    }

    pic_send_eoi(1); // IRQ1 — always acknowledge after reading
}

/* Return TRUE if there is at least one unread event in the buffer. */
bool_t keyboard_has_key(void)
{
    return ((bool_t)(g_BufferCount > 0));
}

/* Dequeue and return the oldest event in the buffer.
   Returns a zeroed event if the buffer is empty. */
t_key_event keyboard_get_key(void)
{
    t_key_event Event;

    if (g_BufferCount == 0)
    {
        Event.Scancode = 0;
        Event.Ascii = 0;
        Event.IsPressed = FALSE;
        return (Event);
    }

    Event = g_KeyBuffer[g_BufferRead];
    g_BufferRead = (g_BufferRead + 1) % KEYBOARD_BUFFER_SIZE;
    g_BufferCount--;

    return (Event);
}

/* Block until a key with a printable ASCII value is pressed, then return it.
   Uses the HLT instruction so the CPU is idle rather than busy-waiting. */
char keyboard_getchar(void)
{
    t_key_event Event;

    while (1)
    {
        while (!keyboard_has_key())
        {
            __asm__ volatile ("hlt"); // Sleep until the next interrupt wakes us
        }

        Event = keyboard_get_key();

        if (Event.Ascii != 0) // Skip non-printable events (modifiers, function keys)
        {
            return (Event.Ascii);
        }
    }
}

/* Return the current state of the Alt key (TRUE = held down). */
bool_t keyboard_alt_pressed(void)
{
    return (g_KbState.AltPressed);
}
