#include "../include/mouse.h"
#include "../include/pic.h"

static inline void outb(uint16_t port, uint8_t value)
{
    __asm__ volatile ("outb %0, %1" : : "a"(value), "Nd"(port));
}

static inline uint8_t inb(uint16_t port)
{
    uint8_t Value;
    __asm__ volatile ("inb %1, %0" : "=a"(Value) : "Nd"(port));
    return (Value);
}

#define MOUSE_BUFFER_SIZE   64

static t_mouse_event    g_MouseBuffer[MOUSE_BUFFER_SIZE];
static size_t           g_MouseReadIdx;
static size_t           g_MouseWriteIdx;

static uint8_t          g_MouseCycle;
static uint8_t          g_MousePacket[4];
static bool_t           g_MouseHasWheel;

/* Spin-wait until the keyboard controller's input buffer is empty and ready
   to accept a new command. Aborts after 100 000 iterations to avoid hanging. */
static void mouse_wait_write(void)
{
    uint32_t Timeout;

    Timeout = 100000;
    while (Timeout > 0)
    {
        if ((inb(MOUSE_STATUS_PORT) & 0x02) == 0)
        {
            return;
        }
        Timeout--;
    }
}

/* Spin-wait until the keyboard controller's output buffer has data ready.
   Aborts after 100 000 iterations if nothing arrives. */
static void mouse_wait_read(void)
{
    uint32_t Timeout;

    Timeout = 100000;
    while (Timeout > 0)
    {
        if ((inb(MOUSE_STATUS_PORT) & 0x01) != 0)
        {
            return;
        }
        Timeout--;
    }
}

static void mouse_write(uint8_t Data)
{
    mouse_wait_write();
    outb(MOUSE_COMMAND_PORT, MOUSE_CMD_WRITE_MOUSE);
    mouse_wait_write();
    outb(MOUSE_DATA_PORT, Data);
}

static uint8_t mouse_read(void)
{
    mouse_wait_read();
    return (inb(MOUSE_DATA_PORT));
}

/* Attempt to enable IntelliMouse scroll wheel support via the magic sample-rate
   sequence 200→100→80. Returns TRUE if the mouse reports device ID 3,
   indicating it will send 4-byte packets with a wheel delta in the fourth byte. */
static bool_t mouse_enable_wheel(void)
{
    uint8_t DeviceId;

    mouse_write(MOUSE_SET_SAMPLE_RATE);
    mouse_read();
    mouse_write(200);
    mouse_read();

    mouse_write(MOUSE_SET_SAMPLE_RATE);
    mouse_read();
    mouse_write(100);
    mouse_read();

    mouse_write(MOUSE_SET_SAMPLE_RATE);
    mouse_read();
    mouse_write(80);
    mouse_read();

    mouse_write(MOUSE_GET_DEVICE_ID);
    mouse_read();
    DeviceId = mouse_read();

    return (DeviceId == 3);
}

/* Initialise the PS/2 mouse: enable the auxiliary port, configure the
   keyboard controller's Compaq status byte to allow mouse IRQs, probe for
   scroll wheel support, enable packet streaming, then unmask IRQ12. */
void mouse_init(void)
{
    uint8_t Status;

    g_MouseReadIdx = 0;
    g_MouseWriteIdx = 0;
    g_MouseCycle = 0;
    g_MouseHasWheel = FALSE;

    mouse_wait_write();
    outb(MOUSE_COMMAND_PORT, MOUSE_CMD_ENABLE_AUX);

    mouse_wait_write();
    outb(MOUSE_COMMAND_PORT, MOUSE_CMD_GET_COMPAQ);
    mouse_wait_read();
    Status = inb(MOUSE_DATA_PORT);
    Status = (uint8_t)(Status | 0x02);
    Status = (uint8_t)(Status & ~0x20);
    mouse_wait_write();
    outb(MOUSE_COMMAND_PORT, MOUSE_CMD_SET_COMPAQ);
    mouse_wait_write();
    outb(MOUSE_DATA_PORT, Status);

    mouse_write(MOUSE_SET_DEFAULTS);
    mouse_read();

    g_MouseHasWheel = mouse_enable_wheel();

    mouse_write(MOUSE_ENABLE_PACKET);
    mouse_read();

    pic_clear_mask(2);
    pic_clear_mask(12);
}

/* IRQ12 handler: accumulate one packet byte per interrupt (3 bytes for a
   standard mouse, 4 for IntelliMouse). The first byte of every packet must
   have bit 3 set — if not, the stream is out of sync and we skip the byte.
   Packets with coordinate overflow are discarded. Completed packets are
   parsed into a t_mouse_event and queued; events are dropped if the buffer is full. */
void mouse_handler(void)
{
    uint8_t         Data;
    t_mouse_event   Event;
    size_t          NextIdx;

    Data = inb(MOUSE_DATA_PORT);

    if (g_MouseCycle == 0 && (Data & MOUSE_ALWAYS_ONE) == 0)
    {
        pic_send_eoi(12);
        return;
    }

    g_MousePacket[g_MouseCycle] = Data;
    g_MouseCycle++;

    if ((g_MouseHasWheel && g_MouseCycle == 4) ||
        (!g_MouseHasWheel && g_MouseCycle == 3))
    {
        g_MouseCycle = 0;

        if ((g_MousePacket[0] & (MOUSE_X_OVERFLOW | MOUSE_Y_OVERFLOW)) != 0)
        {
            pic_send_eoi(12);
            return;
        }

        Event.LeftButton   = (g_MousePacket[0] & MOUSE_LEFT_BTN) != 0;
        Event.RightButton  = (g_MousePacket[0] & MOUSE_RIGHT_BTN) != 0;
        Event.MiddleButton = (g_MousePacket[0] & MOUSE_MIDDLE_BTN) != 0;

        Event.DeltaX = (int8_t)g_MousePacket[1];
        Event.DeltaY = (int8_t)g_MousePacket[2];

        if (g_MouseHasWheel)
        {
            Event.DeltaZ = (int8_t)(g_MousePacket[3] & 0x0F);
            if ((g_MousePacket[3] & 0x08) != 0)
            {
                Event.DeltaZ = (int8_t)(Event.DeltaZ | 0xF0);
            }
        }
        else
        {
            Event.DeltaZ = 0;
        }

        NextIdx = (g_MouseWriteIdx + 1) % MOUSE_BUFFER_SIZE;
        if (NextIdx != g_MouseReadIdx)
        {
            g_MouseBuffer[g_MouseWriteIdx] = Event;
            g_MouseWriteIdx = NextIdx;
        }
    }

    pic_send_eoi(12);
}

bool_t mouse_has_event(void)
{
    return (g_MouseReadIdx != g_MouseWriteIdx);
}

/* Dequeue and return the oldest mouse event.
   Returns a zeroed event (no movement, no buttons) if the buffer is empty. */
t_mouse_event mouse_get_event(void)
{
    t_mouse_event Event;

    Event.DeltaX = 0;
    Event.DeltaY = 0;
    Event.DeltaZ = 0;
    Event.LeftButton = FALSE;
    Event.RightButton = FALSE;
    Event.MiddleButton = FALSE;

    if (g_MouseReadIdx != g_MouseWriteIdx)
    {
        Event = g_MouseBuffer[g_MouseReadIdx];
        g_MouseReadIdx = (g_MouseReadIdx + 1) % MOUSE_BUFFER_SIZE;
    }

    return (Event);
}
