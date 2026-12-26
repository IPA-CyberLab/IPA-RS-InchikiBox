#pragma once
#include "geometry.h"
// Key messages retain the original two-byte framing. Each four-byte
// record is either a pointer event or one committed UTF-16 code unit.
enum { MovePointer = 1, LeftDown, LeftUp, RightDown, RightUp, CancelPointer };
enum { TextRecord = 0xc0, TextBatch = 16 };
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
    if ((record[0] & 0xfe) == TextRecord)
        return !record[1] && committed_char(record[2] + 256u * record[3]);
    return (record[0] == 128 || record[0] == 129) && pointer_action(record) >= MovePointer &&
           pointer_action(record) <= CancelPointer && pointer_x(record) < Width &&
           pointer_y(record) < Height;
}
