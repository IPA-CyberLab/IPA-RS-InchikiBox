// Writable CRT globals live in guest storage. Ownership, capacities and
// original allocation addresses stay on this side of the ABI.
enum {
    StartupArgc = 0,
    StartupArgv = 8,
    StartupCommand = 24,
    StartupEnvironment = 40,
    StartupCommit = 56,
    StartupBytes = 64
};
static u64 startup_data, argument_tables[2];
static u64 startup_address(unsigned offset) {
    if (!startup_data) {
        Block *b = allocate(StartupBytes, CrtStorage);
        if (!b)
            fail("no guest UCRT startup storage", offset);
        startup_data = address_of(b);
        save(startup_data + StartupCommand, 8, ANSI_ARGUMENTS);
        save(startup_data + StartupCommand + 8, 8, ARGUMENTS);
    }
    return startup_data + offset;
}
static void release_crt_storage(u64 address) {
    Block *b = by_handle(address);
    if (!b || b->kind != CrtStorage)
        fail("missing UCRT storage", address);
    discard(b);
}
// Both argv and the two environment arrays are null-terminated vectors
// of Win64 pointers, followed by their own writable string copies.
static u64 startup_vector(const u8 *words, unsigned bytes, unsigned count, int wide) {
    unsigned header = (count + 1) * 8;
    Block *b = allocate(header + bytes, CrtStorage);
    if (!b)
        return 0;
    u8 *out = pool + b->offset;
    u64 base = address_of(b);
    unsigned at = 0, pos = header;
    for (unsigned i = 0; i < count; i++) {
        unsigned start = at;
        while (at < bytes && decode(words + at, 2))
            at += 2;
        if (at == bytes)
            fail("unterminated UCRT vector", i);
        at += 2;
        encode(out + 8 * i, 8, base + pos);
        if (wide) {
            memcpy(out + pos, words + start, at - start);
            pos += at - start;
        } else
            pos += ansi_bytes(words + start, at - start, out + pos);
    }
    encode(out + 8 * count, 8, 0);
    return base;
}
static u32 startup_error(unsigned code) {
    universal_error(code);
    return code;
}
static int crt_space(u16 c) {
    return c == ' ' || c == '\t';
}
// Unlike CommandLineToArgvW the C runtime switches quoting inside
// argv[0] and recognizes a doubled quote inside a quoted argument.
static unsigned crt_split(const u16 *line, u16 *words, unsigned *used) {
    unsigned r = 0, w = 0, argc = 1;
    int quoted = 0;
    while (line[r] && (quoted || !crt_space(line[r]))) {
        u16 c = line[r++];
        if (c == '"')
            quoted = !quoted;
        else
            words[w++] = c;
    }
    words[w++] = 0;
    for (;;) {
        while (crt_space(line[r]))
            ++r;
        if (!line[r])
            break;
        ++argc;
        quoted = 0;
        while (line[r] && (quoted || !crt_space(line[r]))) {
            unsigned from = r;
            while (line[r] == '\\')
                ++r;
            unsigned slashes = r - from;
            int quote = line[r] == '"';
            unsigned copy = quote ? slashes / 2 : slashes;
            for (unsigned j = 0; j < copy; j++)
                words[w++] = '\\';
            if (quote && !(slashes & 1)) {
                r++;
                if (quoted && line[r] == '"') {
                    words[w++] = '"';
                    r++;
                } else
                    quoted = !quoted;
            } else if (line[r] && (quoted || !crt_space(line[r])))
                words[w++] = line[r++];
        }
        words[w++] = 0;
    }
    *used = w;
    return argc;
}
static u64 crt_configure(int wide, unsigned mode) {
    if (!mode)
        return 0; // _crt_argv_no_arguments does not parse the command.
    if (mode > 2)
        return startup_error(22);
    u16 line[CommandUnits], words[CommandUnits];
    unsigned size, used;
    u64 command = ARGUMENTS;
    if (!guest_text(&command, 1, (u8 *)line, sizeof line - 2, &size))
        return startup_error(7);
    line[size / 2] = 0;
    unsigned argc = crt_split(line, words, &used);
    if (mode == 2)
        for (unsigned i = 0; i < used; i++)
            if (words[i] == '*' || words[i] == '?')
                return startup_error(40); // wildcard directory expansion
    u64 data = startup_address(0);
    u64 table = startup_vector((const u8 *)words, 2 * used, argc, wide);
    if (!table)
        return startup_error(12);
    if (argument_tables[wide])
        release_crt_storage(argument_tables[wide]);
    argument_tables[wide] = table;
    save(data + StartupArgc, 4, argc);
    save(data + StartupArgv + 8 * wide, 8, table);
    return 0;
}
#include "crtenv.h"
static u64 crt_startup_api(unsigned id, const u64 *a) {
    switch (id) {
    case Api__p___argc:
        return startup_address(StartupArgc);
    case Api__p___argv:
    case Api__p___wargv:
        return startup_address(StartupArgv + (id == Api__p___wargv ? 8 : 0));
    case Api__p__acmdln:
    case Api__p__wcmdln:
        return startup_address(StartupCommand + (id == Api__p__wcmdln ? 8 : 0));
    case Api_configure_narrow_argv:
    case Api_configure_wide_argv:
        return crt_configure(id == Api_configure_wide_argv, a[0]);
    default:
        return crt_environment_api(id, a);
    }
}
