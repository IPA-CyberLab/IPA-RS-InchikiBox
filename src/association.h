// A registration names an existing, operator-selected guest program. It
// cannot select a host command or make a new PE on the volume executable.
#include "shortcutopen.h"
typedef struct {
    u8 text[2 * ImageUnits];
    unsigned bytes;
    unsigned link_show, has_folder;
    Name folder;
} ShellDocument;

// For the default open action, read a link once. Never follow another
// link, search for a moved target, or consult the host's associations.
static int shell_shortcut(const Name *name, ShellDocument *doc, unsigned *slot) {
    ShellLinkValues link;
    u32 status = read_shortcut(name, disk_access(0x80000000), 1, &link);
    if (status)
        return error(status);
    const ShellPart *target = &link.part[LinkPath];
    static const u16 exe[] = u".exe";
    if (target->length < 5 ||
        env_order((const u8 *)(target->text + target->length - 4), 8, (const u8 *)exe, 8))
        return error(NoAssociation);
    *slot = child_image((const u8 *)target->text, target->length * 2);
    if (!*slot || image_paths[*slot].length != target->length)
        return error(2);
    const ShellPart *folder = &link.part[LinkWorking];
    if (folder->length) {
        ResolvedPath path;
        if (!resolve_counted((const u8 *)folder->text, folder->length * 2, 0, &path))
            return 0;
        if (path.form != DosPath)
            return error(267);
        doc->folder = path.relative;
        doc->has_folder = 1;
    }
    const ShellPart *args = &link.part[LinkArguments];
    _Static_assert(sizeof args->text <= sizeof doc->text, "counted link arguments");
    doc->bytes = args->length * 2;
    memcpy(doc->text, args->text, doc->bytes);
    doc->link_show = link.show;
    return 1;
}

// Read the default REG_SZ below HKCU\Software\Classes. Use the ordinary
// virtual registry access checks. No handles survive this call.
enum { ClassDefault, ClassCommand, ClassClsid };
static int class_lookup(const u8 *part, unsigned n, int field, u8 *text, unsigned *size,
                        int *missing) {
    if (missing)
        *missing = 0;
    static const u16 prefix[] = u"Software\\Classes\\", command[] = u"\\shell\\open\\command",
                     clsid[] = u"\\CLSID";
    if (field < 0 || field > ClassClsid)
        return error(NoAssociation);
    const u16 *suffix = field == ClassClsid ? clsid : command;
    unsigned start = sizeof prefix - 2;
    unsigned end = field == ClassClsid     ? sizeof clsid - 2
                   : field == ClassCommand ? sizeof command - 2
                                           : 0;
    if (!n || (n & 1) || n >= 2 * NameUnits - start - end)
        return error(NoAssociation);
    // Extension and ProgID must each occupy just one registry component.
    for (unsigned i = 0; i < n; i += 2) {
        unsigned c = decode(part + i, 2);
        if (c <= 32 || c == '\\' || c == '/' || c == ':' || c == '"')
            return error(NoAssociation);
    }
    Message m = {.op = OpenKey, .value = USER_HIVE, .a = KeyQuery};
    memcpy(m.data, prefix, start);
    memcpy(m.data + start, part, n);
    memcpy(m.data + start + n, suffix, end);
    m.n = m.b = start + n + end;
    unsigned status = rpc(&m);
    if (!status) {
        unsigned key = m.a;
        m = (Message){.op = ReadValueInfo, .value = key};
        status = value_info(&m);
        Message close = {.op = CloseKey, .value = key};
        if (rpc(&close))
            fail("close association key", key);
    }
    if (status == 2 || status == 3) {
        if (missing)
            *missing = 1;
        return error(NoAssociation);
    }
    if (status)
        return error(status);
    if (m.a != 1 || m.b || (m.n & 1) || m.n < 4 || m.n > ValueBytes || decode(m.data + m.n - 2, 2))
        return error(13);
    for (unsigned i = 0; i + 2 < m.n; i += 2)
        if (!decode(m.data + i, 2))
            return error(13);
    *size = m.n - 2;
    memcpy(text, m.data, *size);
    return 1;
}

static int class_default(const u8 *part, unsigned n, int command, u8 *text, unsigned *size) {
    return class_lookup(part, n, command, text, size, 0);
}

// Keep lookup and execution on the same validated command grammar. An
// informational query never issues a process handle or authorizes a launch.
static int approved_command(const u8 *id, unsigned id_size, u8 *value, unsigned *size,
                            unsigned *slot) {
    unsigned bytes;
    if (!class_default(id, id_size, 1, value, &bytes))
        return 0;
    // The accepted template is exactly "absolute program path" "%1".
    // Compare the full path. Do not parse a shell language, interpolate
    // environment variables or pass the registered text to CreateProcess.
    static const u16 argument[] = u"\" \"%1\"";
    unsigned tail = sizeof argument - 2;
    if (bytes <= tail + 2 || decode(value, 2) != '"' ||
        env_order(value + bytes - tail, tail, (const u8 *)argument, tail))
        return error(50);
    unsigned program = bytes - 2 - tail;
    *slot = child_image(value + 2, program);
    if (!child_mode || process_slot() || !*slot || program != 2 * image_paths[*slot].length)
        return error(5);
    *size = bytes;
    return 1;
}
static int document_handler(const Name *name, unsigned *slot) {
    unsigned length = units(name), dot = length;
    while (dot && name->ch[dot - 1] != '.' && name->ch[dot - 1] != '\\')
        --dot;
    if (!dot || dot == length || name->ch[dot - 1] != '.')
        return error(NoAssociation);
    u8 value[ValueBytes];
    unsigned bytes;
    return class_default((const u8 *)(name->ch + dot - 1), 2 * (length - dot + 1), 0, value,
                         &bytes) &&
           approved_command(value, bytes, value, &bytes, slot);
}

static int shell_path(const u8 *raw, unsigned bytes, u64 directory, int wide, ResolvedPath *path) {
    Name base = process_directory;
    if (directory) {
        ResolvedPath dir;
        if (!resolve_path(directory, wide, 0, &dir))
            return 0;
        base = dir.relative;
        if (base.ch[0]) {
            Message m = {.op = AttributesDisk};
            put_path(&m, &base);
            u32 attrs = rpc(&m);
            if (attrs == 0xffffffffu || !(attrs & 16))
                return error(267);
        }
    }
    if (!resolve_from(raw, bytes, 0, &base, path))
        return 0;
    if (path->trailing || !path->relative.ch[0])
        return error(2);
    return 1;
}

static int shell_target(u64 file_name, u64 directory, int wide, int lookup, ShellDocument *doc,
                        unsigned *slot) {
    if (!file_name)
        return error(2);
    u8 raw[2 * ImageUnits];
    unsigned n;
    if (!guest_text(&file_name, wide, raw, sizeof raw - 2, &n))
        return 0;
    if (!n)
        return error(2);
    unsigned self = process_slot();
    int allowed = child_mode && !self;
    static const u16 extension[] = u".exe";
    int program = n >= 10 && !env_order(raw + n - 8, 8, (const u8 *)extension, 8);
    if (lookup && program && n == 2 * image_paths[self].length &&
        !env_order(raw, n, (const u8 *)image_paths[self].path, n)) {
        *slot = self;
        return 1;
    }
    if (!allowed)
        return error(lookup && program ? 2 : 5);
    if (program && (*slot = child_image(raw, n)))
        return 1;
    // Do not treat URI schemes as drive designators or file associations.
    for (unsigned i = 0; i < n; i += 2)
        if (i != 2 && decode(raw + i, 2) == ':')
            return error(NoAssociation);
    ResolvedPath path;
    // Resolve an explicit program relative to the caller, as with
    // CreateProcess. Its lpDirectory is the child's new working directory.
    // A document lookup may supply a search directory for the file.
    if (!shell_path(raw, n, program && !lookup ? 0 : directory, wide, &path))
        return 0;
    if (program) {
        _Static_assert(PathUnits <= ImageUnits, "normalized executable path");
        unsigned length = full_path(&path.relative, 0, raw);
        *slot = child_image(raw, length * 2);
        return *slot || error(2);
    }
    static const u16 shortcut[] = u".lnk";
    unsigned size = units(&path.relative);
    if (!lookup && size > 4 &&
        !env_order((const u8 *)(path.relative.ch + size - 4), 8, (const u8 *)shortcut, 8))
        return shell_shortcut(&path.relative, doc, slot);
    if (!lookup && !document_handler(&path.relative, slot))
        return 0;
    Message m = {.op = AttributesDisk};
    put_path(&m, &path.relative);
    u32 attrs = rpc(&m);
    if (attrs == 0xffffffffu)
        return 0;
    if (attrs & 16)
        return error(5);
    if (lookup && !document_handler(&path.relative, slot))
        return 0;
    doc->bytes = 2 * full_path(&path.relative, 0, doc->text);
    return 1;
}

// FindExecutable's success value remains authoritative. In direct EXE
// lookups our reference shells leave a different thread error after the
// first resolution. Track that effect without caching the approved path.
static int resolved_program;
static u64 find_executable(const u64 *a, int wide) {
    unsigned slot;
    ShellDocument doc = {0};
    if (!a[2]) {
        error(87);
        return shell_error(last_error);
    }
    if (!shell_target(a[0], a[1], wide, 1, &doc, &slot))
        return shell_error(last_error);
    const GuestImage *image = image_paths + slot;
    unsigned count =
        text_result((const u8 *)image->path, 2 * image->length, wide, a[2], ImageUnits, 0);
    if (count > ImageUnits) {
        error(206);
        return shell_error(last_error);
    }
    if (!doc.bytes) {
        last_error = resolved_program ? 2 : 0;
        resolved_program = 1;
    }
    return 0x53000000u | guest_pid(slot);
}
