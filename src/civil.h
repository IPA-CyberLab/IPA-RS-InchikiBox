#include "dateparts.h"
static Civil read_civil(u64 addr) {
    const u8 *p = access_at(addr, 16, R);
    return (Civil){decode(p, 2),     decode(p + 2, 2),  decode(p + 4, 2),  decode(p + 6, 2),
                   decode(p + 8, 2), decode(p + 10, 2), decode(p + 12, 2), decode(p + 14, 2)};
}
static void write_civil(u64 addr, Civil d) {
    u8 *p = access_at(addr, 16, W);
    encode(p, 2, d.year);
    encode(p + 2, 2, d.month);
    encode(p + 4, 2, d.weekday);
    encode(p + 6, 2, d.day);
    encode(p + 8, 2, d.hour);
    encode(p + 10, 2, d.minute);
    encode(p + 12, 2, d.second);
    encode(p + 14, 2, d.ms);
}
