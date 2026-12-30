// Use only the PE's basename. The host directory never appears in the PEB.
#define PROCESS_PARAMETERS (PEB + 0x800)
#define IMAGE_PATH (PEB + 0x900)
#define ARGUMENTS (PEB + 0xc00)
#include "variables.h"
#define ANSI_ARGUMENTS (VARIABLES + EnvBytes)
_Static_assert(EnvBytes + 2 * CommandUnits <= Page, "private ANSI command line");
_Static_assert(IMAGE_PATH + ImageUnits * 2 <= ARGUMENTS, "image path capacity");
_Static_assert(ARGUMENTS + CommandUnits * 2 == MAIN_TEB + 0x3000, "avoid TLS vector");
// Each pre-approved process has its own optional UTF-8 suffix. Quoting
// inside the suffix belongs to the Windows caller. Only the selected
// worker's line is copied to its PEB and ANSI / Unicode command lines.
typedef struct {
    u16 line[CommandUnits];
    unsigned units;
} InitialArguments;
static InitialArguments arguments[Clients];
static void set_arguments(unsigned slot, const char *suffix) {
    const GuestImage *image = image_paths + slot;
    // Without --args retain the bare path when it already forms one token.
    // A child created by the guest instead receives its exact command line.
    if (!suffix) {
        unsigned i = 0;
        while (i < image->length && image->path[i] != ' ' && image->path[i] != '\t')
            ++i;
        if (i == image->length)
            return;
        suffix = "";
    }
    u16 *initial_line = arguments[slot].line;
    unsigned initial_units = 0;
    if (image->length + 3u >= CommandUnits)
        fail("initial image path length", image->length);
    initial_line[initial_units++] = '"';
    memcpy(initial_line + initial_units, image->path, 2 * image->length);
    initial_units += image->length;
    initial_line[initial_units++] = '"';
    unsigned left = 0;
    while (suffix[left])
        left++;
    if (left)
        initial_line[initial_units++] = ' ';
    while (left) {
        unsigned used;
        u32 cp = decode_utf8((const u8 *)suffix, left, &used);
        if (cp == ~0u)
            fail("invalid UTF-8 in guest arguments", initial_units);
        if (initial_units + 1u + (cp >= 0x10000) >= CommandUnits)
            fail("guest command line length", initial_units);
        initial_units += encode_utf16(cp, (u8 *)(initial_line + initial_units));
        suffix += used;
        left -= used;
    }
    arguments[slot].units = initial_units;
}
static void set_image_path(GuestImage *image, unsigned slot, const char *path) {
    const char *base = path;
    for (const char *p = path; *p; p++)
        if (*p == '/')
            base = p + 1;
    unsigned left = 0;
    while (base[left])
        left++;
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
#include "startup.h"
static void prepare_parameters(unsigned slot) {
    GuestImage *image = image_paths + slot;
    save(PEB + 32, 8, PROCESS_PARAMETERS);
    process_string(PROCESS_PARAMETERS + 96, IMAGE_PATH, (const u8 *)image->path, 2 * image->length);
    if (slot && child_mode) {
        Message m = {.op = CommandLine, .n = sizeof launched[slot].command};
        u64 lengths = rpc(&m);
        unsigned cmd = lengths, dir = (u16)(lengths >> 32), extra = lengths >> 48;
        if (extra > m.n || extra > StartBytes)
            fail("child startup length", extra);
        m.n -= extra;
        if (!cmd || cmd > m.n || cmd >= CommandUnits * 2 || cmd % 2 || dir > m.n - cmd)
            fail("child command line", m.n);
        if (dir && !disk_name(&process_directory, m.data + m.n - dir, dir, 0))
            fail("child working directory", dir);
        process_error_mode = m.inherit;
        if (m.a) {
            standard[0] = m.a;
            standard[1] = m.b;
            standard[2] = m.c;
            for (unsigned i = 0; i < 3; i++)
                streams[i].open = 0;
        }
        process_string(PROCESS_PARAMETERS + 112, ARGUMENTS, m.data, cmd);
        install_environment(m.data + cmd, m.n - cmd - dir);
        prepare_startup(image, m.data + m.n, extra, !!m.a);
    } else {
        install_environment(0, 0);
        prepare_startup(image, 0, 0, 0);
        const InitialArguments *arg = arguments + slot;
        process_string(PROCESS_PARAMETERS + 112, ARGUMENTS,
                       (const u8 *)(arg->units ? arg->line : image->path),
                       2 * (arg->units ? arg->units : image->length));
    }
    unsigned length = load(PROCESS_PARAMETERS + 112, 2);
    u8 *ansi = access_at(ANSI_ARGUMENTS, CommandUnits * 2, W);
    ansi[ansi_bytes(access_at(ARGUMENTS, length, R), length, ansi)] = 0;
}
static unsigned read_argument(u64 p, u8 *out, unsigned capacity, int token, int wide) {
    u8 text[CommandUnits * 2];
    unsigned n;
    if (!guest_text(&p, wide, text, sizeof text - 2, &n) || !n)
        return 0;
    int quoted = token && decode(text, 2) == '"';
    unsigned start = quoted ? 2 : 0;
    for (unsigned i = start; i < n; i += 2) {
        unsigned c = decode(text + i, 2);
        if (token && (quoted ? c == '"' : c == ' ' || c == '\t'))
            return i - start;
        if (i - start >= 2 * (capacity - 1))
            return 0;
        encode(out + i - start, 2, c);
    }
    return quoted ? 0 : n;
}
// Share exactly one parameter and handle transfer protocol between
// CreateProcess and ShellExecute. A decoded shortcut folder is already
// a local Name. Never manufacture a guest pointer to hold it.
static int finish_launch(Message *m, u64 source, int unicode, u64 cwd, const Name *folder, int wide,
                         const u8 *si, unsigned flags) {
    if (!launch_environment(m, source, unicode))
        return 0;
    Name directory = process_directory;
    if (folder)
        directory = *folder;
    else if (cwd) {
        ResolvedPath path;
        if (!resolve_path(cwd, wide, 0, &path))
            return 0;
        directory = path.relative;
    }
    unsigned dir_bytes = units(&directory) * 2;
    memcpy(m->data + m->n, directory.ch, dir_bytes);
    m->n += dir_bytes;
    m->value |= (u64)dir_bytes << 32;
    if (!append_startup(m, si, wide, flags))
        return 0;
    if (flags & StartStandard) {
        memcpy(m->data + m->n, si + 80, 24);
        m->n += 24;
    }
    return !!rpc(m);
}
static u64 create_process(const u64 *a, int wide) {
    if ((!a[0] && !a[1]) || !a[8] || !a[9] || load(a[8], 4) != 104)
        return error(87);
    if (a[2] || a[3] || ((u32)a[5] & ~0x4000404u))
        return error(50);
    const u8 *startup = access_at(a[8], 104, R);
    u32 flags = decode(startup + 60, 4);
    if (flags & ~(StartStandard | StartShow))
        return error(50);
    unsigned redirect = !!(flags & StartStandard), inherit = !!(u32)a[4];
    if (redirect && !inherit)
        return error(87);
    for (unsigned i = 8; i < (redirect ? 80 : 104); i++)
        if ((i < 16 || (i >= 32 && i < 60) || i >= 66) && startup[i])
            return error(50);
    u8 *output = access_at(a[9], 24, W);
    Message m = {.op = Launch,
                 .b = a[5] & 4,
                 .c = inherit | (redirect << 1),
                 .inherit = (a[5] & 0x4000000) ? 0 : process_error_mode};
    m.a = read_argument(a[0] ? a[0] : a[1], m.data, ImageUnits, !a[0], wide);
    if (!m.a)
        return error(87);
    unsigned command = read_argument(a[1] ? a[1] : a[0], m.data + m.a, CommandUnits, 0, wide);
    if (!command)
        return error(87);
    m.n = m.a + command;
    if (!finish_launch(&m, a[6], a[5] & 0x400, a[7], 0, wide, startup, flags))
        return 0;
    encode(output, 8, m.a);
    encode(output + 8, 8, m.b);
    encode(output + 16, 4, m.c);
    encode(output + 20, 4, m.value);
    return 1;
}
#include "imagequery.h"
#include "binary.h"
#include "faultsettings.h"
static u64 process_api(unsigned id, const u64 *a) {
    if (id == ApiGetBinaryTypeW || id == ApiGetBinaryTypeA)
        return binary_type(a[0], a[1], id == ApiGetBinaryTypeW);
    if (id == ApiOpenProcess) {
        Message open = {.op = ProcessInfo,
                        .a = AcquireProcess,
                        .b = (u32)a[0],
                        .c = (u32)a[2],
                        .value = (u32)a[1]};
        return rpc(&open);
    }
    if (id == ApiWerGetFlags || id == ApiWerSetFlags)
        return fault_settings(id, a);
    if (id == ApiGetProcessPriorityBoost || id == ApiSetProcessPriorityBoost)
        return process_boost(id, a);
    if (id == ApiGetPriorityClass) {
        Message priority = {.op = ProcessInfo, .a = QueryProcessPriority, .value = a[0]};
        return rpc(&priority) ? priority.b : 0;
    }
    if (id == ApiTerminateProcess) {
        Message stop = {.op = ProcessInfo, .a = AuthorizeSelfExit, .value = a[0]};
        if (!rpc(&stop))
            return 0;
        // Termination deliberately skips application and DLL exit hooks.
        finish_process((u32)a[1]);
    }
    if (id == ApiGetProcessTimes) {
        for (unsigned i = 1; i <= 4; i++) {
            if (!a[i])
                return error(87);
            access_at(a[i], 8, W);
        }
        Message times = {.op = ProcessInfo, .a = QueryProcessTimes, .value = a[0]};
        if (!rpc(&times))
            return 0;
        if (times.n != 32)
            fail("process time response", times.n);
        for (unsigned i = 0; i < 4; i++)
            save(a[i + 1], 8, decode(times.data + 8 * i, 8));
        return 1;
    }
    if (id == ApiGetProcessHandleCount)
        return process_handle_count(a);
    if (id == ApiGetProcessVersion) {
        u32 pid = a[0];
        if (pid && pid != process_id)
            return error(87);
        return exe.required_version;
    }
    if (id == ApiQueryFullProcessImageNameW || id == ApiQueryFullProcessImageNameA ||
        id == ApiK32GetProcessImageFileNameW || id == ApiK32GetProcessImageFileNameA)
        return image_name(id, a);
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
        if (thread_handle_range(a[0]))
            return thread_attributes(a, id == ApiSetHandleInformation);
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
        if (a[0] != ~0ul || a[2] != ~0ul)
            return error(50);
        if ((u32)a[6] & ~3u)
            return error(87);
        if (!a[3])
            return error(87);
        access_at(a[3], 8, W);
        if (a[1] == ~1ul || thread_handle_range(a[1]))
            return duplicate_thread(a);
        Message m = {.op = CopyHandle, .value = a[1], .a = !!(u32)a[5]};
        if (!((u32)a[6] & 2)) {
            m.b = a[4];
            m.c = CopyRights; // Explicit access, including zero.
        }
        if ((u32)a[6] & 1)
            m.c |= CopyAndClose;
        if (!rpc(&m))
            return 0;
        save(a[3], 8, m.value);
        return 1;
    }
    if (id == ApiGetStartupInfoW || id == ApiGetStartupInfoA)
        return get_startup(a[0], id == ApiGetStartupInfoW);
    if (id == ApiCreateProcessW || id == ApiCreateProcessA)
        return create_process(a, id == ApiCreateProcessW);
    if (id == ApiGetCommandLineA)
        return ANSI_ARGUMENTS;
    if (id == ApiGetCommandLineW)
        return ARGUMENTS;
    if (id == ApiGetProcessId && a[0] == ~0ul)
        return process_id;
    if (id == ApiGetProcessIdOfThread && (a[0] == ~1ul || thread_object(a[0])))
        return thread_permits(a[0], ThreadQueryLimited) ? process_id : (u32)error(5);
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
