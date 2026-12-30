// All class and callback values here live in a single interpreter process.
// A registered procedure changes the initial procedure of future windows.
// Individual windows keep their own procedure and their own extra bytes.
#include "syscolors.h"
enum { ClassLimit = 32, ClassExtraLimit = 256, WindowExtraLimit = 256 };
enum { AppClass, ButtonClass, StaticClass, EditClass, ListClass, ComboClass, DialogClass };
enum { DialogAtom = 0x8002, DialogWindowBytes = 30 };
typedef struct {
    u64 instance, proc, menu, background;
    u32 style, atom, windows, kind, ansi;
    unsigned class_bytes, window_bytes;
    u16 name[64];
    u8 extra[ClassExtraLimit];
} WindowClass;
static WindowClass window_classes[ClassLimit];
enum { ClassMenuBytes = 128 };
_Static_assert(ClassMenuBytes *ClassLimit == Page, "one page for copied menu names");
static u8 class_menu_storage[Page];
static unsigned next_class_atom = 0xc001;
// These identities are guest-only. The saved procedure token can be passed
// to CallWindowProcW on a control of the same class. It is not executable.
#define CONTROL_PROC(kind) (LANGUAGE_GATE + GateStride * (kind))
#define SYSTEM_CURSOR (CONTROL_PROC(DialogClass + 1))
static WindowClass system_classes[] = {{.kind = ButtonClass,
                                        .instance = SYSTEM_START + User32 * SystemSpan,
                                        .style = 0x8b,
                                        .window_bytes = 8,
                                        .name = {'B', 'u', 't', 't', 'o', 'n'},
                                        .atom = 0xb001,
                                        .proc = CONTROL_PROC(ButtonClass)},
                                       {.kind = StaticClass,
                                        .instance = SYSTEM_START + User32 * SystemSpan,
                                        .style = 0x88,
                                        .window_bytes = 8,
                                        .name = {'S', 't', 'a', 't', 'i', 'c'},
                                        .atom = 0xb002,
                                        .proc = CONTROL_PROC(StaticClass)},
                                       {.kind = EditClass,
                                        .instance = SYSTEM_START + User32 * SystemSpan,
                                        .style = 0x88,
                                        .window_bytes = 8,
                                        .name = {'E', 'd', 'i', 't'},
                                        .atom = 0xb003,
                                        .proc = CONTROL_PROC(EditClass)},
                                       {.kind = ListClass,
                                        .instance = SYSTEM_START + User32 * SystemSpan,
                                        .style = 0x88,
                                        .window_bytes = 8,
                                        .name = {'L', 'i', 's', 't', 'B', 'o', 'x'},
                                        .atom = 0xb004,
                                        .proc = CONTROL_PROC(ListClass)},
                                       {.kind = ComboClass,
                                        .instance = SYSTEM_START + User32 * SystemSpan,
                                        .style = 0x8b,
                                        .window_bytes = 8,
                                        .name = {'C', 'o', 'm', 'b', 'o', 'B', 'o', 'x'},
                                        .atom = 0xb005,
                                        .proc = CONTROL_PROC(ComboClass)},
                                       {.kind = DialogClass,
                                        .instance = SYSTEM_START + User32 * SystemSpan,
                                        .style = 0x808,
                                        .window_bytes = DialogWindowBytes,
                                        .name = {'#', '3', '2', '7', '7', '0'},
                                        .atom = DialogAtom,
                                        .proc = CONTROL_PROC(DialogClass)}};
enum { SystemClassCount = sizeof system_classes / sizeof system_classes[0] };
static int control_procedure(u64 proc) {
    for (unsigned i = 0; i < SystemClassCount; i++)
        if (proc == system_classes[i].proc)
            return system_classes[i].kind;
    return AppClass;
}

static int class_name(u16 *s, u64 ptr) {
    if (ptr < 65536)
        return 0;
    for (unsigned i = 0; i < 64; i++) {
        s[i] = load(ptr + 2 * i, 2);
        if (!s[i])
            return i != 0;
    }
    return 0;
}
static int class_equals(const u16 *x, const u16 *y) {
    for (unsigned i = 0; i < 64; i++) {
        if (x[i] != y[i] && ascii_lower_unit(x[i]) != ascii_lower_unit(y[i]))
            return 0;
        if (!x[i])
            return 1;
    }
    return 0;
}
static WindowClass *class_by_atom(u64 atom) {
    if (!atom || atom > 65535)
        return 0;
    for (unsigned i = 0; i < ClassLimit; i++)
        if (window_classes[i].atom == atom)
            return window_classes + i;
    for (unsigned i = 0; i < SystemClassCount; i++)
        if (system_classes[i].atom == atom)
            return system_classes + i;
    return 0;
}
static WindowClass *find_class(u64 name, u64 instance) {
    if (name < 65536) {
        WindowClass *c = class_by_atom(name);
        return c && (c->kind || c->instance == instance) ? c : 0;
    }
    u16 key[64];
    if (!class_name(key, name))
        return 0;
    for (unsigned i = 0; i < ClassLimit; i++) {
        WindowClass *c = window_classes + i;
        if (c->atom && c->instance == instance && class_equals(key, c->name))
            return c;
    }
    for (unsigned i = 0; i < SystemClassCount; i++)
        if (class_equals(key, system_classes[i].name))
            return system_classes + i;
    return 0;
}
static int window_callback(u64 proc) {
    if (!proc || (arm && (proc & 3)))
        return error(87);
    access_at(proc, arm ? 4 : 1, X);
    return 1;
}
#include "windowproc.h"
static u64 register_class(u64 addr, int extended, unsigned ansi) {
    if (!addr)
        return error(87);
    u8 raw[80];
    unsigned n = extended ? 80 : 72;
    memcpy(raw, access_at(addr, n, R), n);
    if (extended && decode(raw, 4) != 80)
        return error(87);
    WindowClass candidate = {0};
    candidate.background = decode(raw + 48, 8);
    candidate.style = decode(raw + (extended ? 4 : 0), 4);
    candidate.proc = decode(raw + 8, 8);
    candidate.class_bytes = decode(raw + 16, 4);
    candidate.window_bytes = decode(raw + 20, 4);
    candidate.instance = decode(raw + 24, 8);
    if (!candidate.instance)
        candidate.instance = exe.va;
    if ((int)candidate.class_bytes < 0 || (int)candidate.window_bytes < 0)
        return error(87);
    if (candidate.class_bytes > ClassExtraLimit || candidate.window_bytes > WindowExtraLimit)
        return error(8);
    if (candidate.style & ~3u || decode(raw + 32, 8) || decode(raw + 40, 8) ||
        (candidate.background && !system_paint(candidate.background - 1)) ||
        (extended && decode(raw + 72, 8)))
        return error(50);
    if (!class_name(candidate.name, decode(raw + 64, 8)))
        return error(87);
    WindowClass *spot = 0;
    for (unsigned i = 0; i < ClassLimit; i++) {
        WindowClass *c = window_classes + i;
        if (!c->atom) {
            if (!spot)
                spot = c;
        } else if (c->instance == candidate.instance && class_equals(c->name, candidate.name))
            return error(1410);
    }
    if (!spot || next_class_atom > 65535)
        return error(8);
    WindowProcedure first;
    if (!resolve_procedure(candidate.proc, ansi, &first))
        return 0;
    if (control_procedure(first.address))
        return error(50);
    candidate.proc = first.address;
    candidate.ansi = first.ansi;
    candidate.menu = decode(raw + 56, 8);
    if (candidate.menu > 65535) {
        u16 text[ClassMenuBytes / 2] = {0};
        if (!class_name(text, candidate.menu))
            return error(87);
        unsigned offset = (spot - window_classes) * ClassMenuBytes;
        class_menu_page = class_menu_storage;
        for (unsigned i = 0; i < ClassMenuBytes / 2; i++)
            encode(class_menu_page + offset + 2 * i, 2, text[i]);
        candidate.menu = CLASS_MENUS + offset;
    }
    candidate.atom = next_class_atom++;
    *spot = candidate;
    return spot->atom;
}
static u64 unregister_class(u64 name, u64 instance) {
    WindowClass *c = find_class(name, instance);
    if (!c || c->kind)
        return error(name && name < 65536 && !class_by_atom(name) ? 6 : 1411);
    if (c->windows)
        return error(1412);
    if (c->menu > 65535)
        memset(class_menu_page + (c->menu - CLASS_MENUS), 0, ClassMenuBytes);
    memset(c, 0, sizeof *c);
    return 1;
}
static u64 class_info(const u64 *args, int extended, unsigned ansi) {
    WindowClass *c = find_class(args[1], args[0]);
    if (!c)
        return error(args[1] && args[1] < 65536 && !class_by_atom(args[1]) ? 6 : 1411);
    if (!args[2])
        return error(87);
    u64 proc = visible_procedure(c->proc, c->ansi, ansi, ClassDescription);
    if (!proc)
        return 0;
    u32 n = extended ? 80 : 72;
    u8 *dst = access_at(args[2], n, W);
    // cbSize belongs to the caller and stays intact even when it differs
    // from the structure size. The output must still fit the entire ABI.
    memset(dst + (extended ? 4 : 0), 0, n - (extended ? 4 : 0));
    encode(dst + (extended ? 4 : 0), 4, c->style);
    encode(dst + 8, 8, proc);
    encode(dst + 16, 4, c->class_bytes);
    encode(dst + 20, 4, c->window_bytes);
    encode(dst + 24, 8, c->kind ? (args[0] == c->instance ? 0 : args[0]) : c->instance);
    if (c->kind)
        encode(dst + 40, 8, SYSTEM_CURSOR);
    encode(dst + 48, 8, c->background);
    encode(dst + 56, 8, c->menu);
    encode(dst + 64, 8, args[1]);
    return c->atom;
}
static u64 extra_value(u8 *bytes, unsigned length, unsigned offset, unsigned width, int write,
                       u64 value) {
    // nIndex is a byte offset. Unaligned, overlapping reads are meaningful.
    if (offset > length || width > length - offset)
        return error(1413);
    u64 previous = decode(bytes + offset, width);
    if (write)
        encode(bytes + offset, width, value);
    return previous;
}
static u64 class_property(WindowClass *c, unsigned id, const u64 *a, unsigned ansi) {
    int write = id == ApiSetClassLongW || id == ApiSetClassLongPtrW;
    if (c->kind && write)
        return error(50);
    int wide = id == ApiGetClassLongPtrW || id == ApiSetClassLongPtrW;
    int key = a[1];
    if (key >= 0)
        return extra_value(c->extra, c->class_bytes, key, wide ? 8 : 4, write, a[2]);
    u64 value;
    switch (key) {
    case -26:
        // GCL_STYLE exposes CS_GLOBALCLASS on predefined classes.
        // GetClassInfo(Ex)W returns their public style without that bit.
        value = c->style | (c->kind ? 0x4000 : 0);
        if (write) {
            if ((u32)a[2] & ~3u)
                return error(50);
            c->style = a[2];
        }
        break;
    case -24:
        if (!wide)
            return error(1413);
        if (!write)
            return visible_procedure(c->proc, c->ansi, ansi, ClassQuery);
        {
            WindowProcedure next;
            if (!resolve_procedure(a[2], ansi, &next))
                return 0;
            if (control_procedure(next.address))
                return error(50);
            value = visible_procedure(c->proc, c->ansi, ansi, ClassUpdate);
            if (!value)
                return 0;
            c->proc = next.address;
            // SetClassLongPtr selects the encoding of the new class
            // entry. Existing windows keep their own procedure.
            c->ansi = ansi;
        }
        break;
    case -18:
        value = c->window_bytes;
        if (write) {
            if ((int)a[2] < 0)
                return error(87);
            if ((u32)a[2] > WindowExtraLimit)
                return error(8);
            c->window_bytes = (u32)a[2];
        }
        break;
    case -32:
    case -20:
        if (write)
            return error(87);
        value = key == -32 ? c->atom : c->class_bytes;
        break;
    case -16:
    case -14:
    case -12:
    case -10:
    case -8:
    case -34:
        if (!wide)
            return error(1413);
        if (write)
            return error(50);
        value = key == -16                     ? c->instance
                : key == -8 && c->menu > 65535 ? c->menu
                : key == -10                   ? c->background
                : key == -12 && c->kind        ? SYSTEM_CURSOR
                                               : 0;
        break;
    default:
        return error(1413);
    }
    return wide ? value : (u32)value;
}
