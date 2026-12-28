// Only the operator-selected executable may be opened. Never ask a host
// shell to interpret a verb, path, argument, URI or registry command.
enum {
    KeepProcess = 0x40,
    ShellSync = 0x100,
    ShellQuiet = 0x400,
    ShellConsole = 0x8000,
    NoAssociation = 1155
};
typedef struct {
    u64 owner, verb, file, parameters, directory;
    u32 mask, show;
} Execute;
static unsigned shell_error(u32 code) {
    switch (code) {
    case 2:
    case 3:
    case 5:
    case 8:
        return code;
    case 14:
        return 8;
    case BadExe:
        return 11;
    case 32:
        return 26;
    case NoAssociation:
        return 31;
    case 267:
        return 3;
    default:
        return 5;
    }
}
static int open_verb(u64 address, int wide) {
    if (!address)
        return 1;
    static const u16 open[] = u"open", elevate[] = u"runas";
    u8 text[128];
    unsigned bytes;
    if (!guest_text(&address, wide, text, sizeof text, &bytes))
        return 0;
    if (!bytes || !env_order(text, bytes, (const u8 *)open, sizeof open - 2))
        return 1;
    if (!env_order(text, bytes, (const u8 *)elevate, sizeof elevate - 2))
        return error(5);
    return error(NoAssociation);
}
static void close_completion(u32 handle) {
    Message close = {.op = CloseObject, .value = handle};
    if (!rpc(&close))
        fail("release launched process handle", handle);
}
static int shell_target(u64 file_name, int wide) {
    if (!file_name)
        return error(2);
    u8 raw[2 * ImageUnits];
    unsigned n;
    if (!guest_text(&file_name, wide, raw, sizeof raw - 2, &n))
        return 0;
    if (!n)
        return error(2);
    static const u16 extension[] = u".exe";
    if (n < 10 || env_order(raw + n - 8, 8, (const u8 *)extension, 8))
        return error(NoAssociation);
    if (!child_mode || process_slot())
        return error(5);
    if (child_image(raw, n))
        return 1;
    ResolvedPath path;
    if (!resolve_counted(raw, n, 0, &path))
        return 0;
    if (path.trailing || !path.relative.ch[0])
        return error(2);
    _Static_assert(PathUnits <= ImageUnits, "normalized executable path");
    n = full_path(&path.relative, 0, raw);
    return child_image(raw, n * 2) || error(2);
}
static u32 shell_run(Execute args, int wide, u32 *keep) {
    if (args.mask & ~(KeepProcess | ShellSync | ShellQuiet | ShellConsole))
        return error(50);
    if (args.owner)
        return error(50);
    if (args.show > 11)
        return error(87);
    if (!open_verb(args.verb, wide) || !shell_target(args.file, wide))
        return 0;
    const GuestImage *image = image_paths + 1;
    Message m = {.op = Launch, .a = 2 * image->length, .inherit = process_error_mode};
    memcpy(m.data, image->path, m.a);
    // Parameter text is an opaque Windows suffix. Only the target's
    // canonical path is quoted. Keep the separator for an empty suffix.
    u8 *line = m.data + m.a;
    encode(line, 2, '"');
    memcpy(line + 2, image->path, m.a);
    encode(line + 2 + m.a, 2, '"');
    encode(line + 4 + m.a, 2, ' ');
    unsigned prefix = m.a + 6, extra = 0;
    _Static_assert(ImageUnits + 3 <= CommandUnits, "quoted executable");
    if (args.parameters &&
        !guest_text(&args.parameters, wide, line + prefix, 2 * CommandUnits - 2 - prefix, &extra))
        return 0;
    m.n = m.a + prefix + extra;
    u8 si[104] = {0};
    unsigned flags = args.show == 10 ? 0 : StartShow;
    encode(si + 64, 2, args.show);
    if (!finish_launch(&m, 0, 0, args.directory, wide, si, flags))
        return 0;
    close_completion(m.b);
    if (args.mask & KeepProcess)
        *keep = m.a;
    else
        close_completion(m.a);
    // hInstApp is an opaque legacy result. It is not a process handle.
    return 0x53000000u | m.c;
}
static u64 execute_api(unsigned id, const u64 *a) {
    int wide = id == ApiShellExecuteW || id == ApiShellExecuteExW;
    int ex = id == ApiShellExecuteExW || id == ApiShellExecuteExA;
    Execute args;
    if (ex) {
        if (!a[0] || load(a[0], 4) != 112)
            return error(87);
        access_at(a[0], 112, R);
        access_at(a[0] + 56, 8, W);
        access_at(a[0] + 104, 8, W);
        args = (Execute){.mask = load(a[0] + 4, 4),
                         .owner = load(a[0] + 8, 8),
                         .verb = load(a[0] + 16, 8),
                         .file = load(a[0] + 24, 8),
                         .parameters = load(a[0] + 32, 8),
                         .directory = load(a[0] + 40, 8),
                         .show = load(a[0] + 48, 4)};
    } else {
        args = (Execute){.owner = a[0],
                         .verb = a[1],
                         .file = a[2],
                         .parameters = a[3],
                         .directory = a[4],
                         .show = a[5]};
    }
    u32 handle = 0, result = shell_run(args, wide, &handle);
    u32 legacy = result ? result : shell_error(last_error);
    if (!ex)
        return legacy;
    save(a[0] + 56, 8, legacy);
    save(a[0] + 104, 8, handle);
    return !!result;
}
