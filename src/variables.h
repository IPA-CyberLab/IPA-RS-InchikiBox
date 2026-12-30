#include "guestnames.h"
#include "textarg.h"
_Static_assert(EnvBytes <= Page, "process variables must fit their own guest page");
// This is a synthetic, process-private profile. Linux environ is never read.
// clang-format off
#define PROFILE_ENV(ISA) \
    u"APPDATA=" GUEST_APPDATA u"\0COMPUTERNAME=" STATION_TEMPLATE u"\0" \
    u"LOCALAPPDATA=" GUEST_LOCALAPPDATA u"\0OS=Windows_NT\0Path=" GUEST_PROFILE u"\0" \
    u"PROCESSOR_ARCHITECTURE=" ISA u"\0SystemDrive=C:\0SystemRoot=" GUEST_WINDOWS u"\0" \
    u"TEMP=" GUEST_PROFILE u"\0TMP=" GUEST_PROFILE u"\0USERDOMAIN=" STATION_TEMPLATE u"\0" \
    u"USERNAME=" GUEST_LOGIN u"\0USERPROFILE=" GUEST_PROFILE u"\0windir=" GUEST_WINDOWS u"\0"
// clang-format on
static int env_find(const u8 *name, unsigned bytes, Variable *r);
static void install_environment(const u8 *block, unsigned bytes) {
    int defaults = !block;
    if (defaults) {
        static const u16 amd[] = PROFILE_ENV(u"AMD64"), a64[] = PROFILE_ENV(u"ARM64");
        block = (const u8 *)(arm ? a64 : amd);
        bytes = arm ? sizeof a64 : sizeof amd;
    }
    if (!valid_environment(block, bytes))
        fail("invalid initial environment", bytes);
    memcpy(var_page, block, bytes);
    var_size = bytes;
    if (defaults) {
        // Do not inject variables into a supplied or inherited environment.
        if (session_path_folder.ch[0]) {
            Variable hit;
            u8 value[ValueBytes];
            unsigned n = encode_machine_path(value, &session_path_folder);
            if (!env_find((const u8 *)u"Path", 8, &hit) || hit.next > var_size ||
                n + hit.separator + 2 + var_size - hit.next > EnvBytes)
                fail("machine Path capacity", n);
            unsigned start = hit.separator + 2;
            memmove(var_page + start + n, var_page + hit.next, var_size - hit.next);
            memcpy(var_page + start, value, n);
            var_size = start + n + var_size - hit.next;
            if (!valid_environment(var_page, var_size))
                fail("machine Path syntax", 0);
        }
        u16 label[StationLength + 1];
        station_name(label);
        static const struct {
            const u16 *key;
            unsigned bytes;
        } vars[] = {{u"COMPUTERNAME", sizeof u"COMPUTERNAME" - 2},
                    {u"USERDOMAIN", sizeof u"USERDOMAIN" - 2}};
        for (unsigned i = 0; i < sizeof vars / sizeof vars[0]; ++i) {
            Variable hit;
            if (!env_find((const u8 *)vars[i].key, vars[i].bytes, &hit) ||
                hit.next - hit.separator != sizeof label + 2)
                fail("station environment", i);
            memcpy(var_page + hit.separator + 2, label, sizeof label);
        }
    }
    save(PROCESS_PARAMETERS + 128, 8, VARIABLES);
}
#undef PROFILE_ENV
// Snapshot before CreateProcessW, including for CREATE_SUSPENDED. The child
// never shares the parent's environment page, even when inheriting handles.
static int launch_environment(Message *m, u64 source, int wide) {
    _Static_assert(2 * (CommandUnits + ImageUnits + NameUnits) + EnvBytes + StartBytes + 24 <=
                       FileBytes,
                   "child parameters");
    u8 *out = m->data + m->n;
    unsigned n = 0;
    if (!source) {
        if (!valid_environment(var_page, var_size))
            return error(13);
        n = var_size;
        memcpy(out, var_page, n);
    } else {
        for (;;) {
            if (EnvBytes - n < 2)
                return error(206);
            unsigned length;
            if (!guest_text(&source, wide, out + n, EnvBytes - n - 2, &length))
                return 0;
            n += length;
            encode(out + n, 2, 0);
            n += 2;
            if (!length && n > 2)
                break;
        }
        if (!valid_environment(out, n))
            return error(87);
    }
    m->n += n;
    m->value = n;
    return 1;
}
static int env_locate(const u8 *block, unsigned size, const u8 *name, unsigned bytes, Variable *r) {
    unsigned i = 0;
    while (i < size - 2 && env_record(block, size - 2, i, r)) {
        int order = env_order(name, bytes, block + i, r->separator - i);
        if (!order)
            return 1;
        if (order < 0)
            break;
        i = r->next;
    }
    *r = (Variable){i, i, i};
    return 0;
}
static int env_find(const u8 *name, unsigned bytes, Variable *r) {
    return env_locate(var_page, var_size, name, bytes, r);
}
static int valid_variable_key(const u8 *key, unsigned bytes) {
    if (!bytes)
        return 0;
    for (unsigned i = 0; i < bytes; i += 2)
        if (decode(key + i, 2) == '=')
            return 0;
    return 1;
}
// Compute a replacement in separate storage. A null value deletes the
// name. An empty non-null value is meaningful to SetEnvironmentVariable.
static unsigned env_replace(u8 *next, const u8 *block, unsigned size, const u8 *key, unsigned bytes,
                            const u8 *value, unsigned count) {
    if (!valid_variable_key(key, bytes) || !valid_environment(block, size))
        return 0;
    Variable old;
    env_locate(block, size, key, bytes, &old);
    unsigned n = old.start;
    memcpy(next, block, n);
    if (value) {
        if (bytes > EnvBytes - n || EnvBytes - n - bytes < 6 || count > EnvBytes - n - bytes - 6)
            return 0;
        memcpy(next + n, key, bytes);
        n += bytes;
        encode(next + n, 2, '=');
        n += 2;
        memcpy(next + n, value, count);
        n += count;
        encode(next + n, 2, 0);
        n += 2;
    }
    unsigned tail = size == 4 ? 0 : size - old.next - 2;
    if (tail + 2 > EnvBytes - n)
        return 0;
    memcpy(next + n, block + old.next, tail);
    n += tail;
    if (!n) {
        encode(next, 2, 0);
        n = 2;
    }
    encode(next + n, 2, 0);
    n += 2;
    return valid_environment(next, n) ? n : 0;
}
static void apply_environment(const u8 *next, unsigned n) {
    if (n < var_size)
        memset(var_page + n, 0, var_size - n);
    memcpy(var_page, next, n);
    var_size = n;
}
static u32 set_variable(const u8 *key, unsigned bytes, int wide, u64 value) {
    if (!valid_variable_key(key, bytes))
        return error(87);
    Variable old;
    if (!env_find(key, bytes, &old) && !value)
        return 1;
    u8 data[EnvBytes], next[EnvBytes];
    unsigned count = 0;
    if (value) {
        if (EnvBytes - old.start < bytes + 6)
            return error(8);
        if (!guest_text(&value, wide, data, EnvBytes - old.start - bytes - 4, &count))
            return 0;
    }
    unsigned n = env_replace(next, var_page, var_size, key, bytes, value ? data : 0, count);
    if (!n)
        return error(8);
    apply_environment(next, n);
    return 1;
}
// Expansion is shared by the environment and REG_EXPAND_SZ. Keep it
// separate from copying to guest memory and from Win32 last-error policy.
enum { ExpandedBytes = 4 * EnvBytes };
static u32 expand_text(const u8 *text, unsigned bytes, u8 *expanded, unsigned *written) {
    if ((bytes & 1) || !valid_environment(var_page, var_size))
        return 13;
    unsigned n = 0;
    for (unsigned i = 0; i < bytes;) {
        const u8 *source = text + i;
        unsigned length = 2;
        if (decode(source, 2) == '%') {
            unsigned end = i + 2;
            while (end < bytes && decode(text + end, 2) != '%')
                end += 2;
            if (end < bytes) {
                Variable hit;
                length = end - i + 2;
                if (env_find(source + 2, length - 4, &hit)) {
                    source = var_page + hit.separator + 2;
                    length = hit.next - hit.separator - 4;
                }
                i = end;
            }
        }
        if (length > ExpandedBytes - n)
            return 206;
        memcpy(expanded + n, source, length);
        n += length;
        i += 2;
    }
    *written = n;
    return 0;
}
static u32 expand_variables(const u8 *text, unsigned bytes, int wide, u64 output, u32 capacity) {
    u8 expanded[ExpandedBytes];
    unsigned n;
    u32 status = expand_text(text, bytes, expanded, &n);
    return status ? error(status) : text_result(expanded, n, wide, output, capacity, 1);
}
static u64 environment_api(unsigned id, const u64 *a) {
    if (id == ApiFreeEnvironmentStringsW) {
        Block *b = by_handle(a[0]);
        if (!b || b->kind != EnvironmentCopy)
            return error(87);
        discard(b);
        return 1;
    }
    if (!valid_environment(var_page, var_size))
        return error(13);
    if (id == ApiGetEnvironmentStringsW) {
        Block *b = allocate(var_size, EnvironmentCopy);
        if (!b)
            return error(8);
        memcpy(pool + b->offset, var_page, var_size);
        b->owned = 1;
        return b->handle;
    }
    int wide = id == ApiSetEnvironmentVariableW || id == ApiGetEnvironmentVariableW ||
               id == ApiExpandEnvironmentStringsW;
    u8 text[EnvBytes];
    unsigned n;
    u64 src = a[0];
    if (!guest_text(&src, wide, text, sizeof text, &n))
        return 0;
    if (id == ApiSetEnvironmentVariableA || id == ApiSetEnvironmentVariableW)
        return set_variable(text, n, wide, a[1]);
    if (id == ApiExpandEnvironmentStringsA || id == ApiExpandEnvironmentStringsW)
        return expand_variables(text, n, wide, a[1], a[2]);
    if (id != ApiGetEnvironmentVariableW && id != ApiGetEnvironmentVariableA)
        fail("environment operation", id);
    Variable hit;
    if (!env_find(text, n, &hit))
        return error(203);
    n = hit.next - hit.separator - 4;
    memcpy(text, var_page + hit.separator + 2, n);
    return text_result(text, n, wide, a[1], a[2], 0);
}
