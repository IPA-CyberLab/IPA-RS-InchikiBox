#pragma once
#include "geometry.h"
// Key messages retain the original two-byte framing. Each four-byte
// record contains a pointer event, committed text,
// a key stroke, or a viewer request to select another workspace window.
enum {
    MovePointer = 1,
    LeftDown,
    LeftUp,
    RightDown,
    RightUp,
    CancelPointer,
    WheelUp = 8,
    WheelDown
};
enum { TextRecord = 0xc0, StrokeRecord = 0xd0, TextBatch = 16, WithShift = 1, WithControl = 2 };
// This request has no target handle or coordinates. Only the broker can
// choose an eligible top-level window of this particular session.
enum {
    SwitchRecord = 0xe0,
    SwitchNext = 1,
    SwitchPrevious = 2,
    RequestMinimize = 3,
    RequestMaximize = 4,
    RequestRestore = 5,
    RequestMenu = 6,
    CancelTracking = 7,
    FocusNotification = 8
};
// Only emitted by the local seat on its private pipe. These are deliberately
// absent from valid_record(), including for floating desktop viewers.
enum { SeatRecord = 0xf0, RemoteConnect = 3, RemoteDisconnect = 4 };
static int stroke_key(unsigned k) {
    return (k >= 'A' && k <= 'Z') || (k >= '0' && k <= '9') || (k >= 0x70 && k <= 0x7b) || k == 8 ||
           k == 9 || k == 13 || k == 27 || (k >= 32 && k <= 40) || k == 46;
}
static int committed_char(u32 cp) {
    return (cp >= 0x20 && cp < 0x7f) || (cp >= 0xa0 && cp < 0xd800) ||
           (cp >= 0xe000 && cp < 0xfffe);
}
static unsigned input_size(u8 first) {
    return (first & 128) ? 4 : 2;
}
// Keep the low nibble as the action. Two extra bits per axis let a
// wide viewer address the far corner without changing record boundaries.
static unsigned pointer_action(const u8 *p) {
    return p[1] & 15;
}
static unsigned pointer_x(const u8 *p) {
    return p[2] | ((p[1] & 0x30) << 4);
}
static unsigned pointer_y(const u8 *p) {
    return p[3] | ((p[1] & 0xc0) << 2);
}
static int valid_record(const u8 *record) {
    if (record[0] < 2)
        return !!record[1];
    if (record[0] == SwitchRecord)
        return record[1] >= SwitchNext && record[1] <= FocusNotification && !record[2] &&
               !record[3];
    if ((record[0] & 0xfe) == TextRecord)
        return !record[1] && committed_char(record[2] + 256u * record[3]);
    if ((record[0] & 0xfe) == StrokeRecord)
        return !(record[1] & ~(WithControl | WithShift)) && stroke_key(record[2]) && !record[3];
    unsigned action = pointer_action(record);
    return (record[0] == 128 || record[0] == 129) &&
           ((action >= MovePointer && action <= CancelPointer) || action == WheelUp ||
            action == WheelDown) &&
           pointer_x(record) < Width && pointer_y(record) < Height;
}
static int valid_layout_record(const u8 *record, int floating) {
    return (floating || record[0] != SwitchRecord) && valid_record(record);
}
