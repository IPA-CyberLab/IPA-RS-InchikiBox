#include "../src/linux.h"
#include "../src/bytes.h"
#include "../src/broker.h"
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
#include "../src/ansiqueue.h"
#include "../src/virtual.h"
#include "../src/surface.h"
#include "../src/wintree.h"
#include "../src/dialogtext.h"
#include "../src/dlgtemplate.h"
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
    CHECK(!register_class(addr, 1, 0) && last_error == 8);
    save(addr + 16, 4, ClassExtraLimit);
    save(addr + 4, 4, 0x100);
    CHECK(!register_class(addr, 1, 0) && last_error == 50);
    save(addr + 4, 4, 0);
    arm = 1;
    save(addr + 8, 8, exe.va + 2);
    CHECK(!register_class(addr, 1, 0) && last_error == 87);
    save(addr + 8, 8, exe.va);
    save(addr + 56, 8, name);
    u64 ids[ClassLimit];
    for (unsigned i = 0; i < ClassLimit; i++) {
        save(name, 2, 0x3042 + i);
        ids[i] = register_class(addr, 1, 0);
        CHECK(ids[i] && find_class(name, exe.va) == class_by_atom(ids[i]));
        CHECK(!register_class(addr, 1, 0) && last_error == 1410);
        CHECK(!find_class(ids[i], exe.va + Page));
    }
    save(name, 2, 'a');
    CHECK(!register_class(addr, 1, 0) && last_error == 8);
    for (unsigned i = 0; i < ClassLimit; i++) {
        WindowClass *c = class_by_atom(ids[i]);
        CHECK(c && c->name[0] == 0x3042 + i);
        CHECK(c->menu != name && load(c->menu, 2) == 0x3042 + i && load(c->menu + 2, 2) == 0);
        handler_count = 1;
        CHECK(!cpu_access(c->menu, 2, W) && pending_trap == GuestAccess);
        handler_count = pending_trap = 0;
        u64 copy = c->menu;
        c->windows++;
        CHECK(!unregister_class(ids[i], exe.va) && last_error == 1412);
        c->windows--;
        CHECK(unregister_class(ids[i], exe.va));
        CHECK(!class_by_atom(ids[i]) && !load(copy, 2));
    }
    save(addr + 56, 8, 123);
    u64 atom = register_class(addr, 1, 0);
    CHECK(atom && !class_by_atom(ids[0]));
    save(name, 2, 'A');
    CHECK(find_class(name, exe.va) == class_by_atom(atom));
    u64 out = addr - 80;
    save(out, 4, 72);
    CHECK(class_info((u64[]){exe.va, name, out}, 1, 0));
    CHECK(load(out + 56, 8) == 123);
    CHECK(load(out, 4) == 72 && load(out + 64, 8) == name && load(out + 72, 8) == 0);
    CHECK(unregister_class(name, exe.va));
    memset(access_at(name, 128, W), 1, 128);
    CHECK(!register_class(addr, 1, 0) && last_error == 87);
}
static WindowClass parent_class;
static void numbers(void) {
    u16 buf[14] = {0xbeef};
    buf[13] = 0xdead;
    for (unsigned i = 0; i < 65536; i++) {
        const u32 values[] = {i, 0u - i, 0x7fffffffu - i, 0x80000000u + i, 0xffffffffu - i};
        for (unsigned j = 0; j < 5; j++)
            for (unsigned sign = 0; sign < 2; sign++) {
                unsigned n = write_control_number(buf + 1, values[j], sign);
                CHECK(n && n <= 11 && buf[0] == 0xbeef && buf[13] == 0xdead && !buf[1 + n]);
                int ok;
                u32 v = read_control_number(buf + 1, sign, &ok);
                CHECK(ok && v == (sign && values[j] == 0x80000000u ? 0 : values[j]));
            }
    }
    int ok;
    CHECK(read_control_number((u16[]){' ', '-', 0xff12, 0x0669, 0}, 1, &ok) == 0u - 29 && ok);
    CHECK(read_control_number((u16[]){'0', 0x6f9, 0x3007, 'X', 0}, 0, &ok) == 90 && !ok);
    CHECK(!read_control_number((u16[]){'-', ' ', '3', 0}, 1, &ok) && !ok);
}
static void predefined(void) {
    const char name[] = "bUTTon";
    for (unsigned i = 0; i < sizeof name; i++)
        save(STACK + 2 * i, 2, name[i]);
    WindowClass *c = find_class(STACK, 0);
    CHECK(c && c->kind == ButtonClass && c == find_class(STACK, exe.va));
    CHECK(class_by_atom(c->atom) == c && find_class(c->atom, exe.va) == c);
    CHECK(control_procedure(c->proc) == ButtonClass && !control_procedure(c->proc + 1));
    CHECK(!control_procedure(0) && !control_procedure(SYSTEM_CURSOR));
    CHECK(!unregister_class(STACK, exe.va) && last_error == 1411);
    u64 args[] = {0, (u32)-24, exe.va};
    CHECK(!class_property(c, ApiSetClassLongPtrW, args, 0) && last_error == 50);
    CHECK(class_property(c, ApiGetClassLongPtrW, args, 0) == CONTROL_PROC(ButtonClass));
    CHECK(find_class(STACK, 0) == c);
}
static GuestWindow *create(GuestWindow *parent, unsigned slot) {
    GuestWindow *w = new_child(parent, slot);
    CHECK(w && w->parent == parent->hwnd && local_window(w->hwnd) == w);
    w->klass = &parent_class;
    parent_class.windows++;
    w->shown = 1;
    w->box = (PopupBox){-2, 3, 14, 12};
    return w;
}
static void family(void) {
    window.hwnd = 0x190003;
    window.box = (PopupBox){22, 7, 128, 72};
    window.shown = 1;
    u64 ids[ChildLimit], list[ChildLimit];
    CHECK(!child_by_id(window.hwnd) && !child_by_id(ChildBase - 1) &&
          !child_by_id(ChildBase + ChildSpan) && !local_window(0));
    GuestWindow *parent = &window;
    for (unsigned i = 0; i < ChildDepth; i++) {
        parent = create(parent, 0);
        ids[i] = parent->hwnd;
        PopupBox box;
        CHECK(screen_box(parent, &box) && box.x == 22 - 2 * (int)(1 + i) &&
              box.y == 7 + 3 * (int)(1 + i));
        CHECK(child_of(window.hwnd, ids[i]) && !child_of(ids[i], ids[i]) &&
              !child_of(ids[i], window.hwnd));
    }
    CHECK(!new_child(parent, 0) && last_error == 8);
    GuestWindow *first = child_by_id(ids[0]);
    GuestWindow *second = child_by_id(ids[1]);
    CHECK(deepest_client(22, 9) == &window && deepest_client(22, 10) == first);
    CHECK(deepest_client(22, 13) == second && deepest_client(34, 13) == &window);
    // A descendant extends to the left of the root and below the first
    // child. Neither region may bypass the corresponding ancestor.
    CHECK(deepest_client(21, 13) == &window && deepest_client(22, 22) == &window);
    CHECK(local_point(second, pair16(17, 11)) == pair16(-1, -2));
    second->disabled = 1;
    CHECK(deepest_client(22, 13) == first);
    second->disabled = 0;
    first->shown = 0;
    CHECK(deepest_client(22, 13) == &window);
    PopupBox box;
    CHECK(!screen_box(parent, &box));
    CHECK(child_point(&window, 3ul << 32, 0) == ids[0] &&
          child_point(&window, 3ul << 32, 1) == window.hwnd);
    first->disabled = 1;
    CHECK(child_point(&window, 3ul << 32, 2) == window.hwnd);
    CHECK(child_point(&window, 3ul << 32 | 11, 0) == ids[0]);
    CHECK(child_point(&window, 3ul << 32 | 12, 0) == window.hwnd);
    CHECK(!child_point(&window, 3ul << 32 | 128, 0) &&
          !child_point(&window, 3ul << 32 | 0xffffffffu, 0) &&
          !child_point(&window, 1ul << 63, 0) && !child_point(&window, 0, 8) && last_error == 87);
    for (unsigned i = ChildDepth; i < ChildLimit; i++)
        ids[i] = create(&window, 0)->hwnd;
    CHECK(!new_child(&window, 0) && last_error == 8 && child_count == ChildLimit);
    CHECK(collect_descendants(window.hwnd, list, 0) == ChildLimit);
    for (unsigned i = 0; i < ChildLimit; i++)
        CHECK(list[i] == ids[i]);
    GuestWindow *last = child_by_id(list[ChildLimit - 1]);
    CHECK(deepest_client(22, 13) == child_by_id(ids[ChildDepth]));
    CHECK(!order_child(last, parent->hwnd) && last_error == 1400);
    CHECK(order_child(last, 0) && child_relation(&window, 5) == last->hwnd &&
          child_relation(last, 2) == ids[0] && child_relation(first, 3) == last->hwnd);
    CHECK(deepest_client(22, 13) == last);
    last->klass = &system_classes[StaticClass - 1];
    CHECK(deepest_client(22, 13) == child_by_id(ids[ChildDepth]));
    CHECK(child_point(&window, 6ul << 32, 0) == last->hwnd);
    last->style |= 0x100;
    CHECK(deepest_client(22, 13) == last);
    last->klass = &system_classes[ButtonClass - 1];
    last->style = ChildStyle | 7;
    CHECK(deepest_client(22, 13) == child_by_id(ids[ChildDepth]));
    last->style = ChildStyle;
    last->klass = &parent_class;
    CHECK(order_child(last, ids[0]) && child_relation(first, 2) == last->hwnd);
    CHECK(order_child(last, 1) && child_relation(first, 1) == last->hwnd);
    first = child_by_id(ids[ChildDepth - 1]);
    retire_child(first);
    CHECK(!child_by_id(ids[ChildDepth - 1]));
    GuestWindow *replacement = create(&window, 1);
    CHECK(first == replacement && !child_by_id(ids[ChildDepth - 1]) &&
          !child_by_id(replacement->hwnd - ChildLimit));
    CHECK(collect_descendants(window.hwnd, list, 0) == ChildLimit);
    for (unsigned i = ChildLimit; i; i--)
        retire_child(child_by_id(list[i - 1]));
    CHECK(!child_count && !parent_class.windows && !new_child(&window, ClientLimit));
    child_serial = ChildSpan / (ClientLimit * ChildLimit) - 1;
    last = create(&window, ClientLimit - 1);
    CHECK(last->hwnd + ChildLimit == ChildBase + ChildSpan && !new_child(&window, 0) &&
          last_error == 8);
    retire_child(last);
}
// Malformed pointers and truncated templates never leave this process.
static void dialog_bounds(void) {
    // Ordinal EDIT and string BUTTON. The first record follows a padding word.
    u16 words[] = {0x80, 0x80c8, 0,   0,      2,   -4,     8,   120, 84, 0,  0,  'X',
                   0,    0,      0,   0x5001, 0,   0,      2,   3,   70, 14, 12, 0xffff,
                   0x81, 'A',    0,   0,      1,   0x5001, 0,   0,   9,  30, 70, 18,
                   31,   'B',    'u', 't',    't', 'o',    'n', 0,   0,  0};
    DialogTemplate box;
    UiStream input = {.data = (const u8 *)words};
    for (; input.length < sizeof words; input.length++)
        CHECK(!parse_dialog(input, &box) && last_error == 13);
    CHECK(parse_dialog(input, &box) && box.count == 2 && box.root.x == -4 &&
          box.root.title[0] == 'X');
    CHECK(box.children[0].klass->kind == EditClass && box.children[1].klass->kind == ButtonClass);
    CHECK(box.children[0].id == 12 && box.children[1].id == 31 &&
          box.children[1].style == 0x50010001);
    words[4] = ChildLimit + 1;
    CHECK(!parse_dialog(input, &box) && last_error == 8);
    words[4] = 2;
    words[0] = 0x40;
    CHECK(!parse_dialog(input, &box) && last_error == 50);
    words[0] = 0;
    words[24] = 0x84;
    CHECK(!parse_dialog(input, &box) && last_error == 1407);
    words[24] = 0x81;
    words[27] = 1;
    CHECK(!parse_dialog(input, &box) && last_error == 50);
    u16 ex[] = {1, 0xffff, 0, 0, 0, 0,      0, 0x80c8, 1,  0,  4, 100, 60,     0,    0, 0,
                0, 0,      0, 0, 0, 0x5001, 2, 3,      60, 14, 1, 7,   0xffff, 0x82, 0, 0};
    input = (UiStream){.data = (const u8 *)ex};
    for (; input.length < sizeof ex; input.length++)
        CHECK(!parse_dialog(input, &box) && last_error == 13);
    CHECK(parse_dialog(input, &box) && box.count == 1 && box.children[0].id == 0x70001);
    CHECK(box.children[0].klass->kind == StaticClass);
    ex[0] = 2;
    CHECK(!parse_dialog(input, &box) && last_error == 13);
    CHECK(!parse_dialog((UiStream){.base = ~3ul, .length = 64}, &box) && last_error == 87);
    CHECK(!parse_dialog((UiStream){.base = 3, .length = 64}, &box) && last_error == 87);
    CHECK(!parse_dialog((UiStream){.base = 4, .length = 64}, &box) && last_error == 998);
}
static void prefixes(void) {
    GuestWindow button = {.klass = system_classes + ButtonClass - 1, .title = u"はい(&Y) && &茶"};
    static const u16 shown[] = u"はい(Y) & 茶";
    u8 bytes[128];
    CHECK(control_label_bytes(&button, bytes) == sizeof shown - 2);
    for (unsigned i = 0; i < sizeof shown / 2 - 1; i++)
        CHECK(decode(bytes + 2 * i, 2) == shown[i]);
    CHECK(button.title[3] == '&');
    button.klass = system_classes + StaticClass - 1;
    CHECK(control_label_bytes(&button, bytes) == sizeof shown - 2);
    button.style = StaticNoPrefix;
    CHECK(control_label_bytes(&button, bytes) == sizeof u"はい(&Y) && &茶" - 2);
    CHECK(decode(bytes + 6, 2) == '&');
    button.style = 0;
    for (unsigned i = 0; i < 64; i++)
        button.title[i] = i < 63 ? 'a' : '&';
    CHECK(control_label_bytes(&button, bytes) == 126);
}
static void procedure_keys(void) {
    WindowClass c = {.proc = exe.va};
    u64 args[3] = {0, (u32)-24, exe.va + 4};
    WindowProcedure p;
    CHECK(!procedure_count);
    u64 key = class_property(&c, ApiGetClassLongPtrW, args, 1);
    CHECK(key != c.proc && key && procedure_count == 1);
    CHECK(key == class_property(&c, ApiGetClassLongPtrW, args, 1));
    CHECK(resolve_procedure(key, 1, &p) && p.address == c.proc && !p.ansi);
    CHECK(!resolve_procedure(key + 1, 1, &p) && last_error == 87);
    CHECK(!resolve_procedure(~0ul, 0, &p) && last_error == 87);
    CHECK(!resolve_procedure(0, 0, &p) && last_error == 87);
    u64 window_key = visible_procedure(exe.va, 0, 1, WindowQuery);
    u64 description = visible_procedure(exe.va, 0, 1, ClassDescription);
    CHECK(window_key != key && description != key && window_key != description);
    u64 replaced = class_property(&c, ApiSetClassLongPtrW, args, 1);
    CHECK(replaced && replaced != key && replaced != description && replaced != window_key);
    CHECK(resolve_procedure(replaced, 1, &p) && p.address == exe.va && !p.ansi);
    CHECK(c.ansi && c.proc == exe.va + 4);
    args[2] = key;
    CHECK(class_property(&c, ApiSetClassLongPtrW, args, 1) == exe.va + 4);
    CHECK(c.ansi && c.proc == exe.va);
    CHECK(class_property(&c, ApiGetClassLongPtrW, args, 1) == exe.va);
    // A procedure of a predefined control cannot become an arbitrary
    // application class callback, including through a saved identity.
    args[2] = visible_procedure(CONTROL_PROC(EditClass), 0, 1, WindowQuery);
    CHECK(!class_property(&c, ApiSetClassLongPtrW, args, 0) && last_error == 50);
    CHECK(c.ansi && c.proc == exe.va);
    c.ansi = 0;
    CHECK(procedure_count == 5);
    for (unsigned i = procedure_count; i < ProcedureLimit; i++)
        CHECK(visible_procedure(exe.va + 4 * i, 0, 1, WindowQuery) == PROCEDURE_KEY + i);
    CHECK(procedure_count == ProcedureLimit);
    c.proc = exe.va + 4;
    args[2] = exe.va;
    CHECK(!class_property(&c, ApiSetClassLongPtrW, args, 1) && last_error == 8);
    CHECK(!c.ansi && c.proc == exe.va + 4);
    CHECK(visible_procedure(exe.va, 0, 1, ClassQuery) == key);
    CHECK(visible_procedure(c.proc, 0, 0, WindowQuery) == c.proc);
}
static void partial_characters(void) {
    unsigned leads = 0;
    for (unsigned b = 0; b < 256; b++) {
        u64 byte = b;
        int status = ansi_character(CharSend, 1, 2, 0x102, &byte);
        if ((b >= 0x81 && b <= 0x9f) || (b >= 0xe0 && b <= 0xfc)) {
            leads++;
            CHECK(status == CharPending);
            byte = 0x7f; // invalid trail for every lead
            CHECK(ansi_character(CharSend, 1, 2, 0x102, &byte) == CharError && last_error == 1113);
        } else {
            CHECK(status == CharComplete);
            u32 trail = 0;
            CHECK(inspect_character(1, &byte, &trail) && byte == b && !trail);
        }
    }
    CHECK(leads == 60);
    for (running = 0; running < ThreadLimit; running++)
        for (unsigned path = 0; path < CharPathCount; path++) {
            u64 byte = 0x93;
            CHECK(ansi_character(path, 1, 2, 0x102, &byte) == CharPending);
            byte = 0x11223344;
            CHECK(ansi_character(path, 5, 0, 0x410, &byte) == CharComplete && byte == 0x11223344);
        }
    while (running) {
        running--;
        for (unsigned p = CharPathCount; p; p--) {
            u64 byte = 0xfa;
            CHECK(ansi_character(p - 1, 1, 2, 0x102, &byte) == CharComplete && byte == 0x65e5);
        }
    }
    for (unsigned i = 0; i < 3; i++) {
        u64 byte = 0x96;
        CHECK(ansi_character(CharDispatch, 1, 2, 0x102, &byte) == CharPending);
        byte = 0x7b;
        CHECK(ansi_character(CharDispatch, 1 + (i == 0), 2 + (i == 1), i == 2 ? WmSysChar : 0x102,
                             &byte) == CharError &&
              last_error == 1113);
    }
    u64 byte = 0x96;
    CHECK(ansi_character(CharPost, 1, 2, 0x102, &byte) == CharPending);
    CHECK(ansi_character(CharThreadPost, 1, 0, 0x102, &byte) == CharPending);
    cancel_partial_chars(1);
    byte = 0x7b;
    CHECK(ansi_character(CharPost, 1, 2, 0x102, &byte) == CharComplete && byte == 0x7b);
    CHECK(ansi_character(CharThreadPost, 1, 0, 0x102, &byte) == CharComplete && byte == 0x672c);
    u32 trail = 0;
    CHECK(inspect_character(1, &byte, &trail) && byte == 0x96 && trail == 0x7b);
    CHECK(!inspect_character(0, &byte, &trail) && last_error == 1113 && trail == 0x7b);
    CHECK(inspect_character(1, &byte, &trail) && byte == 0x7b && !trail);
    byte = 0xd800;
    CHECK(!inspect_character(1, &byte, &trail) && last_error == 1113);
    byte = 0x10041;
    CHECK(!inspect_character(1, &byte, &trail) && last_error == 1113);
    CHECK(ansi_character(CharSend, 1, 2, 0x102, &byte) == CharError && last_error == 50);
}
void boot(void) {
    partial_characters();
    prefixes();
    dialog_bounds();
    offsets();
    slots();
    predefined();
    numbers();
    family();
    procedure_keys();
    quit(0);
}
