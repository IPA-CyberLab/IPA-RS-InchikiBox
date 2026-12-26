#pragma once
// Key messages retain the original two-byte framing. A high bit on the
// window index introduces a pointer action and two client coordinates.
enum { MovePointer = 1, LeftDown, LeftUp, RightDown, RightUp, CancelPointer };
static unsigned input_size(u8 first) {
    return (first & 128) ? 4 : 2;
}
static int valid_record(const u8 *record) {
    if (record[0] < 2)
        return !!record[1];
    return (record[0] == 128 || record[0] == 129) && record[1] >= MovePointer &&
           record[1] <= CancelPointer && record[2] < 160 && record[3] < 96;
}
