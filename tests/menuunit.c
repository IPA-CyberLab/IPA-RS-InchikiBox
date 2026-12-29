// Bounded decoder checks. Invalid templates stay inside the local test,
// without handing malformed pointers to a reference operating system.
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
static unsigned process_slot(void) {
    return 3;
}
#include "../src/menuobjects.h"
#include "../src/menutemplate.h"
#include "../src/acceltable.h"
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            quit(__LINE__);                                                                        \
    } while (0)

static void empty_tree(void) {
    for (unsigned i = 0; i < AppMenus; i++)
        CHECK(!app_menus[i].handle && !app_menus[i].count);
}
static void invalid(const u8 *data, unsigned length, u32 code) {
    last_error = 0;
    CHECK(!parse_menu((UiStream){.data = data, .length = length}) && last_error == code);
    empty_tree();
}
static void short_inputs(const u8 *data, unsigned length, unsigned max_padding, int extended) {
    for (unsigned size = 0; size < length - max_padding; size++) {
        invalid(data, size, 13);
        // The indirect API has no size argument. Make the first absent
        // byte cross the guest stack limit without faulting the worker.
        u64 base = STACK + StackSize - size;
        if (size)
            memcpy(access_at(base, size, W), data, size);
        CHECK(!parse_menu((UiStream){.base = base, .length = 256 * 1024}) && last_error == 998);
        CHECK(!pending_trap);
        empty_tree();
    }
    u64 handle = parse_menu((UiStream){.data = data, .length = length});
    AppMenu *m = app_menu(handle);
    CHECK(m && m->count == 1 && !m->context);
    AppItem *p = m->item;
    CHECK(p->length == 2 && decode(p->text, 2) == 'A' && p->code == (extended ? 42u : (u32)p->sub));
    AppMenu *child = app_menu(p->sub);
    CHECK(child && child->parent == handle && child->count == 1 && child->popup);
    CHECK(child->context == (extended ? 77u : 0u));
    CHECK(child->item[0].code == 91 && child->item[0].state == MenuChecked);
    CHECK(decode(child->item[0].text, 2) == 0x3042);
    free_menu_tree(m);
    empty_tree();
    CHECK(!app_menu(handle));
}
static void templates(void) {
    static const u16 plain[] = {0, 0, 0x90, 'A', 0, 0x88, 91, 0x3042, 0};
    static const u32 ex[] = {0x40001, 347, 0,  0,          42, ('A' << 16) | 0x81, 0, 77,
                             0,       8,   91, 0x30420080, 0};
    short_inputs((const u8 *)plain, sizeof plain, 0, 0);
    short_inputs((const u8 *)ex, sizeof ex, 2, 1);
    const u32 headers[] = {2, 0x10000, 0x20001, 0xffff0001, 0xfffe0000};
    for (unsigned i = 0; i < sizeof headers / sizeof *headers; i++)
        invalid((const u8 *)&headers[i], 4, i ? 13 : 50);
    CHECK(!parse_menu((UiStream){.base = ~0ul - 1, .length = 20}) && last_error == 87);
    // Unsupported types, invalid submenus, exhausted slots and oversized labels.
    u8 scratch[512] = {0};
    encode(scratch + 4, 2, 4);
    invalid(scratch, sizeof scratch, 50);
    encode(scratch + 4, 2, 0x890);
    invalid(scratch, sizeof scratch, 13);
    for (unsigned i = 0; i < AppMenus; i++)
        encode(scratch + 4 + 4 * i, 4, 0x90);
    invalid(scratch, sizeof scratch, 8);
    memset(scratch, 0, sizeof scratch);
    invalid(scratch, sizeof scratch, 8);
    encode(scratch + 4, 4, 0x10080);
    memset(scratch + 8, 1, AppLabelBytes + 2);
    invalid(scratch, sizeof scratch, 206);
    memset(scratch + 8 + AppLabelBytes, 0, 2);
    AppMenu *m = app_menu(parse_menu((UiStream){.data = scratch, .length = sizeof scratch}));
    CHECK(m && m->item->length == AppLabelBytes);
    free_menu_tree(m);
    empty_tree();
}
static void keys(void) {
    u8 resource[16] = {9, 0, 'A', 0, 3, 0, 0, 0, 0x80, 0, 'q', 0, 9, 0};
    CHECK(!create_table(resource, 1, 321, 0) && last_error == 13);
    CHECK(!create_table(resource, AccelLimit + 1, 321, 0) && last_error == 8);
    resource[0] |= AccelEnd;
    CHECK(!create_table(resource, 2, 321, 0) && last_error == 13);
    resource[0] = 0x40;
    CHECK(!create_table(resource, 2, 321, 0) && last_error == 50);
    resource[0] = 9;
    u64 h = create_table(resource, 2, 321, 0);
    KeyTable *t = key_table(h);
    CHECK(t && t->count == 2 && t->entries[1].flags == 0 && t->entries[1].command == 9);
    CHECK(create_table(resource, 2, 321, 0) == h && t->references == 2);
    save(STACK + 6, 2, 0x5555);
    CHECK(copy_table(t, STACK, 1, 0) == 1 && load(STACK + 6, 2) == 0x5555);
    CHECK(copy_table(t, STACK, 7, 0) == 2 && load(STACK + 6, 2) == 0 && load(STACK + 8, 2) == 'q');
    u8 ansi[6] = {0, 0, 0xa0, 0x82, 32, 0};
    t = key_table(create_table(ansi, 1, 0, 1));
    CHECK(t && t->entries->key == 0x3042);
    CHECK(copy_table(t, STACK, 1, 1) == 1 && load(STACK + 2, 2) == 0x82a0);
    ansi[2] = 0x7f;
    CHECK(!create_table(ansi, 1, 0, 1) && last_error == 1113);
}
void boot(void) {
    static AppMenu storage[AppMenus];
    app_menus = storage;
    templates();
    keys();
    quit(0);
}
