typedef struct {
    u8 *data;
    u64 used;
} Blob;
static unsigned image_room(u64 bytes) {
    // Never use PE fields for pre-isolation allocation. Larger slots
    // provide space for alignment, zero sections and DLL reload data.
    unsigned room = Capacity;
    unsigned limit = bytes > FullExeLimit ? LargeExeLimit
                     : bytes > ImageLimit ? FullExeLimit
                                          : ImageLimit;
    while (room < limit && bytes > room - Capacity / 4)
        room += Capacity;
    return room;
}
static u64 input_room(u64 bytes) {
    unsigned room = image_room(bytes);
    return bytes > Capacity && bytes < room ? room : bytes + 1;
}
// Only a worker may need the padding used to expand a raw image in
// place. After cloning, the broker retains all reference bytes and
// rounds up to a multiple of every supported Linux page size.
static inline u64 reference_room(u64 bytes) {
    u64 mapped = input_room(bytes);
    u64 keep = (bytes + 65535) & ~65535ul;
    return keep < mapped ? keep : mapped;
}
static u8 *file;
static u64 length;
static u64 field(u64 pos, unsigned bytes) {
    if (pos > length || bytes > length - pos)
        fail("truncated PE", pos);
    if (window_size(current)) {
        if (pos >= main_window.raw + WindowSize)
            pos -= WindowSize;
        else if (pos + bytes > main_window.raw)
            fail("file table in paged code", pos);
    }
    return decode(file + pos, bytes);
}

#include "certificate.h"
#include "debugdir.h"
static u64 rva(u64 offset, unsigned bytes) {
    if (offset >= module_room(current) || bytes > module_room(current) - offset)
        fail("invalid RVA", offset);
    return load(current->va + offset, bytes);
}
static int matches(u64 at, const char *s, int fold) {
    for (;; at++, s++) {
        int c = rva(at, 1);
        if (fold && c >= 'A' && c <= 'Z')
            c += 32;
        if (c != *s)
            return 0;
        if (!c)
            return 1;
    }
}
// Preserve each module's binding when another guest module exporting the
// same service is unloaded. Module zero is the application, never a gate.
_Static_assert(SystemLimit <= 64, "service module mask");
static u64 imports[ApiCount];
static int thread_time_requested;
static unsigned symbol(char *out, u64 offset, int fold) {
    for (unsigned i = 0; i < 128; i++) {
        int c = rva(offset + i, 1);
        if (fold && c >= 'A' && c <= 'Z')
            c += 32;
        out[i] = c;
        if (!c && i)
            return i;
        if (c < 33 || c > 126)
            fail("invalid export name", offset);
    }
    fail("long export name", offset);
}
#include "sysimage.h"
#include "loadconfig.h"
#include "delay.h"
#include "exports.h"
#include "rsrc.h"
static u64 resolve(unsigned module, ExportTable *app, u64 name) {
    if (module) {
        for (unsigned i = 0; i < ApiCount; i++)
            if (module_exports(module, i) && matches(name, services[i].name, 0))
                return bind_service(module, i);
    } else {
        for (unsigned i = 0; i < app->count; i++)
            if (app->slots[i].name[0] && matches(name, app->slots[i].name, 0))
                return app->slots[i].address;
    }
    char s[128];
    symbol(s, name, 0);
    say("unsupported import ");
    say(s);
    say(" ");
    fail("name RVA", name);
}
#include "importspan.h"
static void bind_imports(Module *image) {
    current = image;
    const u64 *dir = image->dir, *size = image->size;
    if (!size[1] && !size[12])
        return;
    u64 d = dir[1], iat = dir[12], end = iat + size[12];
    if (size[1] < 40 || size[1] > ImportLimit || size[12] < 16 || size[12] > 4096 || size[12] % 8 ||
        iat % 8)
        fail("import directory", d);
    u64 stop = import_terminator(d, size[1]);
    ImportSpan span = {.begin = d, .extra = stop + 20, .end = d + size[1]};
    if (span.extra != span.end) {
        if (driver_worker)
            fail("extended driver import directory", d);
        for (u64 page = d / Page; page <= (span.end - 1) / Page; page++)
            if (image_mode(image, page) & X)
                fail("executable import extension", d);
    }
    // A descriptor supplies its own FirstThunk RVA. Record assignments
    // by address, including each zero terminator. Commit only after
    // proving that every slot is covered once, in any descriptor order.
    for (u64 page = iat / Page; page <= (end - 1) / Page; page++)
        if (image_mode(image, page) & X)
            fail("executable IAT", iat);
    u64 targets[512], assigned[8] = {0};
    unsigned used = 0;
    for (; d < stop; d += 20) {
        u64 lookup = rva(d, 4), dll = rva(d + 12, 4);
        u64 first = rva(d + 16, 4);
        if (!lookup || rva(d + 4, 8) || first < iat || first >= end || first % 8)
            fail("invalid import descriptor", d);
        int module = owner_of(dll);
        if (span.extra != span.end)
            claim_import_name(&span, dll, 0);
        if (driver_worker != (module == NtKernel))
            fail("user/kernel import mismatch", dll);
        if (module && !driver_worker) {
            link_system(module, !dynamic_set);
            image->system_mask |= 1ul << module;
        }
        ExportTable *app = 0;
        if (!module) {
            char name[128];
            symbol(name, dll, 1);
            unsigned index = find_dll(name, 0);
            if (index == LibraryLimit)
                fail("unsupported DLL", dll);
            app = tables + index;
            add_dependency(image, index);
        }
        for (unsigned i = 0;; i += 8) {
            u64 slot = first + i;
            if (slot >= end)
                fail("invalid thunk", slot);
            unsigned index = (slot - iat) / 8;
            u64 mask = 1ull << (index % 64);
            if (assigned[index / 64] & mask)
                fail("overlapping IAT slot", slot);
            assigned[index / 64] |= mask;
            used++;
            if (span.extra != span.end) {
                claim_import(&span, lookup + i, 8);
                claim_import(&span, slot, 8);
            }
            u64 name = rva(lookup + i, 8);
            if (name != rva(slot, 8))
                fail("invalid thunk", slot);
            if (!name) {
                if (!i)
                    fail("empty import descriptor", d);
                if (span.extra != span.end)
                    claim_descriptor_refs(&span, d, dll, i / 8);
                targets[index] = 0;
                break;
            }
            if (sparse_exports(module) && (name >> 63)) {
                if (!(name & 0xffff) || (name & 0x7fffffffffff0000ul))
                    fail(module == ActiveDs  ? "invalid activeds.dll ordinal"
                         : module == Shlwapi ? "invalid shlwapi.dll ordinal"
                         : module == Msi     ? "invalid msi.dll ordinal"
                                             : "invalid oleaut32.dll ordinal",
                         name);
                unsigned id = numbered_service(module, name & 0xffff);
                if (id == ApiCount)
                    fail(module == ActiveDs  ? "unresolved activeds.dll ordinal"
                         : module == Shlwapi ? "unresolved shlwapi.dll ordinal"
                         : module == Msi     ? "unresolved msi.dll ordinal"
                                             : "unresolved oleaut32.dll ordinal",
                         name & 0xffff);
                targets[index] = bind_service(module, id);
                continue;
            }
            if (!module && (name >> 63)) {
                Export *target = ordinal_export(app, name & ~(1ul << 63));
                if (!target || !target->address)
                    fail("unresolved DLL ordinal", name);
                targets[index] = target->address;
                continue;
            }
            if (name >= module_room(current) - 2)
                fail("ordinal or invalid import", name);
            if (span.extra != span.end)
                claim_import_name(&span, name, 2);
            if (module == Ntdll && matches(name + 2, "__C_specific_handler", 0)) {
                // Used only by the validated unwind dispatcher. Calling
                // this marker as an ordinary function is not supported.
                if (image->handler_slot)
                    fail("duplicate C handler import", slot);
                image->handler_slot = slot;
                targets[index] = LANGUAGE_GATE;
                continue;
            }
            targets[index] = resolve(module, app, name + 2);
        }
    }
    finish_import_span(&span);
    if (used * 8 != size[12])
        fail("IAT size", size[12]);
    for (unsigned i = 0; i < used; i++)
        encode(access_at(current->va + iat + 8 * i, 8, R), 8, targets[i]);
}
static void relocations(u64 delta) {
    const u64 *dir = current->dir, *size = current->size;
    // Map only ordered DIR64 entries and ABSOLUTE padding. Do not patch relocation metadata.
    u64 last = Page;
    u64 end = dir[5] + size[5];
    for (u64 d = dir[5]; d < end;) {
        if (end - d < 8)
            fail("short relocation", d);
        u64 page = rva(d, 4), n = rva(d + 4, 4);
        if (page % Page || n < 8 || n % 4 || n > end - d)
            fail("relocation block", d);
        for (unsigned i = 8; i < n; i += 2) {
            u64 item = rva(d + i, 2);
            if (!(item >> 12))
                continue;
            if (item >> 12 != 10)
                fail("unsupported relocation", item);
            u64 offset = page + (item & 4095);
            if (offset < last || (offset < end && offset + 8 > dir[5]))
                fail("overlapping relocation", offset);
            last = offset + 8;
            u64 original = rva(offset, 8);
            if (delta)
                encode(access_at(current->va + offset, 8, R), 8, original + delta);
        }
        d += n;
    }
}
static int module_overlap(u64 base, unsigned span) {
    if (base < SHARED_USER + Page && SHARED_USER < base + span)
        return 1;
    // An existing small module can lie entirely between the endpoints
    // of a larger allocation. Check the whole half-open interval.
    for (unsigned i = 0; i <= library_count; i++) {
        const Module *m = i ? libraries + i - 1 : &exe;
        if (m->va && base < m->va + module_room(m) && m->va < base + span)
            return 1;
    }
    return 0;
}
static u64 module_base(u64 preferred, int relocatable, int dynamic_base) {
    unsigned room = module_room(current);
    if (!preferred || preferred % 65536 || preferred > STACK - room)
        fail("image base", preferred);
    // In the smallest step size, even a misaligned maximum slot can
    // intersect at most ImageSpanLimit / Capacity + 1 candidates.
    enum { Tries = LibraryLimit * (ImageSpanLimit / Capacity + 1) + 1 };
    u64 delta = preferred <= STACK - (Tries + 2) * (u64)room ? room : -(u64)room;
    u64 base = preferred + (dynamic_base ? delta : 0);
    for (unsigned attempt = 0; attempt < Tries && base && base <= STACK - room; ++attempt) {
        if (!module_overlap(base, room))
            return base;
        if (!relocatable)
            break;
        base += delta;
    }
    fail("module overlap", preferred);
}
typedef struct {
    unsigned va, raw, bytes;
} PeSlice;
// Both the nonempty source intervals and all destinations are disjoint
// and in ascending order. Move left shifts from the front and right
// shifts from the back. A left shift cannot overwrite a pending right
// shift: the latter's entire source ends before its destination ends.
// Clear alignment and BSS gaps only when no live input remains there.
static void place_sections(u8 *data, const PeSlice *s, unsigned count, unsigned headers,
                           unsigned occupied) {
    for (unsigned i = 0; i < count; i++)
        if (s[i].bytes && s[i].va < s[i].raw)
            memmove(data + s[i].va, data + s[i].raw, s[i].bytes);
    for (unsigned i = count; i-- > 0;)
        if (s[i].bytes && s[i].va > s[i].raw)
            memmove(data + s[i].va, data + s[i].raw, s[i].bytes);
    unsigned at = headers;
    for (unsigned i = 0; i < count && at < occupied; i++) {
        unsigned stop = s[i].va < occupied ? s[i].va : occupied;
        memset(data + at, 0, stop - at);
        at = s[i].va + s[i].bytes;
    }
    if (at < occupied)
        memset(data + at, 0, occupied - at);
}
// Planning is inside the filtered worker. Only a fully uninitialized,
// writable, non-executable middle run can be omitted. Keep at least
// one dense page at each end, including the final partially filled page.
// The ordinary section pass must still validate the entire PE.
static ZeroSection zero_sections[1 + LibraryLimit];
static void plan_zero_section(unsigned index, u64 sections, unsigned count, u64 headers,
                              u64 extent) {
    unsigned room = image_storage(current);
    unsigned skipped = window_size(current);
    if (skipped && (extent < main_window.rva + skipped || headers > WindowPrefix ||
                    length <= LargeExeLimit || length > PagedExeLimit || index))
        fail("paged image bounds", extent);
    if (!skipped && extent <= room)
        return;
    if (driver_worker || extent > ImageSpanLimit || headers > room || extent % Page)
        fail("image layout", extent);
    if (skipped && extent - skipped <= room) {
        ZeroSection *z = &zero_sections[index];
        *z = (ZeroSection){.first = extent, .end = extent, .limit = room, .used = extent - skipped};
        current->zero = z;
        current->extent = extent;
        return;
    }
    for (unsigned i = 0; i < count; i++) {
        u64 row = sections + 40 * i;
        u64 va = field(row + 12, 4), memory = field(row + 8, 4), raw = field(row + 16, 4);
        if (va < headers || va + memory > extent)
            continue;
        u64 first = 0;
        unsigned omitted = zero_region(va, memory, raw, field(row + 36, 4), &first);
        if (!omitted || (skipped && first < main_window.rva + skipped) ||
            extent - omitted - skipped + ZeroBlock > room)
            continue;
        u64 end = first + omitted;
        ZeroSection *z = &zero_sections[index];
        *z = (ZeroSection){
            .first = first, .end = end, .limit = room, .used = extent - (end - first) - skipped};
        current->zero = z;
        current->extent = extent;
        return;
    }
    fail("image layout", extent);
}
// The installer can share one pre-filter allocation between small
// loader slots and the stack pool. Never compact a sparse image or an
// in-place snapshot. Keep all guest addresses and slot sizes unchanged.
typedef struct {
    u8 *base;
    unsigned capacity, used;
} ImageArena;
static ImageArena installer_arena;
static int open_slot(Module *m) {
    ImageArena *a = &installer_arena;
    if (!a->base || m->bytes)
        return 0;
    if (a->used > a->capacity || image_slot(m) > a->capacity - a->used || m->retained)
        fail("installer image storage", a->used);
    m->bytes = a->base + a->used;
    return 1;
}
static void close_slot(Module *m, int dll) {
    ImageArena *a = &installer_arena;
    unsigned keep = image_slot(m);
    if (!m->zero) {
        if (!m->extent || m->extent % Page || m->extent > keep)
            fail("installer image size", m->extent);
        keep = m->extent;
        // Binding and TLS setup can modify initially zero pages. Budget
        // for every writable page, including those still zero here.
        if (dll)
            for (unsigned i = 0; i < m->extent / Page && keep < image_slot(m); ++i)
                if (image_mode(m, i) & W)
                    keep += Page;
        m->retained = keep;
    }
    if (a->used > a->capacity || keep > a->capacity - a->used || m->bytes != a->base + a->used)
        fail("installer image tail", keep);
    a->used += keep;
}
static void finish_slots(void) {
    ImageArena *a = &installer_arena;
    if (!a->base)
        return;
    unsigned n = a->capacity - a->used;
    stack_pool_size = n > StackPoolLimit ? StackPoolLimit : n;
    stack_pool = stack_pool_size ? a->base + a->used : 0;
    *a = (ImageArena){0};
}
static void map_pe(Blob *blob, unsigned dll) {
    current = dll ? libraries + dll - 1 : &exe;
    int packing = open_slot(current);
    u64 *dir = current->dir, *size = current->size;
    file = blob->data;
    length = blob->used;
    u64 h = field(60, 4), o = h + 24;
    if (field(0, 2) != 0x5a4d || h < 64 || field(h, 4) != 0x4550)
        fail("PE signature", h);
    unsigned machine = field(h + 4, 2), count = field(h + 6, 2);
    if (machine == 0xa641 || machine == 0xa64e)
        fail(machine == 0xa641 ? "unsupported ARM64EC" : "unsupported ARM64X", machine);
    if (dll && arm != (machine == 0xaa64))
        fail("DLL Machine mismatch", machine);
    arm = machine == 0xaa64;
    if (!arm && machine != 0x8664)
        fail("unsupported Machine", machine);
    unsigned subsystem = field(o + 68, 2);
    if (driver_worker && (dll || subsystem != 1))
        fail("expected native driver PE", subsystem);
    if ((field(h + 22, 2) & 0x2002) != (dll ? 0x2002 : 2) || !count || count > 96 ||
        field(h + 20, 2) != 240 || field(o, 2) != 0x20b ||
        (!driver_worker && !dll && subsystem != 3 && subsystem != 2) || field(o + 108, 4) != 16)
        fail("expected PE32+ executable", o);
    if (!dll) {
        default_stack_reserve = field(o + 72, 8);
        default_stack_commit = field(o + 80, 8);
    }
    u32 major = field(o + 48, 2), minor = field(o + 50, 2);
    current->machine = machine;
    current->subsystem = subsystem;
    current->required_version = (major << 16) | minor;
    current->subsystem_version = ((major & 255) << 8) | (minor & 255);
    u64 preferred = field(o + 24, 8);
    int movable = !!field(o + 112 + 5 * 8, 4);
    if (movable && (field(h + 22, 2) & 1))
        fail("relocations stripped", preferred);
    u64 headers = field(o + 60, 4), extent = field(o + 56, 4), section = o + 240;
    plan_zero_section(dll, section, count, headers, extent);
    current->va = module_base(preferred, movable, movable && (field(o + 70, 2) & 64));
    if (!current->va || current->va % 65536 || current->va > STACK - module_room(current) ||
        extent > module_room(current) || field(o + 32, 4) != Page || field(o + 36, 4) != 512 ||
        headers % 512 || headers > length || headers > extent || headers < section + 40 * count)
        fail("image layout", current->va);
    int in_place = current->bytes == file;
    unsigned hole = window_size(current), found = 0;
    if (hole && !in_place)
        fail("paged image needs private input", length);
    PeSlice slices[96];
    if (!in_place)
        memcpy(current->bytes, file, headers);
    u64 next = (headers + 4095) & ~4095ul, raw_end = headers;
    for (unsigned i = 0; i < next / Page; i++)
        set_image_mode(current, i, R);
    for (unsigned i = 0; i < count; i++, section += 40) {
        u64 va = field(section + 12, 4), mem = field(section + 8, 4);
        u64 raw = field(section + 20, 4), n = field(section + 16, 4),
            flags = field(section + 36, 4);
        if (n > mem)
            mem = n;
        if (!mem || va != next || va + mem > extent || n % 512 ||
            (n && (raw % 512 || raw < raw_end || raw + n > length)))
            fail("section bounds", va);
        unsigned mode = R | ((flags >> 30) & 2) | ((flags >> 27) & 4);
        if (!(flags & 0x40000000) || mode == 7)
            fail("section protection", flags);
        next = (va + mem + 4095) & ~4095ul;
        u64 dest = va, stop = next;
        const ZeroSection *z = current->zero;
        if (z && next > z->first) {
            if (va >= z->end)
                dest -= z->end - z->first;
            else if (mode != (R | W) || va + n > z->first || next < z->end)
                fail("invalid sparse section", va);
            stop -= z->end - z->first;
        }
        u64 source = raw, copy = n;
        if (hole && next > main_window.rva) {
            if (va >= main_window.rva + hole) {
                dest -= hole;
                if (n) {
                    if (raw < main_window.raw + hole)
                        fail("paged image section order", raw);
                    source -= hole;
                }
            } else {
                if (mode != (R | X) || found || va >= main_window.rva ||
                    raw >= main_window.raw || raw + n <= main_window.raw + hole ||
                    va + main_window.raw - raw != main_window.rva)
                    fail("paged code section", va);
                found = 1;
                copy -= hole;
            }
            stop -= hole;
        }
        if (copy && hole && (source > length - hole || copy > length - hole - source))
            fail("paged file range", source);
        if (stop > image_storage(current) || dest > stop || copy > stop - dest)
            fail("section storage bounds", va);
        for (u64 j = dest / Page; j < stop / Page; j++)
            set_image_mode(current, j, mode);
        if (in_place)
            slices[i] = (PeSlice){dest, source, copy};
        else if (n)
            memcpy(current->bytes + dest, file + raw, n);
        if (n)
            raw_end = raw + n;
    }
    if (next != extent || (hole && !found))
        fail("SizeOfImage", extent);
    certificate_table(field(o + 112 + 4 * 8, 4), field(o + 116 + 4 * 8, 4), raw_end);
    if (!driver_worker)
        debug_directory(o + 240, count, o + 112);
    current->extent = extent;
    if (in_place) {
        unsigned dense = dense_length(current);
        unsigned retained = length - hole;
        place_sections(file, slices, count, headers, dense < retained ? dense : retained);
    }
    for (unsigned i = 0; i < 16; i++) {
        if (i == 4) {
            // This loader-side array contains only in-memory directories.
            dir[i] = size[i] = 0;
            continue;
        }
        dir[i] = field(o + 112 + 8 * i, 4);
        size[i] = field(o + 116 + 8 * i, 4);
        if (!dir[i] && !size[i])
            continue;
        if (i != 1 && (i != 2 || driver_worker) && i != 3 && i != 5 && (i != 6 || driver_worker) &&
            (i != 9 || driver_worker) && (i != 10 || driver_worker) && i != 12 &&
            (i != 13 || driver_worker) && (!dll || i != 0))
            fail("unsupported directory", i);
        if (dir[i] < headers || !size[i] || dir[i] + size[i] > extent)
            fail("directory bounds", i);
        access_at(current->va + dir[i], size[i], R);
    }
    relocations(current->va - preferred);
    if (!driver_worker)
        load_config(current, dll, field(o + 70, 2), o + 240, count);
    validate_delay_imports(headers);
    u64 address = field(o + 16, 4);
    if (address || !dll) {
        if (address >= extent || (arm && address % 4))
            fail("entry outside image or unaligned", address);
        current->entry = current->va + address;
        if (hole)
            executable_span(current, address, arm ? 4 : 1);
        else
            access_at(current->entry, arm ? 4 : 1, X);
    }
    if (dll)
        read_exports(dll - 1);
    if (packing)
        close_slot(current, dll);
}
static void load_set(Blob *main_image, Blob *dependencies) {
    map_pe(main_image, 0);
    if (!driver_worker) {
        initialize_shared_user();
        link_system(Ntdll, 1);
        link_system(KernelBase, 1);
    }
    for (unsigned i = 0; i < library_count; i++)
        map_pe(dependencies + i, i + 1);
    finish_slots();
    // An unused per-image seed must not survive startup.
    unsigned deferred_guard = 0;
    if (dynamic_set)
        for (unsigned i = 0; i < library_count; ++i)
            deferred_guard |= libraries[i].loader_cookie;
    unsigned clear = InitialCookies + (deferred_guard ? 0 : ReloadCookies);
    for (unsigned i = 0; i < clear; ++i)
        ((volatile u64 *)process_random.cookie)[i] = 0;
    for (unsigned i = 0; i < library_count; i++)
        for (unsigned j = 0; j < tables[i].count; j++)
            if (tables[i].slots[j].forward[0])
                follow_export(i, tables[i].slots + j);
    for (unsigned i = 0; i < library_count; i++)
        bind_imports(&libraries[i]);
    bind_imports(&exe);
    validate_resources(&exe);
    for (unsigned i = 0; i < library_count; i++)
        validate_resources(libraries + i);
    FunctionBudget budget = {0};
    prepare_functions(&exe, exe.dir[3], exe.size[3], &budget);
    for (unsigned i = 0; i < library_count; i++)
        prepare_functions(&libraries[i], libraries[i].dir[3], libraries[i].size[3], &budget);
    check_library_set();
    if (dynamic_set) {
        u64 required = active_imports();
        for (unsigned i = 1; i < SystemLimit; i++) {
            if (required & (1ul << i))
                permanent[i] = 1;
            else if (systems[i].va && !permanent[i]) {
                systems[i].va = 0;
                enable_exports(i, 0);
            }
        }
    }
    pc = exe.entry;
    reg[arm ? 31 : 4] = STACK + StackSize - (arm ? 0 : 40);
}
