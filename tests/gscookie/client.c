// Describe the public PE32+ load configuration ourselves. No CRT
// startup or stack protector helper is linked into these test images.
#include "../msipkg/output.h"
API Q GetModuleHandleW(const W *);
API Q VirtualQuery(const void *, void *, Q);
typedef struct {
    D size;
    B prefix[84];
    volatile Q *cookie;
    B reserved[48];
    D flags;
    B rest[172];
} Config;
_Static_assert(sizeof(Config) == 320 && __builtin_offsetof(Config, cookie) == 88 &&
                   __builtin_offsetof(Config, flags) == 144,
               "PE32+ load config offsets");
static volatile Q token;
#ifdef UNUSED_COOKIE
const Config _load_config_used = {.size = sizeof(Config), .flags = 0x800};
#else
const Config _load_config_used = {.size = sizeof(Config), .cookie = &token};
#endif
static D word(const B *p) {
    return p[0] | (D)p[1] << 8 | (D)p[2] << 16 | (D)p[3] << 24;
}
static D protection(const volatile void *p) {
    Q info[6];
    CHECK(VirtualQuery((const void *)p, info, sizeof info) == sizeof info &&
              info[1] == GetModuleHandleW(0),
          14);
    return info[4] >> 32;
}
void start(void) {
    const B *base = (const B *)GetModuleHandleW(0);
    const B *nt = base + word(base + 60);
    const volatile Config *layout = (const volatile Config *)(base + word(nt + 216));
    CHECK(layout == &_load_config_used && word(nt + 220) == 320 && layout->size == 320, 10);
    CHECK(protection(layout) == 2, 11);
#ifdef UNUSED_COOKIE
    CHECK(!layout->cookie && layout->flags == 0x800, 12);
#else
    CHECK(layout->cookie == &token && !layout->flags && protection(&token) == 4, 13);
#endif
    append("size=");
    number(layout->size);
    append(" flags=");
    number(layout->flags);
    // Never print a cookie value.
    append(" initialized=");
    number(token != 0);
    finish(0);
}
