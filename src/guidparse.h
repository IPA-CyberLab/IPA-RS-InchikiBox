#pragma once
#include "guidfmt.h"
static int com_parse_id(const u8 *text, unsigned bytes, ComGuid *id) {
    if (bytes != ComGuidChars * 2 || decode(text, 2) != '{' || decode(text + bytes - 2, 2) != '}')
        return 0;
    unsigned pos = 2;
    for (unsigned i = 0; i < 16; i++) {
        if (com_separator(i)) {
            if (decode(text + pos, 2) != '-')
                return 0;
            pos += 2;
        }
        u32 byte = 0;
        for (unsigned k = 0; k < 2; k++) {
            u32 c = decode(text + pos, 2);
            if (c >= '0' && c <= '9')
                c -= '0';
            else if (c >= 'a' && c <= 'f')
                c = c - 'a' + 10;
            else if (c >= 'A' && c <= 'F')
                c = c - 'A' + 10;
            else
                return 0;
            byte = 16 * byte + c;
            pos += 2;
        }
        id->data[com_fields[i]] = byte;
    }
    return 1;
}
