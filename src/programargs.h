// Image lengths and digests always come from the launcher. Never parse
// a digest in an MSI row or a worker request as permission to execute.
static int pin_executable(const char *bytes, const char *hex, unsigned lower, unsigned upper,
                          unsigned *size, u8 *digest) {
    unsigned length = 0;
    if (!*bytes || *bytes == '0')
        return 0;
    for (unsigned i = 0; bytes[i]; i++) {
        if (i >= 8 || bytes[i] < '0' || bytes[i] > '9')
            return 0;
        length = length * 10 + bytes[i] - '0';
    }
    if (length <= lower || length > upper)
        return 0;
    for (unsigned i = 0; i < 64; ++i) {
        u8 c = hex[i];
        unsigned digit = c >= '0' && c <= '9' ? c - '0'
                         : c >= 'a' && c <= 'f' ? c - 'a' + 10 : 16;
        if (digit > 15)
            return 0;
        digest[i / 2] = (i & 1) ? digest[i / 2] * 16 + digit : digit;
    }
    if (hex[64])
        return 0;
    *size = length;
    return 1;
}
// An action name, a guest-relative file, the byte length, the digest and
// the exact argument suffix are separate host approvals. No command parser.
static int permit_program(long *args, unsigned slot, int bare) {
    const char *mode = (const char *)args[0], *key = (const char *)args[1];
    const char *path = (const char *)args[2], *bytes = (const char *)args[3];
    const char *hex = (const char *)args[4], *suffix = (const char *)args[5];
    if (slot < 2 || slot >= Clients || deferred.slot)
        return 0;
    deferred.kind = same_option(mode, "3170") ? 3170 : same_option(mode, "3106") ? 3106 : 0;
    if (!deferred.kind || !*key || !*path)
        return 0;
    for (unsigned i = 0; key[i]; i++) {
        if (i >= NameUnits - 1 || !msi_name_char((u8)key[i], !i))
            return 0;
        deferred.action.ch[i] = (u8)key[i];
    }
    u16 relative[NameUnits];
    unsigned n = 0, slash = 0;
    while (path[n]) {
        if (n == NameUnits - 1 || (u8)path[n] < 32 || (u8)path[n] > 126)
            return 0;
        if (path[n] == '\\')
            slash = n;
        relative[n] = path[n];
        n++;
    }
    if (!slash || n < slash + 6 || !same_option(path + n - 4, ".exe") ||
        !disk_name(&deferred.file, (const u8 *)relative, n * 2, 0) ||
        !disk_name(&deferred.directory, (const u8 *)relative, slash * 2, 0))
        return 0;
    if (!pin_executable(bytes, hex, LargeExeLimit, PagedExeLimit, &deferred.bytes, deferred.digest))
        return 0;
    GuestImage *image = image_paths + slot;
    image->length = full_path(&deferred.file, 0, (u8 *)image->path);
    image->name = image->length - (n - slash - 1);
    set_arguments(slot, suffix);
    // The operator must explicitly approve the precise spelling seen
    // by GetCommandLineW. A bare filename must be exactly one token.
    if (bare) {
        InitialArguments *a = arguments + slot;
        for (unsigned i = 0; i < image->length; ++i)
            if (image->path[i] <= ' ' || image->path[i] == '"')
                return 0;
        if (a->units < image->length + 2u || a->line[0] != '"' || a->line[image->length + 1] != '"')
            return 0;
        memcpy(a->line, image->path, 2 * image->length);
        a->units -= 2;
        memmove(a->line + image->length, a->line + image->length + 2,
                2 * (a->units - image->length));
        a->line[a->units] = 0;
    }
    _Static_assert(sizeof deferred.command == sizeof arguments[0].line, "program command");
    deferred.units = arguments[slot].units;
    memcpy(deferred.command, arguments[slot].line, 2 * deferred.units);
    deferred.slot = slot;
    return 1;
}
