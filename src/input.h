#pragma once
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
static int valid_record(const u8 *record) {
    if (record[0] < 2)
        return !!record[1];
    if ((record[0] & 0xfe) == TextRecord)
        return !record[1] && committed_char(record[2] + 256u * record[3]);
    return (record[0] == 128 || record[0] == 129) && record[1] >= MovePointer &&
           record[1] <= CancelPointer && record[2] < 160 && record[3] < 96;
}
