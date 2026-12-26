// Two tiled client areas. All coordinates and colors are checked in the broker.
enum { Width = 160, Height = 96, QueueLength = 64 };
static int desktop;
typedef struct {
    u8 painted[Height][Clients * Width][3], visible[Height][Clients * Width][3];
} Framebuffer;
static Framebuffer *frames;
#include "bitmap.h"
#include "input.h"
typedef struct {
    u32 message, wp, position, time;
} InputEvent;
static InputEvent inputs[Clients][QueueLength];
static u32 cursor_position, buttons, capture_owner;
static unsigned key_head[Clients], key_count[Clients];
static void draw(unsigned owner, Message *msg) {
    if (msg->op == PaintText || msg->op == MeasureText) {
        draw_string(owner, msg);
        return;
    }
    if (msg->op == Present) {
        if (desktop) {
            // Do not publish a partially painted peer when this window
            // releases its DC. GetPixel still sees the caller's own writes.
            for (unsigned y = 0; y < Height; y++)
                memcpy(frames->visible[y][owner * Width], frames->painted[y][owner * Width],
                       3 * Width);
            const char header[] = "P6\n320 96\n255\n";
            if (!exact(Write, 1, (void *)header, sizeof header - 1) ||
                !exact(Write, 1, frames->visible, sizeof frames->visible))
                fail("display stream", owner);
        }
        return;
    }
    int left = (int)msg->a, top = (int)msg->b;
    if (msg->op == Pixel) {
        if (left < 0 || top < 0 || left >= Width || top >= Height)
            msg->value = 0xffffffffu;
        else {
            const u8 *p = frames->painted[top][owner * Width + left];
            msg->value = p[0] + 256u * p[1] + 65536u * p[2];
        }
        return;
    }
    int right = (int)msg->c, bottom = (int)(msg->value >> 32);
    if (left < 0)
        left = 0;
    if (top < 0)
        top = 0;
    if (right > Width)
        right = Width;
    if (bottom > Height)
        bottom = Height;
    if (left < right && top < bottom)
        for (int y = top; y < bottom; y++)
            for (int x = left; x < right; x++)
                for (unsigned j = 0; j < 3; j++)
                    frames->painted[y][owner * Width + x][j] = msg->value >> (8 * j);
    msg->value = 1;
}
static void queue_input(const u8 *record, u32 time) {
    if (!valid_record(record))
        fail("invalid or full key queue", record[0]);
    unsigned slot = record[0] & 1;
    InputEvent e = {.wp = record[1], .time = time};
    if (record[0] >= TextRecord) {
        // The client-side IME already committed this text. Pointer capture
        // cannot redirect it or change its selected keyboard target.
        e.message = 0x102;
        e.wp = little16(record + 2);
    } else if (record[0] & 128) {
        unsigned action = record[1];
        if (action != CancelPointer)
            cursor_position = slot * Width + record[2] + ((u32)record[3] << 16);
        if (capture_owner)
            slot = capture_owner - 1;
        switch (action) {
        case MovePointer:
            e.message = 0x200;
            break;
        case LeftDown:
            buttons |= 1;
            e.message = 0x201;
            break;
        case LeftUp:
            buttons &= ~1u;
            e.message = 0x202;
            break;
        case RightDown:
            buttons |= 2;
            e.message = 0x204;
            break;
        case RightUp:
            buttons &= ~2u;
            e.message = 0x205;
            break;
        case CancelPointer:
            buttons = 0;
            e.message = 0x1f;
            break;
        }
        e.wp = buttons;
    }
    e.position = cursor_position;
    // Only adjacent unconsumed motion can be coalesced, never a click.
    if (e.message == 0x200 && key_count[slot]) {
        unsigned last = (key_head[slot] + key_count[slot] - 1) % QueueLength;
        if (inputs[slot][last].message == 0x200) {
            inputs[slot][last] = e;
            return;
        }
    }
    if (key_count[slot] >= QueueLength)
        fail("invalid or full key queue", slot);
    unsigned index = (key_head[slot] + key_count[slot]++) % QueueLength;
    inputs[slot][index] = e;
}
static void read_key(void) {
    // Never block the peer on a fragmented header or coordinate pair.
    static u8 record[4];
    static unsigned have;
    unsigned expected = have ? input_size(record[0]) : 2;
    long n = transfer(Read, 0, record + have, expected - have);
    if (n <= 0)
        fail("desktop input closed", have);
    have += n;
    if (have == input_size(record[0])) {
        queue_input(record, (monotonic() - session_start) / 1000000);
        have = 0;
    }
}
static void pointer_request(unsigned owner, Message *m) {
    m->value = 0;
    if (m->n || m->a > 3 || !desktop) {
        m->n = 0;
        m->error = 50;
        return;
    }
    if (!m->a) {
        m->b = cursor_position;
        m->value = 1;
    } else if (m->a == 1) {
        if (capture_owner && capture_owner != owner + 1) {
            m->error = 5;
            return;
        }
        m->value = capture_owner == owner + 1;
        capture_owner = owner + 1;
    } else if (m->a == 2) {
        m->value = capture_owner == owner + 1;
        if (m->value)
            capture_owner = 0;
    } else
        m->value = capture_owner == owner + 1;
}
