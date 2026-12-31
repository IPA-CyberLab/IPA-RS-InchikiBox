#pragma once
// The first three GUID fields are little-endian, unlike the last eight bytes.
enum { ComGuidChars = 38 };
typedef struct {
    u8 data[16];
} ComGuid;
static const u8 com_fields[] = {3, 2, 1, 0, 5, 4, 7, 6, 8, 9, 10, 11, 12, 13, 14, 15};
static int com_separator(unsigned byte) {
    return byte == 4 || byte == 6 || byte == 8 || byte == 10;
}
static void com_print_id(const ComGuid *id, u16 *text) {
    const char *digits = "0123456789ABCDEF";
    *text++ = '{';
    for (unsigned i = 0; i < 16; i++) {
        if (com_separator(i))
            *text++ = '-';
        unsigned octet = id->data[com_fields[i]];
        *text++ = digits[octet >> 4];
        *text++ = digits[octet & 15];
    }
    *text++ = '}';
    *text = 0;
}
