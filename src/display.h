// Two tiled client areas. All coordinates and colors are checked in the broker.
enum { Width = 160, Height = 96, QueueLength = 64 };
static int desktop;
static u8 screen[Height][Clients * Width][3];
#include "bitmap.h"
static u8 visible[Height][Clients * Width][3];
static u8 keys[Clients][QueueLength];
static u32 key_time[Clients][QueueLength];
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
                memcpy(visible[y][owner * Width], screen[y][owner * Width], 3 * Width);
            const char header[] = "P6\n320 96\n255\n";
            if (!exact(Write, 1, (void *)header, sizeof header - 1) ||
                !exact(Write, 1, visible, sizeof visible))
                fail("display stream", owner);
        }
        return;
    }
    int left = (int)msg->a, top = (int)msg->b;
    if (msg->op == Pixel) {
        if (left < 0 || top < 0 || left >= Width || top >= Height)
            msg->value = 0xffffffffu;
        else {
            const u8 *p = screen[top][owner * Width + left];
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
                    screen[y][owner * Width + x][j] = msg->value >> (8 * j);
    msg->value = 1;
}
static void read_key(void) {
    // ppoll guarantees at least one readable byte. Never block the broker
    // (and the other window) waiting for the second half of a key record.
    static u8 record[2];
    static unsigned have;
    long n = transfer(Read, 0, record + have, sizeof record - have);
    if (n <= 0)
        fail("desktop input closed", 0);
    have += n;
    if (have < sizeof record)
        return;
    have = 0;
    unsigned slot = record[0];
    if (slot >= Clients || !record[1] || key_count[slot] >= QueueLength)
        fail("invalid or full key queue", slot);
    unsigned index = (key_head[slot] + key_count[slot]++) % QueueLength;
    keys[slot][index] = record[1];
    key_time[slot][index] = (monotonic() - session_start) / 1000000;
}
