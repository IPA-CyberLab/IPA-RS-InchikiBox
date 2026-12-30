// A Shell Link has a single COM identity and reference count, even when
// its interfaces have different vtables. No target is opened or resolved.
#include "shellread.h"
enum { ShellWideFace, ShellStreamFace, ShellAnsiFace, ShellFileFace, ShellFaces };
typedef struct {
    ShellLinkValues values;
    Name current;
    unsigned refs, dirty, save_pending, object[ShellFaces];
} ShellLinkObject;
_Static_assert(sizeof(ShellLinkObject) <= Page, "one private page per shortcut");
static unsigned link_interface(u64 iid) {
    u64 first = load(iid, 8), last = load(iid + 8, 8);
    if (last != 0x46000000000000c0ul)
        return ShellFaces;
    if (!first || first == 0x214f9) // IUnknown, IShellLinkW
        return ShellWideFace;
    if (first == 0x214ee) // IShellLinkA
        return ShellAnsiFace;
    if (first == 0x10b) // IPersistFile
        return ShellFileFace;
    if (first == 0x109 || first == 0x10c) // IPersistStream, IPersist
        return ShellStreamFace;
    return ShellFaces;
}
static void link_drop_faces(ShellLinkObject *link, unsigned count, unsigned index) {
    for (unsigned i = 0; i < count; i++)
        com_forget(com_objects + link->object[i]);
    worker_span_size(index, 0, 0);
}
static u32 link_create(u64 iid, u64 out) {
    unsigned face = link_interface(iid);
    if (face == ShellFaces)
        return ComNoInterface;
    unsigned index = MemoryStreams;
    while (index < WorkerSpans && worker_spans[index].committed)
        index++;
    if (index == WorkerSpans || !worker_span_size(index, sizeof(ShellLinkObject), 0))
        return ComNoMemory;
    ShellLinkObject *link = (ShellLinkObject *)worker_span_data(index);
    memset(link, 0, sizeof(*link));
    link->values.show = 1;
    link->refs = 1;
    const unsigned kinds[ShellFaces] = {ShellLinkWideKind, PersistStreamKind, ShellLinkAnsiKind,
                                        PersistFileKind};
    for (unsigned i = 0; i < ShellFaces; i++) {
        ComObject *o = com_allocate(kinds[i]);
        if (!o) {
            link_drop_faces(link, i, index);
            return ComNoMemory;
        }
        link->object[i] = o - com_objects;
        o->principal = index;
    }
    save(out, 8, com_address(com_objects + link->object[face]));
    return 0;
}
static u32 link_load_stream(ShellLinkObject *link, u64 source) {
    ComObject *o = memory_stream_at(source);
    if (!o)
        return source ? ComNotImplemented : ComPointer;
    unsigned index = o->principal, *cursor = memory_position(o);
    unsigned limit = stream_backing[index].bytes;
    if (*cursor >= limit)
        return ComFailed;
    unsigned n = shell_link_read(&link->values, worker_span_data(index) + *cursor, limit - *cursor);
    if (!n)
        return ComFailed;
    *cursor += n;
    link->dirty = 0;
    return 0;
}
static u32 link_text(int wide, const ShellPart *part, u64 dest, u32 capacity) {
    if (!dest)
        return ComPointer;
    if (!capacity || capacity > 0x7fffffff)
        return ComArgument;
    unsigned n = part ? part->length : 0;
    if (!wide) {
        u8 out[520];
        unsigned pos = 0;
        for (unsigned i = 0; i < n;) {
            unsigned used;
            u32 ch = decode_utf16((const u8 *)(part->text + i), n - i, &used);
            u8 raw[2];
            unsigned width = encode_sjis(ch, raw);
            if (!width) {
                raw[0] = '?';
                width = 1;
            }
            if (pos + width >= capacity)
                break;
            memcpy(out + pos, raw, width);
            pos += width;
            i += used;
        }
        out[pos] = 0;
        memcpy(access_at(dest, pos + 1, W), out, pos + 1);
        return 0;
    }
    if (n >= capacity)
        n = capacity - 1;
    u8 *p = access_at(dest, (n + 1) * 2, W);
    if (n)
        memcpy(p, part->text, n * 2);
    encode(p + n * 2, 2, 0);
    return 0;
}
static u32 link_get(const ShellLinkValues *v, int wide, unsigned slot, const u64 *a) {
    if (slot == 3) {
        unsigned flags = a[4];
        if (a[3] || (flags & ~4u))
            return ComNotImplemented;
        int path = flags ? v->raw : v->preferred;
        u32 result = link_text(wide, path ? &v->part[LinkPath] : 0, a[1], a[2]);
        return result ? result : !path;
    }
    if (slot == 6 || slot == 8 || slot == 10)
        return link_text(wide, &v->part[LinkDescription + (slot - 6) / 2], a[1], a[2]);
    if (slot == 12 || slot == 14) {
        if (!a[1])
            return ComPointer;
        save(a[1], slot == 12 ? 2 : 4, slot == 12 ? v->hotkey : v->show);
        return 0;
    }
    if (slot == 16) {
        if (!a[3])
            return ComPointer;
        u32 result = link_text(wide, &v->part[LinkIcon], a[1], a[2]);
        if (!result)
            save(a[3], 4, v->icon_index);
        return result;
    }
    return ComNotImplemented;
}
// The maximum is 3784 bytes: fixed header, local LinkInfo with an ASCII
// and a wide path, four counted wide strings, one environment block and
// the final zero. Only the writer's canonical variant supports edits.
enum { ShellLinkMax = 76 + 59 + 259 * 3 + 4 * 520 + 788 + 4 };
static unsigned link_serialize(const ShellLinkValues *v, u8 *dest) {
    if (!v->raw || !v->preferred)
        return 0;
    LocalShortcut image = {.target = shell_part_view(&v->part[LinkPath]),
                           .description = shell_part_view(&v->part[LinkDescription]),
                           .working = shell_part_view(&v->part[LinkWorking]),
                           .arguments = shell_part_view(&v->part[LinkArguments]),
                           .icon = shell_part_view(&v->part[LinkIcon]),
                           .show = v->show,
                           .hotkey = v->hotkey,
                           .icon_index = v->icon_index,
                           .size = v->size,
                           .serial = v->serial};
    return shortcut_write(dest, ShellLinkMax, &image);
}
static u32 link_save_stream(ShellLinkObject *link, u64 target, int clear, int size_only) {
    if (!target)
        return ComPointer;
    u8 temp[ShellLinkMax];
    unsigned bytes = link_serialize(&link->values, temp);
    if (!bytes)
        return ComFailed;
    if (size_only) {
        save(target, 8, bytes);
        return 0;
    }
    ComObject *o = memory_stream_at(target);
    if (!o)
        return ComNotImplemented;
    u32 err = memory_write_room(o, bytes);
    if (err)
        return err;
    unsigned *pos = memory_position(o);
    memcpy(worker_span_data(o->principal) + *pos, temp, bytes);
    *pos += bytes;
    if (clear)
        link->dirty = 0;
    return 0;
}
static u32 link_set(ShellLinkObject *link, int wide, unsigned slot, const u64 *a) {
    ShellLinkValues *v = &link->values;
    if (slot == 13)
        v->hotkey = (u16)a[1];
    else if (slot == 15) {
        u32 show = a[1];
        if (show != 1 && show != 3 && show != 7)
            return ComArgument;
        v->show = show;
    } else {
        unsigned field;
        if (slot == 7 || slot == 9 || slot == 11)
            field = LinkDescription + (slot - 7) / 2;
        else if (slot == 17)
            field = LinkIcon;
        else if (slot == 20)
            field = LinkPath;
        else
            return ComNotImplemented;
        ShellPart value = {0};
        unsigned n;
        u64 address = a[1];
        if (!address)
            return ComPointer;
        if (!guest_text(&address, wide, (u8 *)value.text, sizeof value.text - 2, &n))
            return com_from_win32(last_error);
        value.length = n / 2;
        int path = field == LinkPath || field == LinkWorking || field == LinkIcon;
        if ((n || field == LinkPath) && !shortcut_string(shell_part_view(&value), path))
            return ComArgument;
        if (field == LinkPath) {
            for (unsigned i = 0; i < value.length; i++)
                if (value.text[i] > 0x7e || value.text[i] == '%')
                    return ComNotImplemented;
            // A new target cannot inherit the cached file metadata of the old one.
            v->size = v->serial = 0;
            v->preferred = v->raw = 1;
        } else if (field == LinkIcon) {
            if (!n && (u32)a[2])
                return ComArgument;
            v->icon_index = a[2];
        }
        v->part[field] = value;
    }
    link->dirty = 1;
    return 0;
}
#include "linkfile.h"
static u32 link_method(ComObject *o, unsigned slot, const u64 *a) {
    unsigned index = o->principal;
    ShellLinkObject *link = (ShellLinkObject *)worker_span_data(index);
    if (slot == 0 || slot == 1) {
        unsigned face = 0;
        if (!slot) {
            if (!a[1] || !a[2])
                return ComPointer;
            face = link_interface(a[1]);
            save(a[2], 8, 0);
            if (face == ShellFaces)
                return ComNoInterface;
        }
        if (link->refs == ~0u)
            return ComNoMemory;
        link->refs++;
        if (slot)
            return link->refs;
        save(a[2], 8, com_address(com_objects + link->object[face]));
        return 0;
    }
    if (slot == 2) {
        unsigned left = --link->refs;
        if (!left)
            link_drop_faces(link, ShellFaces, index);
        return left;
    }
    if (o->kind == PersistStreamKind || o->kind == PersistFileKind) {
        if (slot == 3) {
            if (!a[1])
                return ComPointer;
            save(a[1], 8, 0x21401);
            save(a[1] + 8, 8, 0x46000000000000c0ul);
            return 0;
        }
        if (slot == 4)
            return !link->dirty;
        if (o->kind == PersistFileKind)
            return link_file_call(link, slot, a);
        if (slot == 5)
            return link_load_stream(link, a[1]);
        if (slot == 6 || slot == 7)
            return link_save_stream(link, a[1], (u32)a[2], slot == 7);
        return ComNotImplemented;
    }
    if ((slot >= 7 && slot <= 17 && (slot & 1)) || slot == 20)
        return link_set(link, o->kind == ShellLinkWideKind, slot, a);
    return link_get(&link->values, o->kind == ShellLinkWideKind, slot, a);
}
