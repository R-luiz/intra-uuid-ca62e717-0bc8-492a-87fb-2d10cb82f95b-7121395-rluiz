#include "../include/mouse.h"
#include "../include/pic.h"

/* Write one byte to an x86 I/O port. */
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

#define MOUSE_BUFFER_SIZE   64

static t_mouse_event    g_MouseBuffer[MOUSE_BUFFER_SIZE]; /* Circular event queue */
static size_t           g_MouseReadIdx;                   /* Next-to-read index */
static size_t           g_MouseWriteIdx;                  /* Next-to-write index */

static uint8_t          g_MouseCycle;     /* Which byte of the current packet we are reading (0-3) */
static uint8_t          g_MousePacket[4]; /* Accumulated bytes of the in-progress packet */
static bool_t           g_MouseHasWheel; /* TRUE if the mouse responded to the IntelliMouse sequence */

/* Spin-wait until the keyboard controller's input buffer is empty,
   meaning it is ready to accept a new command byte.
   Aborts after 100 000 iterations to avoid hanging if the controller is dead. */
static void mouse_wait_write(void)
{
    uint32_t Timeout;

    Timeout = 100000;
    while (Timeout > 0)
    {
        if ((inb(MOUSE_STATUS_PORT) & 0x02) == 0) // Bit 1 = input buffer full
        {
            return;
        }
        Timeout--;
    }
}

/* Spin-wait until the keyboard controller's output buffer has data ready to read.
   Aborts after 100 000 iterations if no data arrives. */
static void mouse_wait_read(void)
{
    uint32_t Timeout;

    Timeout = 100000;
    while (Timeout > 0)
    {
        if ((inb(MOUSE_STATUS_PORT) & 0x01) != 0) // Bit 0 = output buffer full (data ready)
        {
            return;
        }
        Timeout--;
    }
}

/* Send a command byte to the mouse through the keyboard controller.
   The keyboard controller (8042) acts as a proxy: writing 0xD4 to the command
   port tells it to forward the next data byte to the auxiliary (mouse) port. */
static void mouse_write(uint8_t Data)
{
    mouse_wait_write();
    outb(MOUSE_COMMAND_PORT, MOUSE_CMD_WRITE_MOUSE); // 0xD4 = "send to mouse"
    mouse_wait_write();
    outb(MOUSE_DATA_PORT, Data);
}

/* Read one byte of the mouse's response from the keyboard controller output buffer. */
static uint8_t mouse_read(void)
{
    mouse_wait_read();
    return (inb(MOUSE_DATA_PORT));
}

/* Try to enable IntelliMouse scroll wheel support using the magic sample-rate
   sequence (200, 100, 80).  If the mouse responds with device ID 3, it has a
   wheel and will send 4-byte packets instead of the standard 3-byte ones. */
static bool_t mouse_enable_wheel(void)
{
    uint8_t DeviceId;

    // IntelliMouse enable sequence: set sample rate 200, then 100, then 80
    mouse_write(MOUSE_SET_SAMPLE_RATE);
    mouse_read(); // ACK
    mouse_write(200);
    mouse_read(); // ACK

    mouse_write(MOUSE_SET_SAMPLE_RATE);
    mouse_read();
    mouse_write(100);
    mouse_read();

    mouse_write(MOUSE_SET_SAMPLE_RATE);
    mouse_read();
    mouse_write(80);
    mouse_read();

    // Ask for device ID: 3 means IntelliMouse (scroll wheel), 0 means standard
    mouse_write(MOUSE_GET_DEVICE_ID);
    mouse_read(); // ACK
    DeviceId = mouse_read();

    return (DeviceId == 3); // 3 = IntelliMouse with wheel
}

/* Initialise the PS/2 mouse: enable the auxiliary port, configure the keyboard
   controller's Compaq status byte, detect scroll wheel support, start packet
   streaming, and unmask IRQ12 on the PIC. */
void mouse_init(void)
{
    uint8_t Status;

    g_MouseReadIdx = 0;
    g_MouseWriteIdx = 0;
    g_MouseCycle = 0;
    g_MouseHasWheel = FALSE;

    // Enable auxiliary port (mouse) on the keyboard controller
    mouse_wait_write();
    outb(MOUSE_COMMAND_PORT, MOUSE_CMD_ENABLE_AUX); // 0xA8

    // Read and modify the Compaq status byte: set bit 1 (enable AUX IRQ),
    // clear bit 5 (disable AUX clock inhibit) to allow mouse communication
    mouse_wait_write();
    outb(MOUSE_COMMAND_PORT, MOUSE_CMD_GET_COMPAQ); // 0x20 = read status
    mouse_wait_read();
    Status = inb(MOUSE_DATA_PORT);
    Status = (uint8_t)(Status | 0x02);  // Bit 1: enable mouse interrupt
    Status = (uint8_t)(Status & ~0x20); // Bit 5: clear AUX clock inhibit
    mouse_wait_write();
    outb(MOUSE_COMMAND_PORT, MOUSE_CMD_SET_COMPAQ); // 0x60 = write status
    mouse_wait_write();
    outb(MOUSE_DATA_PORT, Status);

    // Reset mouse to factory defaults before configuring it
    mouse_write(MOUSE_SET_DEFAULTS);
    mouse_read(); // ACK

    g_MouseHasWheel = mouse_enable_wheel();

    // Enable data packet reporting so the mouse sends events on movement/clicks
    mouse_write(MOUSE_ENABLE_PACKET);
    mouse_read(); // ACK

    pic_clear_mask(2);  // IRQ2  = PIC2 cascade line (must be unmasked to receive IRQ12)
    pic_clear_mask(12); // IRQ12 = PS/2 mouse
}

/* IRQ12 handler: accumulate incoming packet bytes one per interrupt.
   A standard mouse sends 3-byte packets; an IntelliMouse sends 4.
   The first byte of each packet must have bit 3 set — if not, we re-sync.
   Once a complete packet is received, parse it into a t_mouse_event and
   enqueue it. Overflow packets are discarded. */
void mouse_handler(void)
{
    uint8_t         Data;
    t_mouse_event   Event;
    size_t          NextIdx;

    Data = inb(MOUSE_DATA_PORT); // Read the next packet byte from port 0x60

    // Validate first byte: bit 3 (MOUSE_ALWAYS_ONE) must be set; re-sync if not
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
        g_MouseCycle = 0; // Reset for next packet

        // Discard packets with coordinate overflow (values are unreliable)
        if ((g_MousePacket[0] & (MOUSE_X_OVERFLOW | MOUSE_Y_OVERFLOW)) != 0)
        {
            pic_send_eoi(12);
            return;
        }

        // Parse button states from byte 0 flags
        Event.LeftButton   = (g_MousePacket[0] & MOUSE_LEFT_BTN) != 0;
        Event.RightButton  = (g_MousePacket[0] & MOUSE_RIGHT_BTN) != 0;
        Event.MiddleButton = (g_MousePacket[0] & MOUSE_MIDDLE_BTN) != 0;

        // Bytes 1 and 2 are signed X/Y movement deltas
        Event.DeltaX = (int8_t)g_MousePacket[1];
        Event.DeltaY = (int8_t)g_MousePacket[2];

        if (g_MouseHasWheel)
        {
            // Byte 3 low nibble = scroll magnitude; bit 3 = sign bit
            Event.DeltaZ = (int8_t)(g_MousePacket[3] & 0x0F);
            if ((g_MousePacket[3] & 0x08) != 0)
            {
                // Sign-extend negative scroll values to a full int8_t
                Event.DeltaZ = (int8_t)(Event.DeltaZ | 0xF0);
            }
        }
        else
        {
            Event.DeltaZ = 0;
        }

        // Enqueue the event; skip if the buffer is full
        NextIdx = (g_MouseWriteIdx + 1) % MOUSE_BUFFER_SIZE;
        if (NextIdx != g_MouseReadIdx)
        {
            g_MouseBuffer[g_MouseWriteIdx] = Event;
            g_MouseWriteIdx = NextIdx;
        }
    }

    pic_send_eoi(12); // IRQ12 — acknowledge after every byte
}

/* Return TRUE if there is at least one unread event waiting in the buffer. */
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
