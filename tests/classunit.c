#include "../src/linux.h"
#include "../src/bytes.h"
static _Noreturn void fail(const char *s, u64 x) {
    (void)s;
    (void)x;
    quit(254);
}
#include "../src/memory.h"
#include "../src/nt.h"
#include "../src/apis.h"
#include "../src/nls.h"
#include "../src/classes.h"
#define CHECK(c)                                                                                   \
    do {                                                                                           \
        if (!(c))                                                                                  \
            quit(__LINE__);                                                                        \
    } while (0)

static void offsets(void) {
    u8 bytes[ClassExtraLimit + 2];
    for (unsigned n = 0; n <= ClassExtraLimit; n++) {
        memset(bytes, 0xcc, sizeof bytes);
        for (unsigned width = 4; width <= 8; width += 4) {
            if (n >= width) {
                unsigned at = n - width;
                extra_value(bytes + 1, n, at, width, 1, 0xffffeeee12345678ul);
                CHECK(extra_value(bytes + 1, n, at, width, 0, 0) ==
                      (width == 4 ? 0x12345678ul : 0xffffeeee12345678ul));
            }
            unsigned bad = n < width ? 0 : n + 1 - width;
            CHECK(!extra_value(bytes + 1, n, bad, width, 1, 0) && last_error == 1413);
            CHECK(!extra_value(bytes + 1, n, ~0u, width, 0, 0) && last_error == 1413);
            CHECK(bytes[0] == 0xcc && bytes[n + 1] == 0xcc);
        }
    }
}
static u8 text[Page];
static void slots(void) {
    exe.va = 0x140000000ul;
    exe.bytes = text;
    exe.modes[0] = R | X;
    u64 addr = STACK + StackSize - 80, name = STACK;
    save(addr, 4, 80);
    save(addr + 8, 8, exe.va);
    save(addr + 16, 4, ClassExtraLimit + 1);
    save(addr + 20, 4, WindowExtraLimit);
    save(addr + 24, 8, exe.va);
    save(addr + 64, 8, name);
    save(name, 2, 0x3042);
    CHECK(!register_class(addr, 1) && last_error == 8);
    save(addr + 16, 4, ClassExtraLimit);
    save(addr + 4, 4, 0x100);
    CHECK(!register_class(addr, 1) && last_error == 50);
    save(addr + 4, 4, 0);
    arm = 1;
    save(addr + 8, 8, exe.va + 2);
    CHECK(!register_class(addr, 1) && last_error == 87);
    save(addr + 8, 8, exe.va);
    u64 ids[ClassLimit];
    for (unsigned i = 0; i < ClassLimit; i++) {
        save(name, 2, 0x3042 + i);
        ids[i] = register_class(addr, 1);
        CHECK(ids[i] && find_class(name, exe.va) == class_by_atom(ids[i]));
        CHECK(!register_class(addr, 1) && last_error == 1410);
        CHECK(!find_class(ids[i], exe.va + Page));
    }
    save(name, 2, 'a');
    CHECK(!register_class(addr, 1) && last_error == 8);
    for (unsigned i = 0; i < ClassLimit; i++) {
        WindowClass *c = class_by_atom(ids[i]);
        CHECK(c && c->name[0] == 0x3042 + i);
        c->windows++;
        CHECK(!unregister_class(ids[i], exe.va) && last_error == 1412);
        c->windows--;
        CHECK(unregister_class(ids[i], exe.va));
        CHECK(!class_by_atom(ids[i]));
    }
    u64 atom = register_class(addr, 1);
    CHECK(atom && !class_by_atom(ids[0]));
    save(name, 2, 'A');
    CHECK(find_class(name, exe.va) == class_by_atom(atom));
    u64 out = addr - 80;
    save(out, 4, 72);
    CHECK(class_info((u64[]){exe.va, name, out}, 1));
    CHECK(load(out, 4) == 72 && load(out + 64, 8) == name && load(out + 72, 8) == 0);
    CHECK(unregister_class(name, exe.va));
    memset(access_at(name, 128, W), 1, 128);
    CHECK(!register_class(addr, 1) && last_error == 87);
}
void boot(void) {
    offsets();
    slots();
    quit(0);
}
