#include "linux.h"
#include "bytes.h"
#define IB_SESSION_IN_BROKER
#include "broker.h"
#include "faultsite.h"
// Fixed before spawning the workers. A session can be reattached
// without changing a running program's physical key arrangement.
static unsigned keyboard_model;
// Only zero-initialized worker objects live here. The broker and its
// helpers cannot refer to this range after prepare_broker_images().
#pragma clang section bss = "ib_guest"
#include "memory.h"
#include "nt.h"
#include "apis.h"
#include "heap.h"
#include "virtual.h"
#define IB_NLS_IN_WORKER
#include "nls.h"
#include "ipc.h"
#include "view.h"
#include "sectionapi.h"
#include "files.h"
#include "clock.h"
#include "calendar.h"
#include "textarg.h"
#include "atomapi.h"
#include "clipapi.h"
#include "flags.h"
#include "context.h"
#include "unwind.h"
#include "pe.h"
#include "thread.h"
#include "apartment.h"
#include "modules.h"
#include "process.h"
#include "regapi.h"
#include "syncapi.h"
#include "arm.h"
#include "x64.h"
#include "window.h"
#include "gdi.h"
#include "exception.h"
#include "services.h"
#include "winsock.h"
#include "serviceport.h"
#include "osversion.h"
#include "installer.h"
#include "extracticon.h"
#include "winhttp.h"
#include "iphelper.h"
#include "deviceprops.h"
#include "devpropkey.h"
#include "driver.h"
#include "cfgmgr.h"
#include "setupdi.h"
#include "terminal.h"
#include "rtl.h"
#include "guestentropy.h"
#include "bcrypt.h"
#include "win32.h"
#pragma clang section bss = ""

extern u8 __start_ib_guest[], __stop_ib_guest[], __start_ib_station[], __stop_ib_station[];
static unsigned linux_page;
static void release_pages(const u8 *first, const u8 *last) {
    // Trim inward. Padding in a page containing any other section stays
    // mapped. The page size comes from Linux, never the input file.
    u64 base = (u64)first;
    u64 bytes = covered_host_pages(&base, (u64)last, linux_page);
    if (bytes && call(UnmapHost, base, bytes, 0))
        fail("release unused process pages", bytes);
}

static _Noreturn void fail(const char *s, u64 x) {
    diagnostic("inchiki: ", 1);
    say(s);
    say(" ");
    hex(x);
    if (fault_pc) {
        say(arm ? " ARM64 pc=" : " AMD64 pc=");
        hex(fault_pc);
    }
    say("\n");
    quit(255);
}
// A launcher may pin an input before replacing or removing its path.
// Reopening through procfs can resolve a replacement on shared mounts.
// Return 0 only for ordinary paths. A bad descriptor is a hard error.
static int pinned_input(const char *name) {
    static const char prefix[] = "/proc/self/fd/";
    for (unsigned i = 0; i < sizeof prefix - 1; i++)
        if (*name++ != prefix[i])
            return 0;
    if (*name == '0')
        return -1;
    unsigned n = 0;
    while (*name) {
        unsigned digit = (u8)*name++ - '0';
        if (digit > 9 || n > (0x7fffffffu - digit) / 10)
            return -1;
        n = n * 10 + digit;
    }
    if (n < 3)
        return -1;
    enum { Fcntl = Audit == 0xc000003e ? 72 : 25, GetFlags = 3, PathOnly = 0x200000 };
    long flags = call(Fcntl, n, GetFlags, 0);
    if (flags < 0)
        return (int)flags;
    return flags & (PathOnly | 3) ? -13 : (int)n;
}
static void read_blob(Blob *blob, int pe, long path, unsigned limit) {
    int inherited = pinned_input((const char *)path);
    long fd = inherited ? inherited : call(OpenAt, -100, path, 0x800);
    if (fd < 3)
        fail(pe ? "open PE" : "open font", -fd);
    u8 stat[256];
    if (call(StatFd, fd, stat, 0) || (stat[Audit == 0xc000003e ? 25 : 17] & 0xf0) != 0x80)
        fail(pe ? "need regular PE file" : "need regular font file", fd);
    u64 length = decode(stat + 48, 8);
    if (length > limit)
        fail(pe ? "PE too large" : "font too large", length);
    blob->data = reserve(pe ? input_room(length) : length + 1);
    while (blob->used < length + 1) {
        // Use positional reads on a borrowed handle. The launcher can
        // intentionally supply the same verified PE more than once.
        long n = inherited ? sys(Pread, fd, (long)(blob->data + blob->used),
                                 length + 1 - blob->used, blob->used, 0)
                           : transfer(Read, fd, blob->data + blob->used, length + 1 - blob->used);
        if (n == -4)
            continue;
        if (n < 0)
            fail(pe ? "read PE" : "read font", -n);
        if (!n)
            break;
        blob->used += n;
    }
    if (!inherited)
        call(Close, fd, 0, 0);
    // close_extra_files closes all inherited descriptors before clone.
    if (blob->used != length)
        fail("file changed size while reading", blob->used);
}
static int same_option(const char *a, const char *b) {
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}
#include "images.h"
#include "programargs.h"
// This function runs after cloning, with the inherited resource limits,
// before seccomp. Map only the private arenas this worker can address.
// No PE header is interpreted before installing the syscall filter.
typedef struct {
    // Conversion, substring search, path composition, draft measurement
    // and VERSIONINFO reads do not call one another. Never retain a
    // scratch pointer across a callback or scheduling.
    union {
        NlsWork nls;
        TextWork text;
    };
    AppMenu menus[AppMenus];
    SearchCursor searches[SearchLimit];
    _Alignas(Page) u8 backing[];
} WorkerMemory;
// Prefix the same mapping with page-aligned export tables only for
// processes with DLLs. This preserves the alignment of the heap and the
// continuous backing used for optional pages after WorkerMemory.
typedef struct {
    _Alignas(Page) ExportTable tables[LibraryLimit];
    Export exports[ExportLimit];
} WorkerLibraries;
static u8 *spare_image;
// No new mappings are possible after seccomp. Reserve optional arenas
// after all required image slots, never in the broker or before cloning.
static void *worker_arena(u64 bytes) {
    long address = sys(Map, 0, bytes, 3, 0x22, -1);
    return address > 0 ? (void *)address : 0;
}
// The file snapshots are private anonymous mappings. Large inputs reuse
// those pages after cloning. Their raw layout is checked inside seccomp.
static unsigned reserve_image(Module *m, const Blob *b) {
    m->room = image_room(b->used);
    if (b->used <= Capacity)
        return m->room;
    m->bytes = b->data;
    return 0;
}
static void assign_image(Module *m, u8 **next) {
    if (!m->bytes) {
        m->bytes = *next;
        *next += m->room;
    }
}
static void reserve_graphics(void) {
    // The guest DIB slot spacing is fixed. Back it with a smaller arena
    // when an inherited limit prevents the full allocation.
    for (pixel_capacity = PixelBytes; pixel_capacity >= 65536; pixel_capacity /= 2) {
        pixel_pool = worker_arena(pixel_capacity);
        if (pixel_pool)
            break;
    }
    if (!pixel_pool)
        pixel_capacity = 0;
    control_storage = worker_arena(sizeof(ControlStorage));
}
static long allocate_worker(unsigned slot) {
    release_pages(__start_ib_station, __stop_ib_station);
    long secret_status = slot == Clients ? 0 : prepare_process_random();
    if (secret_status)
        return secret_status;
    for (unsigned i = 0; i < clients; i++)
        if (i != slot) {
            if (arguments[i].units)
                memset(&arguments[i], 0, sizeof arguments[i]);
            long error = release_program(i);
            if (error)
                return error;
        }
    if (slot == Clients)
        return 0; // The isolated cabinet decoder has no guest image.
    select_scheduling_quantum(slot);
    if (paged_exe || program_worker(slot)) {
        if ((paged_exe && (clients != 1 || slot)) || programs[slot].count)
            return 22;
        u8 *bytes = worker_arena(LargeExeLimit);
        if (!bytes)
            return 12;
        programs[slot].image = (Blob){bytes, LargeExeLimit};
    }
    if (inspect_program_name.ch[0]) {
        if (!inspect_state || slot || clients != 1 || programs[slot].count)
            return 22;
        // A fixed private buffer covers even a large untrusted image.
        // The worker learns the actual file length only after seccomp.
        unsigned room = inspect_window ? LargeExeLimit : inspect_program_limit;
        u8 *bytes = worker_arena(room);
        if (!bytes)
            return 12;
        programs[slot].image = (Blob){bytes, room};
        // No guest thread, heap, private pages, DLL tables or handle
        // searches are needed. Reserve only the synthetic system modules.
        exe.bytes = bytes;
        // The large-image profile binds at most six system images.
        // For smaller inputs first try to keep the full table.
        if (inspect_window)
            system_room = 6 * SystemSpan;
        system_bytes = worker_arena(system_room);
        if (!system_bytes && room > FullExeLimit && !inspect_window) {
            system_room = 6 * SystemSpan;
            system_bytes = worker_arena(system_room);
        }
        build_system_image = populate_system;
        return system_bytes ? 0 : 12;
    }
    if (inspect_action) {
        if (slot || clients != 1 || programs[slot].count)
            return 22;
        // The private slot is allocated in the reader after cloning. The
        // broker never maps the MSI DLL or interprets a PE field.
        u8 *bytes = worker_arena(ImageLimit + 1);
        if (!bytes)
            return 12;
        programs[slot].dlls[0] = (Blob){bytes, ImageLimit};
        programs[slot].count = 1;
    }
    library_count = programs[slot].count;
    if (!library_count)
        dynamic_set = 0;
    driver_worker = device_mode && slot;
    if (!driver_worker && !inspect_action) {
        long status = prepare_entropy();
        if (status)
            return status;
    }
    if (service_cache.bytes && job_worker(slot)) {
        Blob *job = &programs[slot].image;
        if (job->used != service_cache.bytes || job->data || slot != 2)
            return 22;
        job->data = worker_arena(input_room(job->used));
        if (!job->data)
            return 12;
    }
    unsigned bytes = reserve_image(&exe, &programs[slot].image);
    if (driver_worker)
        bytes += exe.room;
    for (unsigned i = 0; i < library_count; i++)
        bytes += reserve_image(libraries + i, programs[slot].dlls + i);
    // File length is known before isolation. Select one of two fixed
    // layouts from that length alone. Never consult untrusted PE headers
    // in order to size the worker. All limits are per process.
    if (exe.room > FullExeLimit) {
        heap_capacity = heaps[0].limit = 256 * 1024;
        private_pages = 256 * 1024 / Page;
        worker_threads = 3;
        system_room = 6 * SystemSpan;
    }
    u64 arenas = heap_capacity + private_pages * Page + (worker_threads - 1) * STRIDE +
                 system_room + LoaderSpan;
    int pack = headless && slot == 1 && action_count && media_path && !driver_worker;
    u64 prefix = library_count ? sizeof(WorkerLibraries) : 0;
    u64 needed = prefix + sizeof(WorkerMemory) + arenas + (pack ? 0 : bytes);
    long core = 0;
    if (program_slices && !deferred.slot && !slot && exe.room <= FullExeLimit) {
        // Bounded private backing before seccomp, within the same AS limit.
        // A smaller inherited limit can still use the ordinary layout.
        unsigned extra = exe.room > ImageLimit ? BackingPages - VirtualPages : VirtualPages;
        for (; extra; extra -= VirtualPages / 2) {
            core = sys(Map, 0, needed + extra * Page, 3, 0x22, -1);
            if (core > 0) {
                spare_pages = extra;
                break;
            }
        }
    }
    if (core <= 0)
        core = sys(Map, 0, needed, 3, 0x22, -1);
    if (core <= 0)
        return core ? -core : 12;
    WorkerMemory *m = (WorkerMemory *)(core + prefix);
    worker_nls = &m->nls;
    text_work = &m->text;
    app_menus = m->menus;
    pool = m->backing;
    private_bytes = pool + heap_capacity;
    extra_stack = private_bytes + backing_limit() * Page;
    system_bytes = extra_stack + (worker_threads - 1) * STRIDE;
    u8 *next = system_bytes + system_room + LoaderSpan;
    if (!pack)
        assign_image(&exe, &next);
    if (driver_worker)
        spare_image = next;
    if (library_count) {
        WorkerLibraries *libs = (WorkerLibraries *)core;
        tables = libs->tables;
        export_storage = libs->exports;
        if (!pack)
            for (unsigned i = 0; i < library_count; i++)
                assign_image(libraries + i, &next);
    }
    searches = m->searches;
    build_system_image = populate_system;
    // Under a lower inherited limit, inability to create a bitmap, a
    // control or an MSI database must not stop unrelated console programs.
    if (program_worker(slot))
        return 0;
    if (!media_path)
        reserve_graphics();
    msi_books = worker_arena((MsiBooks + !!media_path) * sizeof(*msi_books));
    if (media_path && msi_books)
        msi_external = worker_arena(sizeof(*msi_external));
    if (msi_books && ((system_services && slot == 1) || check_media))
        install_cabinet = worker_arena(sizeof(*install_cabinet));
    int archive_service = archive_capacity && system_services && slot == 1;
    if (archive_service && msi_external)
        install_page = submission ? submission : worker_arena(ArchiveBurst * ArchiveRow);
    if ((check_media || inspect_action || archive_service || (slot == 1 && action_count)) && msi_external)
        install_sweep = worker_arena(sizeof(*install_sweep));
    // Media operations need the catalog and, for large streams, the
    // verification window before any optional UI allocations.
    if (pack) {
        // Use file sizes only. The loader will subdivide this private
        // non-executable arena inside the filter after validating each PE.
        for (unsigned extra = StackPoolLimit;; extra -= 256 * 1024) {
            unsigned total = bytes + extra;
            if (!total)
                break;
            u8 *base = worker_arena(total);
            if (base) {
                installer_arena = (ImageArena){base, total, 0};
                break;
            }
            if (!extra)
                return 12;
        }
        reserve_graphics();
    } else {
        if (media_path && !inspect_action)
            reserve_graphics();
        for (unsigned n = StackPoolLimit; n >= 131072; n >>= 1)
            if ((stack_pool = worker_arena(n))) {
                stack_pool_size = n;
                break;
            }
    }
    // Only scoped volumes can contain an installed product. Allocate
    // optional catalog storage last, without displacing a stack or PE.
    if (msi_books && archive_capacity)
        msi_cached = worker_arena(MsiBooks * sizeof(*msi_cached));
    // Reserve after PE images and stacks. Only selected DuplicateFile
    // source bytes touch these pages. No guest address maps this area.
    if (archive_service && install_page && install_cabinet)
        for (unsigned n = MsiCopyLimit; n >= 4096; n >>= 1)
            if ((install_copies = worker_arena(n))) {
                install_copy_capacity = n;
                break;
            }
    return 0;
}
// A headless session has no viewer to advertise the monitor geometry.
// The launcher chooses it once. Never accept an extent from a guest.
static int monitor_extent(const char *s, int *width, int *height) {
    unsigned x = 0, y = 0;
    if (*s == '0')
        return 0;
    while (*s >= '0' && *s <= '9') {
        x = x * 10 + *s++ - '0';
        if (x > MaxMonitorWidth)
            return 0;
    }
    if (*s++ != 'x' || *s == '0')
        return 0;
    while (*s >= '0' && *s <= '9') {
        y = y * 10 + *s++ - '0';
        if (y > MaxMonitorHeight)
            return 0;
    }
    if (*s || x < SmallWidth || y < SmallHeight)
        return 0;
    *width = x;
    *height = y;
    return 1;
}
// Isolated, non-executing PE compatibility check. This entry point has
// no return to the normal switch, no guest call gates and no installer.
static int action_snapshot_read(void *source, unsigned off, void *dest, unsigned bytes) {
    const Blob *b = source;
    if (off > b->used || bytes > b->used - off)
        return 0;
    memcpy(dest, b->data + off, bytes);
    return 1;
}
static _Noreturn void inspect_action_metadata(long *files, long count, int declarations) {
    if (count != 5 || !msi_action_key((const char *)files[2]))
        fail(declarations ? "usage: --inspect-msi-export MEDIA BINARY_KEY EXPORT HOST.exe"
                          : "usage: --inspect-msi-action MEDIA BINARY_KEY EXPORT HOST.exe",
             count);
    const char *entry = (const char *)files[3];
    unsigned size = 0;
    while (entry[size]) {
        if (size >= 127 || (u8)entry[size] < 33 || (u8)entry[size] > 126)
            fail("invalid action export name", size);
        ++size;
    }
    if (!size)
        fail("empty action export name", 0);
    if (!cap_resource(9, 32ul << 20))
        fail("inspection memory limit", 0);
    inspect_action = headless = dynamic_set = action_reads = 1;
    action_credit = ImageLimit + 256 * 1024;
    media_path = (const char *)files[1];
    snapshot_program(0, files[4]);
    set_image_path(&library_paths[0][0], 0, "Inspection.dll");
    if (isolate(1, allocate_worker, prepare_broker_images))
        fail("inspection channel", 0);
    if (!msi_external || !msi_books || !install_sweep || library_count != 1)
        fail("inspection working memory", 8);
    // Copy into this worker's private, non-executable anonymous storage.
    // No disk file, second worker, caller-provided code pointer or approval.
    ActionBinary binary;
    u32 status = open_action_binary(0, &binary);
    if (status)
        fail("inspection MSI Binary", status);
    Blob *dll = &programs[0].dlls[0];
    for (unsigned at = 0; at < binary.bytes;) {
        unsigned n = binary.bytes - at;
        if (n > 4096)
            n = 4096;
        status = read_action_binary(&binary, at, dll->data + at, n);
        if (status)
            fail("inspection MSI stream", status);
        at += n;
    }
    Message seal = {.op = SealActionMedia};
    if (rpc(&seal))
        fail("inspection read closure", 0);
    dll->used = binary.bytes;
    if (declarations) {
        LinkInput in = {.source = dll,
                        .read = action_snapshot_read,
                        .known = link_declared,
                        .known_number = link_number,
                        .direct_export = entry};
        LinkInventory data;
        if (!link_inventory(&in, binary.bytes, &data))
            fail("invalid MSI DLL declarations or missing direct export", 193);
        say("MSI DLL direct export declaration only, no image loaded, machine=");
        hex(data.machine);
        say(" magic=");
        hex(data.layout[LinkMagic]);
        say(" bytes=");
        hex(binary.bytes);
        say("\n");
        quit(0);
    }
    libraries[0].room = image_room(binary.bytes);
    // Run the very same structural checks as an approved package. Nothing
    // reaches thread preparation, TLS callbacks, DllMain or instruction().
    load_set(&programs[0].image, dll);
    ExportTable *table = tables;
    if (!table->deferred_base || libraries[0].dependency_count)
        fail("inspection implicit dependency", 0);
    Export *symbol = named_export(table, entry);
    if (!symbol || symbol->forward[0] || !symbol->address)
        fail("inspection missing direct export", 127);
    say("MSI PE layout and direct export checked, no guest code executed, machine=");
    hex(exe.machine);
    say(" bytes=");
    hex(binary.bytes);
    say("\n");
    quit(0);
}
static unsigned receive_main_image(Blob *image, unsigned limit, int paged) {
    unsigned at = 0, total = 0;
    int frame = paged && deferred.slot && receiver && receiver_size == ArchiveChunk;
    const u8 *source = frame ? receiver : transfer_bytes;
    do {
        Message part = {.op = frame ? ReadImageFrame : ReadImage,
                        .b = at, .n = frame ? 0 : VolumeBytes};
        u64 length = rpc(&part);
        unsigned n = frame ? part.c : part.n;
        if (!length || length > limit || part.error || part.a || part.b != at ||
            (at && length != total) || !n || n > length - at ||
            (frame && (part.n || n > receiver_size)))
            fail(paged_exe || deferred.slot ? "paged program read" : "inspection program read", part.error);
        total = length;
        if (frame)
            __atomic_thread_fence(__ATOMIC_ACQUIRE);
        if (paged) {
            if (!store_window(&main_window, image->data, total, at, source, n))
                fail("paged image needs interior RX span", total);
        } else
            memcpy(image->data + at, source, n);
        at += n;
    } while (at < total);
    image->used = total;
    return total;
}
static _Noreturn void inspect_program_metadata(long *files, long count) {
    if (count != 3 || !state_scope[0])
        fail("--inspect-program needs scope, volume and one relative path", 0);
    const char *path = (const char *)files[2], *leaf = path;
    u16 raw[NameUnits];
    unsigned n = 0, left = 0;
    while (path[left])
        left++;
    while (left) {
        unsigned used;
        u32 cp = decode_utf8((const u8 *)path, left, &used);
        if (!cp || cp > 0xffff || n >= NameUnits - 1)
            fail("invalid inspection path", n);
        raw[n++] = cp;
        path += used;
        left -= used;
        if (cp == '\\')
            leaf = path;
    }
    if (!disk_name(&inspect_program_name, (const u8 *)raw, n * 2, 0))
        fail("invalid inspection path", n);
    inspect_window = same_option((char *)files[0], "--inspect-paged-program");
    if (inspect_window && large_exe)
        fail("conflicting inspection profiles", 0);
    inspect_program_limit = inspect_window ? PagedExeLimit : large_exe ? LargeExeLimit : ImageLimit;
    set_image_path(&image_paths[0], 0, leaf);
    inspect_state = headless = 1;
    state_path = (const char *)files[1];
    if (isolate(1, allocate_worker, 0))
        fail("inspection channel", 0);
    Blob *image = &programs[0].image;
    unsigned total = receive_main_image(image, inspect_program_limit, inspect_window);
    // The broker now permits diagnostics only. No thread setup or dispatch.
    exe.room = inspect_window ? LargeExeLimit : image_room(total);
    if (exe.room > FullExeLimit)
        system_room = 6 * SystemSpan;
    load_set(image, 0);
    say("state PE layout checked, no guest code executed, machine=");
    hex(exe.machine);
    say(" bytes=");
    hex(total);
    say(" image=");
    hex(exe.extent);
    say(" functions=");
    hex(exe.function_count);
    say("\n");
    quit(0);
}
void boot(long *args) {
    if (!prepare_process())
        fail("launch protection (no_new_privs, dump or core)", 0);
    linux_page = initial_page_size((u64 *)args);
    if (!linux_page)
        fail("unsupported Linux page size", 0);
    discard_host_environment((u64 *)args);
    long count = args[0] - 1;
    long *files = args + 2;
    if (count && same_option((char *)files[0], "--inspect-msi-action"))
        inspect_action_metadata(files, count, 0);
    if (count && same_option((char *)files[0], "--inspect-msi-export"))
        inspect_action_metadata(files, count, 1);
    const char *suffix[Clients] = {0};
    const char *service_args = 0;
    long *permit = 0;
    int bare_program = 0;
    int size_given = 0, defer_child = 0;
    while (count) {
        if (same_option((char *)files[0], "--inspect-msi-action") ||
            same_option((char *)files[0], "--inspect-msi-export"))
            fail("PE inspection must be the only mode", 0);
        if (same_option((char *)files[0], "--large-exe")) {
            if (large_exe || count < 2)
                fail("expected one large executable profile", 0);
            large_exe = 1;
            files++;
            count--;
            continue;
        }
        if (same_option((char *)files[0], "--volume-kib")) {
            if (size_given || count < 3 ||
                !(volume_capacity = volume_size_option((char *)files[1])))
                fail("expected volume size in KiB (64, 128, 256, 512, 1024)", 0);
            size_given = 1;
        } else if (same_option((char *)files[0], "--package-mib")) {
            if (archive_capacity || count < 3 ||
                !(archive_capacity = archive_option((const char *)files[1])))
                fail("expected package MiB (4, 8, 16, 32, 64, 128, 256, 512)", 0);
        } else if (same_option((char *)files[0], "--state-scope")) {
            if (count < 3 || !set_state_scope((const char *)files[1]))
                fail("expected state scope TENANT/SESSION", 0);
        } else
            break;
        files += 2;
        count -= 2;
    }
    if (archive_capacity && !state_scope[0])
        fail("--package-mib needs --state-scope", 0);
    if (count && (same_option((char *)files[0], "--inspect-program") ||
                  same_option((char *)files[0], "--inspect-paged-program")))
        inspect_program_metadata(files, count);
    if (count == 2 && same_option((char *)files[0], "--create-state")) {
        if (!close_extra_files())
            fail("close_range before provisioning", 0);
        create_state((const char *)files[1]);
    }
    if (count && same_option((char *)files[0], "--inspect-state")) {
        if (!state_scope[0] || large_exe ||
            (count != 3 && (count != 5 || !same_option((char *)files[2], "--args"))))
            fail("--inspect-state needs scope, volume and one reader PE", 0);
        inspect_state = 1;
        state_path = (const char *)files[1];
        files += 2;
        count -= 2;
    }
    if (!cap_resource(9, 32ul << 20))
        fail("input memory limit", 0);
    while (count >= 2) {
        int multiple = same_option((char *)files[0], "--defer-children");
        if (!defer_child && (multiple || same_option((char *)files[0], "--defer-child"))) {
            defer_child = multiple ? 2 : 1;
            files++;
            count--;
            continue;
        }
        if (same_option((char *)files[0], "--retain-msi-dlls")) {
            if (resident_actions)
                fail("repeated --retain-msi-dlls", 0);
            resident_actions = 1;
            files++;
            count--;
            continue;
        }
        if (same_option((char *)files[0], "--msi-service-pin")) {
            if (count < 4 || service_cache.bytes ||
                !pin_executable((const char *)files[1], (const char *)files[2],
                                FullExeLimit, LargeExeLimit, &service_cache.bytes, service_cache.expected))
                fail("--msi-service-pin needs one large service size and SHA256", 0);
            files += 3;
            count -= 3;
            continue;
        }
        if (same_option((char *)files[0], "--msi-program") ||
            same_option((char *)files[0], "--msi-program-bare")) {
            bare_program = same_option((char *)files[0], "--msi-program-bare");
            if (permit || count < 8)
                fail("--msi-program needs type, action, guest file, size, digest and arguments", 0);
            permit = files + 1;
            files += 7;
            count -= 7;
            continue;
        }
        if (same_option((char *)files[0], "--assign-msi")) {
            if (!assign_package_code(assigned_package, (const char *)files[1]))
                fail("--assign-msi needs one uppercase package GUID", 0);
            count -= 2;
            files += 2;
            continue;
        }
        if (same_option((char *)files[0], "--install-catalog")) {
            if (install_catalog)
                fail("repeated --install-catalog", 0);
            install_catalog = 1;
            files++;
            count--;
            continue;
        }
        if (same_option((char *)files[0], "--install-usage")) {
            if (install_usage)
                fail("repeated --install-usage", 0);
            install_usage = 1;
            files++;
            count--;
            continue;
        }
        if (same_option((char *)files[0], "--startup-slices")) {
            const char *arg = (const char *)files[1];
            if (program_slices || count < 3 || arg[0] < '2' || arg[0] > '0' + InstallSlices || arg[1])
                fail("--startup-slices needs one count from 2 to 8", 0);
            program_slices = arg[0] - '0';
            files += 2;
            count -= 2;
            continue;
        }
        if (same_option((char *)files[0], "--install-slices")) {
            const char *arg = (const char *)files[1];
            if (install_slices || arg[0] < '2' || arg[0] > '0' + InstallSlices || arg[1])
                fail("--install-slices needs one count from 2 to 8", 0);
            install_slices = arg[0] - '0';
            files += 2;
            count -= 2;
            continue;
        }
        if (same_option((char *)files[0], "--installer-only")) {
            if (installer_only)
                fail("repeated --installer-only", 0);
            installer_only = 1;
            files++;
            count--;
            continue;
        }
        if (!interactive && (same_option((char *)files[0], "--interactive") ||
                             same_option((char *)files[0], "--seat-events"))) {
            seat_events = same_option((char *)files[0], "--seat-events");
            interactive = 1;
            files++;
            count--;
            continue;
        } else if (same_option((char *)files[0], "--long-names-only") && !long_names_only) {
            long_names_only = 1;
            files++;
            count--;
            continue;
        } else if (same_option((char *)files[0], "--no-foreground") && !no_foreground) {
            no_foreground = 1;
            files++;
            count--;
            continue;
        } else if (same_option((char *)files[0], "--dynamic") && !dynamic_set) {
            dynamic_set = 1;
            files++;
            count--;
            continue;
        } else if (count < 3)
            break;
        else if (same_option((char *)files[0], "--keyboard")) {
            if (keyboard_model)
                fail("duplicate keyboard model", 0);
            if (same_option((char *)files[1], "106"))
                keyboard_model = 106;
            else if (same_option((char *)files[1], "101"))
                keyboard_model = 101;
            else
                fail("expected keyboard model 101 or 106", 0);
        } else if (same_option((char *)files[0], "--monitor")) {
            if (virtual_width ||
                !monitor_extent((const char *)files[1], &virtual_width, &virtual_height))
                fail("expected monitor size from 160x96 to 1920x1080", 0);
        } else if (same_option((char *)files[0], "--work-area")) {
            if (work_width || !monitor_extent((const char *)files[1], &work_width, &work_height))
                fail("expected work area from 160x96 to 1920x1080", 0);
        } else if (same_option((char *)files[0], "--dll"))
            approve_library(0, files[1]);
        else if (same_option((char *)files[0], "--peer-dll"))
            approve_library(1, files[1]);
        else if (same_option((char *)files[0], "--image-dir") && !programs[0].directory)
            programs[0].directory = (const char *)files[1];
        else if (same_option((char *)files[0], "--peer-image-dir") && !programs[1].directory)
            programs[1].directory = (const char *)files[1];
        else if (same_option((char *)files[0], "--font") && !font_data) {
            Blob font = {0};
            read_blob(&font, 0, files[1], Capacity);
            font_data = font.data;
            font_length = font.used;
        } else if (same_option((char *)files[0], "--service-pipe")) {
            if (!configure_service_pipe((const char *)files[1]))
                fail("invalid service pipe name", 0);
        } else if (same_option((char *)files[0], "--msi-property")) {
            if (!approve_install_option((const char *)files[1]))
                fail("invalid or repeated MSI boolean property", 0);
        } else if (same_option((char *)files[0], "--msi-action")) {
            if (!msi_action_key((const char *)files[1]))
                fail("invalid MSI action key", 0);
        } else if (same_option((char *)files[0], "--query-msi-media") && !media_path) {
            query_media = 1;
            media_path = (const char *)files[1];
        } else if (same_option((char *)files[0], "--check-msi-media") && !media_path) {
            check_media = 1;
            media_path = (const char *)files[1];
        } else if (same_option((char *)files[0], "--msi-media") && !media_path) {
            media_path = (const char *)files[1];
        } else if (same_option((char *)files[0], "--state") && !state_path) {
            state_path = (const char *)files[1];
        } else if (same_option((char *)files[0], "--approve-service-args")) {
            if (service_args || !*(const char *)files[1])
                fail("expected one nonempty service argument suffix", 0);
            service_args = (const char *)files[1];
        } else if (same_option((char *)files[0], "--args") && !suffix[0]) {
            suffix[0] = (const char *)files[1];
        } else if (count >= 4 && (same_option((char *)files[0], "--process-args") ||
                                  same_option((char *)files[0], "--process-image-dir") ||
                                  same_option((char *)files[0], "--process-dll"))) {
            const char *number = (const char *)files[1];
            unsigned slot = number[0] - '1';
            if (slot >= ClientLimit || number[1])
                fail("invalid process argument index", slot + 1);
            if (same_option((char *)files[0], "--process-dll"))
                approve_library(slot, files[2]);
            else if (same_option((char *)files[0], "--process-image-dir")) {
                if (programs[slot].directory)
                    fail("duplicate image directory", slot + 1);
                programs[slot].directory = (const char *)files[2];
            } else {
                if (suffix[slot])
                    fail("repeated process argument index", slot + 1);
                suffix[slot] = (const char *)files[2];
            }
            files++;
            count--;
        } else
            break;
        count -= 2;
        files += 2;
    }
    // Zero only marks an option not yet seen by the parser. Give all
    // workers the same model as an explicit --keyboard 101 by default.
    if (!keyboard_model)
        keyboard_model = 101;
    if (count && same_option((char *)files[0], "--remove-application")) {
        if (count != 3 || !state_path || !state_scope[0] || !archive_capacity || inspect_state ||
            inspect_action || assigned_package[0] || media_path || interactive || large_exe ||
            permit || action_count || install_slices || programs[0].count ||
            programs[0].directory || ((char *)files[2])[0] == '-' ||
            !assign_package_code(removal_package, (const char *)files[1]))
            fail("--remove-application needs a scoped package volume, package GUID and one PE", 0);
        files += 2;
        count -= 2;
    }
    if (count && same_option((char *)files[0], "--paged-exe")) {
        if (count != 2 || large_exe || programs[0].count || media_path || state_path ||
            inspect_state || interactive || ((char *)files[1])[0] == '-')
            fail("--paged-exe needs one standalone PE", 0);
        paged_exe = (const char *)files[1];
        files++;
        count--;
    }
    if (query_media && count != 1)
        fail("--query-msi-media needs one reader PE", count);
    if (check_media && count != 1)
        fail("--check-msi-media needs one reader PE", count);
    if (state_scope[0] && !state_path)
        fail("--state-scope requires --state or --create-state", 0);
    if (long_names_only && state_path)
        fail("--long-names-only requires a transient volume", 0);
    int installed = count >= 2 && same_option((char *)files[0], "--installed");
    if (installed) {
        if (!state_path)
            fail("installed PE requires --state", 0);
        files++;
        count--;
    }
    if (count && same_option((char *)files[0], "--boot-service-client")) {
        int gui = count == 5 && (same_option((char *)files[2], "--workspace") ||
                                 same_option((char *)files[2], "--workspace-rows"));
        if ((!gui && count != 4) || !state_path || !state_scope[0] || !archive_capacity ||
            media_path || inspect_state || inspect_action || installed || large_exe ||
            defer_child || !programs[0].directory || !programs[1].directory || programs[0].count ||
            programs[1].count || ((char *)files[count - 2])[0] == '-' ||
            ((char *)files[count - 1])[0] == '-' ||
            !assign_package_code(service_client_package, (const char *)files[1]))
            fail("--boot-service-client requires scoped storage, package GUID, both image "
                 "directories and two EXE references",
                 0);
        // Keep the existing two reference positions. Only an explicit
        // workspace requests a desktop. A GUID cannot select a mode.
        count -= 1 + gui;
        files += 1 + gui;
    }
    application_child =
        (count == 3 || count == 4) && same_option((char *)files[0], "--application-child");
    if (application_child && count == 4) {
        if (defer_child)
            fail("--application-child already defers one workspace child", 0);
        // The ordinary deferred-pair check below requires a two-window workspace.
        defer_child = 1;
        files++;
        count--;
    }
    if (application_child && (installed || !state_path || !state_scope[0] || !archive_capacity ||
                              media_path || inspect_state))
        fail("--application-child requires scoped package storage and a reference EXE", 0);
    int volume_child =
        application_child || (count == 3 && same_option((char *)files[0], "--volume-child"));
    child_mode = volume_child || (count == 3 && same_option((char *)files[0], "--child"));
    int driver_service =
        (count == 3 || count == 4) && same_option((char *)files[0], "--driver-service");
    // The explicit workspace form composes only the application's
    // window. Slot 1 retains the driver worker and its private IPC rules.
    int pnp_display = count == 4 && same_option((char *)files[0], "--pnp-device");
    if (pnp_display) {
        if (installed || defer_child || media_path || inspect_state || inspect_action ||
            large_exe || service_client_package[0] || programs[1].directory ||
            (state_path && !state_scope[0]) ||
            (!same_option((char *)files[1], "--workspace") &&
             !same_option((char *)files[1], "--workspace-rows") &&
             !same_option((char *)files[1], "--workspace-720") &&
             !same_option((char *)files[1], "--workspace-720-rows")))
            fail("expected a PnP workspace with an application, a driver and optional scoped "
                 "storage",
                 count);
        files++;
        count--;
    }
    pnp_mode = pnp_display || (count == 3 && same_option((char *)files[0], "--pnp-device"));
    if (pnp_mode && state_path && !state_scope[0])
        fail("PnP storage requires a scope", 0);
    device_mode =
        driver_service || pnp_mode || (count == 3 && same_option((char *)files[0], "--device"));
    int group = count >= 3 && count <= 1 + ClientLimit;
    int session = group && same_option((char *)files[0], "--session");
    int tall_rows = group && same_option((char *)files[0], "--workspace-720-rows");
    tall_screen = tall_rows || (group && same_option((char *)files[0], "--workspace-720"));
    int composed_rows = tall_rows || (group && same_option((char *)files[0], "--workspace-rows"));
    workspace =
        tall_screen || composed_rows || (group && same_option((char *)files[0], "--workspace"));
    row_stream = composed_rows || (count == 3 && same_option((char *)files[0], "--desktop-rows"));
    wide_screen =
        workspace || row_stream || (count == 3 && same_option((char *)files[0], "--desktop-wide"));
    desktop = wide_screen || (count == 3 && same_option((char *)files[0], "--desktop"));
    if (defer_child) {
        if (defer_child == 1 && (!workspace || count != 3))
            fail("--defer-child needs a two-program workspace", count);
        if (defer_child == 2 && ((!workspace && !session) || count < 4))
            fail("--defer-children needs a parent and two or three approved programs", count);
        child_mode = 1;
    }
    share_installed = installed && (workspace || session);
    if (installed && !desktop && !session && count != 1)
        fail("--installed needs one PE, a session or a desktop", count);
    if (interactive && !desktop)
        fail("--interactive needs a desktop", count);
    int shared_service = count == 4 && same_option((char *)files[0], "--service-group");
    int start_with_peers = count == 5 && same_option((char *)files[0], "--install-start-with-peers");
    start_installed = start_with_peers || (count == 4 && same_option((char *)files[0], "--install-start-service"));
    split_network = start_with_peers || (count == 4 && same_option((char *)files[0], "--install-with-peers"));
    if (service_cache.bytes && (!start_with_peers || !large_exe || !permit || programs[2].count))
        fail("large service pin requires assigned service, peers and deferred program", 0);
    if (start_with_peers && (!assigned_package[0] || !install_catalog || !programs[2].directory))
        fail("--install-start-with-peers needs assignment, catalog and service image directory", 0);
    if (install_catalog && !split_network)
        fail("--install-catalog requires --install-with-peers", 0);
    if (split_network && (installer_only || !install_slices || programs[peer_slot()].count))
        fail("--install-with-peers requires install slices and an independent network host", 0);
    install_service = split_network || start_installed || (count == 3 && same_option((char *)files[0], "--install-service"));
    install_application = count == 3 && same_option((char *)files[0], "--install-application");
    if (install_application && (!assigned_package[0] || permit || action_count || start_installed ||
                                install_service || install_option_units))
        fail("--install-application needs an assigned MSI without service or custom program "
             "requests",
             0);
    if (assigned_package[0] &&
        (!machine_install() || (start_installed && !start_with_peers) || check_media ||
         query_media || installed || inspect_state || interactive))
        fail("--assign-msi requires a scoped install-service, install-application or "
             "install-with-peers",
             0);
    if (machine_install() && (!state_path || !state_scope[0] || !archive_capacity || !media_path))
        fail(install_application
                 ? "application installation needs scoped package storage and MSI media"
                 : "service installation needs scoped package storage and MSI media",
             0);
    system_services =
        machine_install() || (count == 3 && same_option((char *)files[0], "--system-services"));
    if (resident_actions && !install_slices)
        fail("--retain-msi-dlls needs --install-slices", 0);
    if (install_usage && !install_slices)
        fail("--install-usage needs --install-slices", 0);
    if (install_slices && ((!installer_only && !split_network) || !action_count || !state_path || !state_scope[0] ||
                           interactive || installed || inspect_state || (start_installed && !start_with_peers)))
        fail("--install-slices needs a scoped standalone installer with approved actions", 0);
    if (installer_only && (!system_services || !media_path || start_installed || check_media ||
                           query_media || inspect_state))
        fail("--installer-only needs mounted media and installer services without startup", 0);
    boot_network = count == 4 && same_option((char *)files[0], "--boot-network-service");
    if (service_pipe.ch[0] && !boot_network)
        fail("service pipe requires an approved stored network service", 0);
    if (boot_network && (!state_path || !state_scope[0] || !archive_capacity || media_path))
        fail("network service boot needs scoped package storage without media", 0);
    network_services = system_services || boot_network ||
                       (count == 3 && same_option((char *)files[0], "--network-services"));
    if (system_services)
        configure_group("Dnscache,iphlpsvc,netprofm,WinHttpAutoProxySvc,msiserver");
    else if (network_services)
        configure_group("Dnscache,iphlpsvc,netprofm,WinHttpAutoProxySvc");
    boot_from_volume = service_client_package[0] ||
                       (count == 3 && same_option((char *)files[0], "--boot-installed-service"));
    if (boot_from_volume && !archive_capacity)
        fail("installed service needs scoped package storage", 0);
    if (service_args && !(boot_from_volume || boot_network || start_installed))
        fail("service arguments require an approved installed service", 0);
    boot_service = boot_from_volume || (count == 3 && same_option((char *)files[0], "--boot-service"));
    persistent_service = boot_service || (count == 3 && same_option((char *)files[0], "--persistent-service"));
    if (persistent_service && (!state_path || !state_scope[0]))
        fail("persistent service needs scoped state", 0);
    service_mode = persistent_service || network_services || shared_service || driver_service ||
                   ((count == 3 || count == 4) && same_option((char *)files[0], "--service"));
    if (service_mode && count == 4 && !start_installed && !boot_network && !split_network) {
        if (shared_service)
            configure_group((const char *)files[1]);
        else
            configure_service((const char *)files[1]);
        count--;
        files++;
    }
    if ((start_installed || boot_network) && programs[2].count)
        fail("service startup does not allow separate DLLs", 2);
    unsigned processes = start_with_peers ? 4 : start_installed || boot_network || split_network ? 3
                         : session || workspace ? (unsigned)count - 1
                         : desktop || service_mode || child_mode || device_mode ? 2
                                                                                : 1;
    if (split_network)
        service_filename(&network_image, (const char *)files[peer_slot() + 1]);
    if (service_mode)
        select_service((const char *)files[2]);
    if (processes == 1 && (count < 1 || count > 1 + LibraryLimit || ((char *)files[0])[0] == '-'))
        fail("usage: inchiki [--volume-kib N] [--package-mib SIZE] [--state-scope TENANT/SESSION] "
             "--create-state FILE | "
             "[--volume-kib N] [--package-mib SIZE] --state-scope TENANT/SESSION "
             "--inspect-state FILE [--args STRING] READER | "
             "[--volume-kib N] [--state-scope TENANT/SESSION] [--large-exe] [--keyboard "
             "101|106] [--monitor WxH [--work-area WxH]] [--no-foreground] [--long-names-only] "
             "[--state FILE] [--startup-slices N] [--installer-only] [--install-slices N [--install-usage] "
             "[--retain-msi-dlls] [--install-catalog]] [--assign-msi PACKAGE_GUID] "
             "[--msi-service-pin SIZE SHA256] [--msi-program[-bare] TYPE ACTION GUEST_EXE SIZE "
             "SHA256 ARGS] [--msi-property NAME=0|1 [--msi-property NAME=0|1]] [--msi-action KEY "
             "...] [--msi-media FILE | --query-msi-media FILE | --check-msi-media FILE] [--font "
             "font.ibf] [--args TEXT] "
             "[--process-args INDEX TEXT] [--process-image-dir INDEX NAME] "
             "[--process-dll INDEX lib.dll ...] "
             "[--dll lib.dll ...] [--peer-dll lib.dll ...] [--dynamic] "
             "[--image-dir NAME] [--peer-image-dir NAME] "
             "{a.exe [lib.dll ...] | --installed a.exe | --paged-exe a.exe | "
             "--session a.exe b.exe [c.exe [d.exe]] | "
             "[--interactive] [--installed] --workspace[-720][-rows] a.exe b.exe [c.exe [d.exe]] | "
             "[--interactive] --defer-child [--installed] --workspace[-720][-rows] a.exe b.exe | "
             "--defer-children [--installed] --session|--workspace[-720][-rows] a.exe b.exe c.exe "
             "[d.exe] | "
             "[--interactive] [--installed] --desktop[-wide|-rows] a.exe b.exe | "
             "--child|--volume-child a.exe b.exe | "
             "--application-child [--workspace[-720][-rows]] a.exe b.exe | "
             "--device a.exe d.sys | --pnp-device [--workspace[-720][-rows]] a.exe d.sys | "
             "--driver-service [NAME] a.exe "
             "d.sys | "
             "--service [NAME] a.exe b.exe | --persistent-service a.exe b.exe | --boot-service "
             "a.exe b.exe | "
             "--boot-installed-service a.exe b.exe | "
             "--boot-service-client PACKAGE_GUID [--workspace[-rows]] client.exe service.exe | "
             "[--service-pipe SERVICE/ENDPOINT] --boot-network-service client.exe host.exe "
             "service.exe | "
             "--service-group NAME[,NAME...] a.exe b.exe | "
             "--network-services a.exe host.exe|--system-services a.exe host.exe|"
             "--install-service|--install-application a.exe host.exe|--remove-application GUID "
             "a.exe|"
             "--install-with-peers a.exe "
             "installer.exe network.exe|"
             "--install-start-service a.exe host.exe job.exe|"
             "--install-start-with-peers a.exe installer.exe job.exe network.exe}",
             0);
    headless = !desktop;
    if (no_foreground && !headless)
        fail("--no-foreground requires headless execution", 0);
    if (virtual_width && desktop)
        fail("monitor size requires headless execution", 0);
    if (work_width &&
        (!virtual_width || work_width > virtual_width || work_height > virtual_height))
        fail("work area must fit the specified monitor", 0);
    if (headless && (!processes || offscreen_bytes() > PixelBudget / processes))
        fail("monitor exceeds shared pixel budget", processes);
    if (processes == 1) {
        if (programs[1].count)
            fail("--peer-dll requires a second executable", 1);
        for (long i = 1; i < count; i++)
            approve_library(0, files[i]);
    }
    if (device_mode && programs[1].count)
        fail("cannot load a user DLL into a driver", 1);
    int primary_installed = installed || service_client_package[0];
    unsigned total_libraries = 0;
    for (unsigned i = 0; i < Clients; ++i) {
        if ((programs[i].directory || programs[i].count) && i >= processes)
            fail("no process for image options", i + 1);
        total_libraries += programs[i].count;
        if (suffix[i] && (i >= processes || (i && (child_mode || device_mode || service_mode))))
            fail("no independently launched process for arguments", i + 1);
        int from_volume =
            primary_installed || (i && (volume_child || boot_from_volume)) || job_worker(i);
        if (programs[i].directory && !from_volume)
            fail("image directory requires an installed program", i);
        if (from_volume && programs[i].count && !programs[i].directory)
            fail("installed image has no approved DLL set without an image directory", i);
    }
    if (install_option_units && (!media_path || !system_services || check_media || query_media))
        fail("MSI property requires installer services and mounted media", 0);
    if (action_count && (!media_path || !system_services || !dynamic_set || programs[1].count != action_count))
        fail("MSI action requires mounted media, system services and one dynamic peer DLL per key", 0);
    if (dynamic_set && !total_libraries)
        fail("--dynamic requires a DLL", 0);
    for (unsigned i = 0; i < processes; i++) {
        snapshot_program(i, files[i + (processes > 1)]);
        if (primary_installed || (i && (volume_child || boot_from_volume)) || job_worker(i))
            select_volume_program(i);
        if (service_args && ((i == 1 && boot_from_volume) || job_worker(i))) {
            // The worker receives only the operator's literal text. The
            // broker checks the manifest or stored field before dispatch.
            set_arguments(i, service_args);
            unsigned start = image_paths[i].length + 3; // quoted path, one space
            if (arguments[i].units <= start ||
                !sc_display_name(&approved_service_args, (const u8 *)(arguments[i].line + start),
                                 2 * (arguments[i].units - start)))
                fail("invalid approved service argument suffix", i);
        } else
            set_arguments(i, suffix[i]);
    }
    if (program_slices && !permit &&
        (processes != 1 || total_libraries || desktop || interactive || service_mode ||
         state_path || media_path || inspect_state || inspect_action || install_slices))
        fail("--startup-slices requires one transient process or an approved deferred program", 0);
    if (permit && (!assigned_package[0] || !install_service || (start_installed && !start_with_peers) ||
                   !permit_program(permit, processes, bare_program)))
        fail("invalid deferred program approval", 0);
    if (action_count) {
        action_reads = 1;
        action_credit = 256 * 1024; // bounded FAT and directory overhead
        for (unsigned i = 0; i < action_count; i++)
            action_credit += programs[1].dlls[i].used;
    }
    if (defer_child == 2)
        check_child_names(processes);
    unsigned slot = isolate(processes + !!permit, allocate_worker, prepare_broker_images);
    read_guest_ticks = performance_ticks;
    read_guest_time = wall_ticks;
    // Never send an implicit process query from a restricted worker.
    if (!driver_worker && !job_worker(slot) && !program_worker(slot) &&
        !(split_network && slot == peer_slot()) && !inspect_action && !inspect_state &&
        !removal_package[0])
        read_worker_times = worker_times;
    view_access = section_access;
    view_end = end_access;
    process_id = guest_pid(slot);
    process_session = session_for_slot(slot);
    ImageSet *set = programs + slot;
    if (program_worker(slot)) {
        process_directory = deferred.directory;
        memset(&service_group, 0, sizeof service_group);
        system_services = network_services = service_mode = split_network = 0;
        media_path = 0;
    }
    if (job_worker(slot)) {
        // Only the dedicated system host owns shared ServiceMain threads.
        memset(&service_group, 0, sizeof service_group);
        system_services = network_services = 0;
    }
    if (approved[slot].reference || (service_cache.bytes && job_worker(slot))) {
        receive_volume_image(&set->image, 0);
        for (unsigned i = 0; i < set->count; ++i)
            receive_volume_image(&set->dlls[i], i + 1);
    }
    if (slot == 1 && action_count) {
        for (unsigned i = 0; i < action_count; i++) {
            u32 status = msi_action_snapshot(set->dlls + i, i);
            if (status)
                fail("unapproved MSI action image", status);
        }
        Message seal = {.op = SealActionMedia};
        if (rpc(&seal))
            fail("MSI action read closure", 0);
        reserved_action_library = 1;
        if (install_slices)
            instructions.serial = 1;
    }
    if (program_slices && (program_worker(slot) || (!deferred.slot && !slot)))
        instructions.serial = 1;
    else
        program_slices = 0;
    if (paged_exe || program_worker(slot))
        receive_main_image(&set->image, PagedExeLimit, 1);
    load_set(&set->image, set->dlls);
    if (exe.room > FullExeLimit)
        partition_image_tail(program_slices != 0);
    if (paged_exe || program_worker(slot))
        fill_code_page = request_code_page;
    if (reserved_action_library)
        for (unsigned i = 0; i < library_count; i++)
            if (!tables[i].deferred_base || libraries[i].dependency_count)
                fail("MSI action cannot be an implicit import", i);
    if (driver_worker)
        run_driver(spare_image);
    detect_compatibility();
    invoke_library = call_guest4;
    invoke_destructor = call_guest4;
    init_loader_list(system_bytes + system_room);
    prepare_parameters(slot);
    collect_notices = collect_pending;
    prepare_thread();
    next_startup_call();
    for (;;) {
        instruction();
        thread_boundary();
    }
}
static void thread_boundary(void) {
    // Retirement (thread.h) always requests a yield. Only schedule(),
    // below, clears that request. Check every termination before any
    // switch, including those in a cooperative installer callback.
    if (yield_thread && dispatcher.active) {
        if (service_group.count)
            check_shared_threads();
        else if (!dispatcher.stopped && threads[dispatcher.thread].state == Terminated)
            fail("service thread exited without reporting stop", dispatcher.thread);
    }
    if (!in_callback && (yield_thread || ((thread_count > 1 || pool_pending()) && !--quantum)))
        schedule();
}
_Static_assert(COM_GATE + ComGateCount * GateStride <= GUARD_CHECK,
               "guard and COM entry points cannot overlap");
static void advance_instruction_slice(void) {
    if (program_slices) {
        if (!instructions.serial || instructions.serial >= program_slices || instructions.left ||
            instructions.spent != instructions.serial * StepBurst)
            fail("instruction limit", pc);
        Message ticket = {.op = NextProgramSlice, .a = instructions.serial + 1,
                          .value = instructions.spent};
        if (rpc(&ticket) != instructions.serial + 1)
            fail("program slice mismatch", instructions.serial);
        ++instructions.serial;
        instructions.left = StepBurst;
        return;
    }
    if (!instructions.serial || instructions.serial >= install_slices ||
        !reserved_action_library || !borrowed_package || instructions.left ||
        instructions.spent != instructions.serial * StepBurst)
        fail("instruction limit", pc);
    Message ticket = {.op = NextInstallSlice,
                      .a = instructions.serial + 1,
                      .value = instructions.spent};
    if (rpc(&ticket) != instructions.serial + 1)
        fail("installer slice mismatch", instructions.serial);
    ++instructions.serial;
    instructions.left = StepBurst;
}
// All synthetic returns and call gates are above the first system
// module. Below it even a bad PC can go straight to the CPU's execute
// permission check. The instruction and exception accounting is shared.
_Static_assert(GATE > SYSTEM_START + SystemSpan * SystemLimit, "gate address range");
static int dispatch_special(void) {
    if (pc == TLS_RETURN && in_callback)
        next_startup_call();
    else if (pc == APC_RETURN)
        finish_apc();
    else if (pc == CTRL_GATE)
        next_control_handler();
    else if (pc == MIB_RETURN)
        finish_mib_callback();
    else if (pc == ONCE_RETURN)
        finish_once_callback();
    else if (pc - COM_GATE < ComGateCount * GateStride)
        com_gateway();
    else if (pc == GUARD_CHECK || pc == GUARD_DISPATCH)
        guard_call();
    else if (pc - GUARD_AUX < AuxiliaryGuards * GateStride && !(pc % GateStride))
        unsupported_guard((pc - GUARD_AUX) / GateStride);
    else if (pc == LANGUAGE_GATE)
        fail("direct call to language handler", pc);
    else if (pc == DISPATCH_GATE && dispatcher.active && !running)
        dispatch_command();
    else if (pc == THREAD_RETURN) {
        u64 expected = stack_top(running) - (arm ? 0 : 32);
        if (nesting || in_callback || reg[arm ? 31 : 4] != expected)
            fail("invalid thread return frame", reg[arm ? 31 : 4]);
        if (threads[running].pool_thread)
            finish_pool_work();
        else
            crt_return_thread((u32)reg[0]);
    } else if (pc - GATE < ApiCount * GateStride || direct_service())
        gateway();
    else
        return 0;
    return 1;
}
static void instruction(void) {
    if (!instructions.left)
        advance_instruction_slice();
    if (!debit(&instructions, 1))
        fail("instruction limit", pc);
    fault_pc = pc;
    if (pc < SYSTEM_START || !dispatch_special()) {
        executing = 1;
        if (arm)
            step_arm();
        else
            step_x64();
        executing = 0;
        if (split_count)
            retire_operands(!pending_trap);
        if (transfer_view.slot)
            end_access();
    }
    // Fail-fast is noncontinuable. Do not deliver a pending APC, an
    // exception handler or a DLL callback between the trap and exit.
    if (pending_trap == GuestFailFast) {
        report_fast_fail((u32)reg[arm ? 0 : 1]);
        finish_process(GuestFailFast);
    }
    if ((io_notices || (pending_io && !(instructions.left & 4095))) &&
        threads[running].state != Blocked)
        collect_pending(!io_notices);
    if (pending_trap) {
        u32 code = pending_trap;
        pending_trap = 0;
        unsigned count = (code == GuestAccess || code == GuestGuard) ? 2 : 0;
        dispatch_exception(code, 0, count, count ? (const u8 *)access_parameters : 0, fault_pc,
                           fault_pc, reg[arm ? 31 : 4], 0);
    }
}
