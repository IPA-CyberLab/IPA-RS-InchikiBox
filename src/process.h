// Use only the PE's basename. The host directory never appears in the PEB.
#define PROCESS_PARAMETERS (PEB + 0x800)
#define IMAGE_PATH (PEB + 0x900)
#define ARGUMENTS (PEB + 0xc00)
#include "variables.h"
_Static_assert(IMAGE_PATH + ImageUnits * 2 <= ARGUMENTS, "image path capacity");
_Static_assert(ARGUMENTS + CommandUnits * 2 == MAIN_TEB + 0x3000, "avoid TLS vector");
static void set_image_path(unsigned slot, const char *path) {
    const char *base = path;
    for (const char *p = path; *p; p++)
        if (*p == '/')
            base = p + 1;
    unsigned left = 0;
    while (base[left])
        left++;
    GuestImage *image = image_paths + slot;
    const char prefix[] = "C:\\Inchiki\\";
    for (unsigned i = 0; i < sizeof prefix - 1; i++)
        image->path[image->length++] = prefix[i];
    image->name = image->length;
    while (left) {
        unsigned used;
        u32 cp = decode_utf8((const u8 *)base, left, &used);
        if (cp == ~0u || cp < 32 || cp == '\\' || cp == ':' || cp == '"' ||
            image->length + 1u + (cp >= 0x10000) > ImageUnits - 1)
            fail("unsupported PE basename", slot);
        image->length += encode_utf16(cp, (u8 *)(image->path + image->length));
        left -= used;
        base += used;
    }
    if (image->length == image->name)
        fail("empty PE basename", slot);
}
static void process_string(u64 descriptor, u64 address, const u8 *bytes, unsigned n) {
    save(descriptor, 2, n);
    save(descriptor + 2, 2, n + 2);
    save(descriptor + 8, 8, address);
    memcpy(access_at(address, n + 2, W), bytes, n);
    save(address + n, 2, 0);
}
static void prepare_parameters(unsigned slot) {
    GuestImage *image = image_paths + slot;
    save(PEB + 32, 8, PROCESS_PARAMETERS);
    process_string(PROCESS_PARAMETERS + 96, IMAGE_PATH, (const u8 *)image->path, 2 * image->length);
    if (slot && child_mode) {
        Message m = {.op = CommandLine, .n = CommandUnits * 2 + EnvBytes};
        u64 cmd = rpc(&m);
        if (!cmd || cmd > m.n || cmd >= CommandUnits * 2 || cmd % 2)
            fail("child command line", m.n);
        process_error_mode = m.inherit;
        if (m.a) {
            standard[0] = m.a;
            standard[1] = m.b;
            standard[2] = m.c;
            for (unsigned i = 0; i < 3; i++)
                streams[i].open = 0;
        }
        process_string(PROCESS_PARAMETERS + 112, ARGUMENTS, m.data, cmd);
        install_environment(m.data + cmd, m.n - cmd);
    } else {
        install_environment(0, 0);
        process_string(PROCESS_PARAMETERS + 112, ARGUMENTS, (const u8 *)image->path,
                       2 * image->length);
    }
}
static unsigned read_argument(u64 p, u8 *out, unsigned capacity, int token) {
    int quoted = token && load(p, 2) == '"';
    p += 2 * quoted;
    for (unsigned i = 0; i < capacity; i++) {
        unsigned c = load(p + 2 * i, 2);
        if (!c)
            return quoted ? 0 : i * 2;
        if (token && (quoted ? c == '"' : c == ' ' || c == '\t'))
            return i * 2;
        encode(out + 2 * i, 2, c);
    }
    return 0;
}
static u64 create_process(const u64 *a) {
    if ((!a[0] && !a[1]) || !a[8] || !a[9] || load(a[8], 4) != 104)
        return error(87);
    if (a[2] || a[3] || ((u32)a[5] & ~0x4000404u) || a[7])
        return error(50);
    const u8 *startup = access_at(a[8], 104, R);
    u32 flags = decode(startup + 60, 4);
    if (flags & ~0x100u)
        return error(50);
    unsigned redirect = !!flags, inherit = !!(u32)a[4];
    if (redirect && !inherit)
        return error(87);
    for (unsigned i = 8; i < (redirect ? 80 : 104); i++)
        if ((i < 60 || i >= 64) && startup[i])
            return error(50);
    u8 *output = access_at(a[9], 24, W);
    Message m = {.op = Launch,
                 .b = a[5] & 4,
                 .c = inherit | (redirect << 1),
                 .inherit = (a[5] & 0x4000000) ? 0 : process_error_mode};
    m.a = read_argument(a[0] ? a[0] : a[1], m.data, ImageUnits, !a[0]);
    if (!m.a)
        return error(87);
    unsigned command = read_argument(a[1] ? a[1] : a[0], m.data + m.a, CommandUnits, 0);
    if (!command)
        return error(87);
    m.n = m.a + command;
    if (!launch_environment(&m, a[6], a[5] & 0x400))
        return 0;
    if (redirect) {
        memcpy(m.data + m.n, startup + 80, 24);
        m.n += 24;
    }
    if (!rpc(&m))
        return 0;
    encode(output, 8, m.a);
    encode(output + 8, 8, m.b);
    encode(output + 16, 4, m.c);
    encode(output + 20, 4, m.value);
    return 1;
}
static u64 process_api(unsigned id, const u64 *a) {
    if (id == ApiGetErrorMode)
        return process_error_mode;
    if (id == ApiSetErrorMode) {
        u32 previous = process_error_mode;
        if ((u32)a[0] & ~ErrorModeMask)
            fail("unsupported process error mode", (u32)a[0]);
        process_error_mode = a[0];
        return previous;
    }
    if (id == ApiGetThreadErrorMode)
        return threads[running].error_mode;
    if (id == ApiSetThreadErrorMode) {
        if ((u32)a[0] & ~ErrorModeMask)
            return error(87);
        if (a[1])
            save(a[1], 4, threads[running].error_mode);
        threads[running].error_mode = a[0];
        return 1;
    }
    if (id == ApiGetHandleInformation || id == ApiSetHandleInformation) {
        Message m = {.op = HandleAttributes, .value = a[0]};
        if (id == ApiSetHandleInformation) {
            m.a = a[1];
            m.b = a[2];
            return rpc(&m);
        }
        if (!a[1])
            return error(87);
        if (!rpc(&m))
            return 0;
        save(a[1], 4, m.a);
        return 1;
    }
    if (id == ApiDuplicateHandle) {
        if (a[0] != ~0ul || a[2] != ~0ul || (u32)a[6] != 2)
            return error(50);
        if (!a[3])
            return error(87);
        access_at(a[3], 8, W);
        Message m = {.op = CopyHandle, .value = a[1], .a = !!(u32)a[5]};
        if (!rpc(&m))
            return 0;
        save(a[3], 8, m.value);
        return 1;
    }
    if (id == ApiCreateProcessW)
        return create_process(a);
    if (id == ApiGetCommandLineW)
        return ARGUMENTS;
    if (id == ApiGetProcessId && a[0] == ~0ul)
        return process_id;
    if (id == ApiGetProcessIdOfThread && (a[0] == ~1ul || thread_object(a[0])))
        return process_id;
    int exit_query = id == ApiGetExitCodeProcess || id == ApiGetExitCodeThread;
    if (exit_query) {
        if (!a[1])
            return error(87);
        access_at(a[1], 4, W);
        if (id == ApiGetExitCodeProcess && a[0] == ~0ul) {
            save(a[1], 4, 259);
            return 1;
        }
    }
    Message m = {.op = ProcessInfo, .value = a[0]};
    switch (id) {
    case ApiGetProcessId:
        m.a = QueryProcessId;
        break;
    case ApiGetThreadId:
        m.a = QueryThreadId;
        break;
    case ApiGetProcessIdOfThread:
        m.a = QueryThreadProcess;
        break;
    case ApiGetExitCodeProcess:
        m.a = QueryProcessExit;
        break;
    case ApiGetExitCodeThread:
        m.a = QueryThreadExit;
        break;
    case ApiResumeThread:
        m.a = ResumePrimary;
        break;
    default:
        fail("unknown process API", id);
    }
    if (!rpc(&m))
        return id == ApiResumeThread ? 0xffffffffu : 0;
    if (exit_query) {
        save(a[1], 4, m.b);
        return 1;
    }
    return m.b;
}
