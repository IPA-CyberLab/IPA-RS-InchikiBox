// All addresses in the CPU and loader are guest integers.
enum { R = 1, W = 2, X = 4, Page = 4096, Capacity = 2 * 1024 * 1024, ImageLimit = 4 * Capacity,
       StackSize = 65536 };
#define STACK 0x700000000000ul
#define GATE 0x710000000000ul
#define DRIVER_POOL 0xffffa00000000000ul
static u8 *(*driver_access)(u64, u64, int);
#define MAIN_TEB (STACK + 0x20000ul)
#define WINDOW_INPUT (STACK + 0x1800000ul)
static u8 *incoming_bytes;
static unsigned incoming_length;
#define AUX_STACK (STACK + 0x2000000ul)
#define STRIDE 0x20000ul
#define SMALL_STACK(i) ((i) ? AUX_STACK + ((i) - 1ul) * STRIDE : STACK)
#define STACK_AT(i) stack_floor(i)
#define TEB_AT(i) ((i) ? SMALL_STACK(i) + StackSize : MAIN_TEB)
#define TEB TEB_AT(running)
#define PEB (MAIN_TEB + 0x2000ul)
#define STATIC_TLS (TEB + 0x4000ul)
#define LOADER_DATA (STACK + 0x30000ul)
#define VARIABLES (STACK + 0x40000ul)
// WNDCLASS menu names are accessible to the caller of GetClassInfo.
// Keep a copy on a read-only guest page, isolated from the class records.
#define CLASS_MENUS (STACK + 0x50000ul)
static u8 *class_menu_page;
#define COM_TABLE (STACK + 0x60000ul)
#define COM_CODE (COM_TABLE + Page)
// One pair for classic COM and one for WinRT. A worker exposes only
// the pairs that have been initialized, with distinct guest permissions.
enum { ComPairs = 2, ComStride = 2 * Page };
static unsigned com_pages;
static u8 com_data[ComPairs * Page], com_code[ComPairs * Page];
_Static_assert(COM_TABLE + ComPairs * ComStride <= STACK + 0x70000ul, "COM page reservation");
static u8 var_page[Page];
static unsigned var_size;
#include "imagecount.h"
// Reserve whole guest pages for all possible list entries. Only visited
// pages become resident. Keep entry addresses independent of load order.
enum {
    LoadedLimit = SystemLimit + LibraryLimit,
    EntryStride = 768,
    EntryBase = 256,
    LoaderSpan = (EntryBase + LoadedLimit * EntryStride + Page - 1) / Page * Page
};
_Static_assert(LOADER_DATA + LoaderSpan <= VARIABLES, "loader and environment bounds");
static u8 *loader_bytes;
static void (*render_loader)(void);
#include "viewlayout.h"
#include "diblayout.h"
typedef struct {
    unsigned length, rights;
} GuestView;
static GuestView mappings[ViewCount];
static u8 *(*view_access)(u64, u64, int);
static void (*view_end)(void);
static int permitted_view(u64 addr, u64 n, int mode) {
    u64 delta = addr - VIEW_BASE;
    if (delta >= VIEW_SPAN)
        return 0;
    GuestView *v = &mappings[delta / ViewStep];
    unsigned start = delta % ViewStep;
    return (v->rights & mode) == (unsigned)mode && start < v->length && n <= v->length - start;
}
#include "arena.h"
static u8 environment[0x8000];
static unsigned running, thread_count = 1, thread_memory = 1;
static u8 *extra_stack;
enum { SystemSpan = 65536, SystemText = Page, SystemData = 7 * Page };
typedef struct {
    struct ZeroSection *zero;
    u8 *read_only; // optional one-bit restrictions for writable PE data
    u8 *bytes, modes[SystemSpan / Page];
    unsigned room, retained;
    u64 va, entry, dir[16], size[16];
    u32 functions_rva, function_count, extent, handler_slot, required_version;
    u32 guard_table, guard_count, guard_dispatch, guard_flags;
    u32 loader_cookie, activated;
    u16 subsystem_version, subsystem, machine;
    unsigned dependencies[LibraryLimit], dependency_count;
    u64 system_mask;
} Module;
static Module exe, libraries[LibraryLimit], *current = &exe;
static unsigned library_count;
#define SYSTEM_START (STACK + 0x100000000ul)
static Module systems[SystemLimit];
static void (*build_system_image)(unsigned);
#include "imagepages.h"
static Module *module_at(u64 ip) {
    if (ip - SYSTEM_START < SystemSpan * SystemLimit) {
        Module *m = systems + (ip - SYSTEM_START) / SystemSpan;
        return m->va ? m : 0;
    }
    if (exe.va && ip - exe.va < module_room(&exe))
        return &exe;
    for (unsigned i = 0; i < library_count; i++)
        if (libraries[i].va && ip - libraries[i].va < module_room(libraries + i))
            return &libraries[i];
    return 0;
}
static u8 stack[StackSize];
#include "faultsite.h"
static u64 pc, reg[32];
enum {
    GuestGuard = 0x80000001u,
    GuestBreakpoint = 0x80000003u,
    GuestFailFast = 0xc0000409u,
    GuestAccess = 0xc0000005u,
    GuestStackOverflow = 0xc00000fdu,
    GuestIllegal = 0xc000001du,
    GuestDivide = 0xc0000094u
};
enum { X64UserCs = 0x33 };
static u32 pending_trap;
static const char *access_reason;
static u64 access_parameters[2];
static unsigned handler_count, has_scopes;
static u64 top_filter;
#include "processor.h"
// KUSER_SHARED_DATA is a guest-only view. Enabling a field does not
// expose adjacent offsets, a host page or any kernel alias.
#define SHARED_USER 0x7ffe0000ul
enum { FeatureOffset = 0x274, FeatureCount = 64 };
static u8 user_features[FeatureCount];
static u64 (*read_guest_time)(int local);
enum { InterruptOffset = 8, SystemOffset = 20, SharedClockEnd = 32 };
static u8 shared_times[SharedClockEnd - InterruptOffset];
static int shared_user;
static void initialize_shared_user(void) {
    for (unsigned i = 0; i < FeatureCount; ++i)
        user_features[i] = processor_feature(i);
    shared_user = 1;
}
#include "fpstate.h"
static u8 vectors[32][16];
static u64 reservation;
static unsigned exclusive_bytes;
#include "encoding.h"
#include "fxarea.h"
#include "threadstack.h"
#include "gueststack.h"
// A KSYSTEM_TIME holds LowPart, High1Time and High2Time. Read the
// broker once per field per access, including on an unaligned load.
static void put_shared_time(u8 *out, u64 ticks) {
    encode(out, 8, ticks);
    encode(out + 8, 4, ticks >> 32);
}
static u8 *shared_clock_view(u64 offset, u64 n) {
    if (offset < InterruptOffset || offset >= SharedClockEnd || !n ||
        n > SharedClockEnd - offset || !read_guest_ticks || !read_guest_time)
        return 0;
    _Static_assert(GuestFrequency == 10000000, "100 ns units");
    if (offset < SystemOffset)
        put_shared_time(shared_times, cpu_ticks());
    if (offset + n > SystemOffset)
        put_shared_time(shared_times + (SystemOffset - InterruptOffset), read_guest_time(0));
    return shared_times + (offset - InterruptOffset);
}
// Only the CPU may turn a rejected memory operation into a continuable
// guest exception. Loader, API and broker checks always fail closed.
static u8 *memory_exception(u32 code, u64 addr, int mode) {
    access_parameters[0] = mode & X ? 8 : mode & W ? 1 : 0;
    access_parameters[1] = addr;
    pending_trap = code;
    return 0;
}
// A Win32 string setter can conditionally include a trailing terminator.
// Its optional lookahead is restricted to one readable private span and
// must never consume a guard page, acquire a view or inject a CPU fault.
enum { OptionalRead = 2 };
static u8 *address_fault(const char *reason, u64 addr, int mode, int cpu) {
    if (cpu == OptionalRead)
        return 0;
    if (!cpu || (!handler_count && !top_filter && !has_scopes))
        fail(reason, addr);
    access_reason = reason;
    return memory_exception(GuestAccess, addr, mode);
}
static u8 *image_address(u64 addr, u64 n, int mode, int cpu) {
    Module *region = module_at(addr);
    if (!region || (cpu == OptionalRead && !region->bytes))
        return address_fault("guest address", addr, mode, cpu);
    u64 off = addr - region->va;
    unsigned limit = region->va >= SYSTEM_START ? SystemSpan : module_room(region);
    if (n && n <= limit - off) {
        for (u64 i = off / Page; i <= (off + n - 1) / Page; i++)
            if ((mapped_mode(region, i) & mode) != (unsigned)mode)
                return address_fault("page permission",
                                     i == off / Page ? addr : region->va + i * Page, mode, cpu);
        if (!region->bytes && region->va >= SYSTEM_START)
            build_system_image((region->va - SYSTEM_START) / SystemSpan);
        if (region->zero) {
            if (off < region->zero->end && off + n > region->zero->first)
                return zero_span(region, off, n, cpu == OptionalRead);
            if (window_size(region) && off < main_window.rva + WindowSize &&
                off + n > main_window.rva)
                return code_span(off, n, cpu == 1, cpu == OptionalRead);
            return image_table(region, off, n);
        }
        if (region->retained && (off >= region->extent || n > region->extent - off))
            return address_fault("image storage bounds", addr, mode, cpu);
        return region->bytes + off;
    }
    return address_fault("guest address", addr, mode, cpu);
}
static u8 *protected_stack_access(unsigned i, u64 addr, u64 n, int mode, int cpu) {
    if (cpu == 1 && !(mode & X) && n <= stack_top(i) - addr && consume_stack_guard(i, addr))
        return memory_exception(GuestStackOverflow, addr, mode);
    return address_fault("protected guest stack", addr, mode, cpu);
}
static u8 *resolve_address(u64 addr, u64 n, int mode, int cpu) {
    if (cpu == OptionalRead && mode != R)
        fail("optional memory access mode", mode);
    if (exclusive_bytes && (mode & W) && n && addr < reservation + exclusive_bytes &&
        (addr >= reservation || reservation - addr < n))
        exclusive_bytes = 0;
    if (addr - SHARED_USER < Page) {
        u64 offset = addr - (SHARED_USER + FeatureOffset);
        if (shared_user && mode == R && offset < FeatureCount && n && n <= FeatureCount - offset)
            return user_features + offset;
        if (shared_user && mode == R) {
            u8 *value = shared_clock_view(addr - SHARED_USER, n);
            if (value)
                return value;
        }
        return address_fault("guest address", addr, mode, cpu);
    }
    // Apart from the shared user page above, only PE mappings can
    // address this low range. Always recheck the current page policy.
    if (addr < STACK)
        return image_address(addr, n, mode, cpu);
    u64 off = addr - STACK;
    if ((thread_memory & 1) && !(mode & X) && off < StackSize && n <= StackSize - off) {
        if (stack_protected(0, addr))
            return protected_stack_access(0, addr, n, mode, cpu);
        return stack + off;
    }
    off = addr - MAIN_TEB;
    if (!(mode & X) && off < sizeof environment && n <= sizeof environment - off)
        return environment + off;
    off = addr - LOADER_DATA;
    if (loader_bytes && !(mode & X) && off < LoaderSpan && n <= LoaderSpan - off) {
        if (render_loader)
            render_loader();
        return loader_bytes + off;
    }
    off = addr - VARIABLES;
    if (var_size && !(mode & X) && off < Page && n <= Page - off)
        return var_page + off;
    off = addr - CLASS_MENUS;
    if (class_menu_page && mode == R && off < Page && n <= Page - off)
        return class_menu_page + off;
    off = addr - COM_TABLE;
    if (off < com_pages * ComStride) {
        unsigned pair = off / ComStride, index = off % Page;
        if (n > Page - index)
            return address_fault("COM page boundary", addr, mode, cpu);
        if (off % ComStride < Page) {
            if (mode == R)
                return com_data + pair * Page + index;
        } else if (mode == R || mode == X || mode == (R | X))
            return com_code + pair * Page + index;
        return address_fault("COM page permission", addr, mode, cpu);
    }
    if (addr - WIDE_STACKS < StackSlots * StackInterval) {
        unsigned index = (addr - WIDE_STACKS) / StackInterval;
        if (index && index < thread_count && (thread_memory & (1u << index)) &&
            stack_regions[index].reserve && stack_protected(index, addr))
            return protected_stack_access(index, addr, n, mode, cpu);
        u8 *p = wide_stack_address(addr, n, mode, cpu);
        return p ? p : address_fault("thread stack bounds", addr, mode, cpu);
    }
    off = addr - AUX_STACK;
    if (!(mode & X) && off < (thread_count - 1) * STRIDE) {
        unsigned index = off / STRIDE + 1;
        u64 local = off % STRIDE;
        if ((thread_memory & (1u << index)) && !stack_regions[index].reserve &&
            stack_protected(index, addr))
            return protected_stack_access(index, addr, n, mode, cpu);
        if ((thread_memory & (1u << index)) &&
            ((!stack_regions[index].reserve && local < StackSize && n <= StackSize - local) ||
             (local >= StackSize && local < StackSize + sizeof environment &&
              n <= StackSize + sizeof environment - local)))
            return extra_stack + off;
        return address_fault("inactive thread memory or stack bounds", addr, mode, cpu);
    }
    off = addr - WINDOW_INPUT;
    if (incoming_bytes && off < incoming_length && n <= incoming_length - off && mode == R)
        return incoming_bytes + off;
    off = addr - HEAP_BASE;
    if (off < heap_capacity) {
        Block *b = containing(off);
        // Private copies are never mapped to the guest. Getters return a
        // separate, caller-owned allocation from the same bounded arena.
        if (!b || b->kind == WinRtValues || b->kind == ThreadNameStorage || (mode & X) ||
            (b->owned && (mode & W)) || n > b->span - (off - b->offset))
            return address_fault("heap bounds", addr, mode, cpu);
        return pool + off;
    }
    if (sparse_address(addr)) {
        u64 fault = addr;
        u32 protect = 0;
        u8 *p = sparse_backing(addr, n, mode, &fault, &protect);
        if (p || cpu == OptionalRead)
            return p;
        if (protect == ~0u) {
            // sparse_backing has checked the complete committed span
            // and each page's protection before attempting residency.
            if (cpu == 1 && (n <= 32 || n == FxImageBytes) && (p = split_operand(addr, n, mode)))
                return p;
            return address_fault(resident_failure(addr, n), fault, mode, cpu);
        }
        if (cpu && (protect & GuardPage)) {
            u64 base = fault & ~(u64)(Page - 1);
            if (!change_runs(base, base + Page, protect & ~GuardPage, 0))
                return address_fault("guard page metadata capacity", fault, mode, cpu);
            if (!handler_count && !top_filter && !has_scopes)
                fail("unhandled guard page", fault);
            access_reason = "guard page";
            return memory_exception(GuestGuard, fault, mode);
        }
        return address_fault("private page permission", fault, mode, cpu);
    }
    off = addr - VIRTUAL_BASE;
    if (off < VirtualBytes) {
        if (!virtual_access(off, n, mode)) {
            if (cpu == OptionalRead)
                return 0;
            // The longest CPU operand spans at most two guest pages.
            unsigned i = off / Page;
            if (cpu && (virtual_mode(virtual_pages[i].protect) & mode) == (unsigned)mode) {
                addr = (addr & ~(u64)(Page - 1)) + Page;
                i++;
            }
            if (cpu && i < VirtualPages && (virtual_pages[i].protect & GuardPage)) {
                virtual_pages[i].protect &= ~GuardPage;
                if (!handler_count && !top_filter && !has_scopes)
                    fail("unhandled guard page", addr);
                access_reason = "guard page";
                return memory_exception(GuestGuard, addr, mode);
            }
            return address_fault("private page permission", addr, mode, cpu);
        }
        return private_bytes + off;
    }
    if (cpu == OptionalRead && (addr - VIEW_BASE < VIEW_SPAN || addr - DRIVER_POOL < 0x4000))
        return 0;
    if (addr - DIB_BASE < DIB_RANGE) {
        u8 *bits = dib_range(addr, n, mode);
        return bits ? bits : address_fault("DIB page bounds", addr, mode, cpu);
    }
    if (addr - VIEW_BASE < VIEW_SPAN && view_access) {
        if (cpu && !view_end)
            fail("missing mapped view release", addr);
        if (cpu && !permitted_view(addr, n, mode))
            return address_fault("mapped view access", addr, mode, cpu);
        return view_access(addr, n, mode);
    }
    if (addr - DRIVER_POOL < 0x4000 && driver_access)
        return driver_access(addr, n, mode);
    return image_address(addr, n, mode, cpu);
}
// Validation of function ranges and entry points only needs permission
// checks. Do not copy, dereference or decode instructions at this stage.
static void executable_span(Module *m, u64 start, u64 n) {
    if (!n || start >= m->extent || n > m->extent - start)
        fail("executable range bounds", start);
    for (u64 i = start / Page; i <= (start + n - 1) / Page; i++)
        if (!(mapped_mode(m, i) & X))
            fail("page permission", m->va + (i == start / Page ? start : i * Page));
}
static u8 *access_at(u64 addr, u64 n, int mode) {
    return resolve_address(addr, n, mode, 0);
}
// Below STACK only PE images can supply executable pages. Remember a
// module slot, never a host pointer, fetched bytes or cached permissions.
// An unload/reload at the same VA or a page policy change is visible on
// the very next fetch. Use the general path for faults and split reads.
static inline u8 *image_fetch(u64 addr, unsigned n) {
    static unsigned hint;
    if (addr >= STACK || addr - SHARED_USER < Page || n > Page - addr % Page)
        return 0;
    const Module *m = hint && hint <= library_count ? libraries + hint - 1 : &exe;
    u64 off = addr - m->va;
    if (!m->va || off >= m->extent) {
        m = module_at(addr);
        if (!m)
            return 0;
        hint = m == &exe ? 0 : 1 + (unsigned)(m - libraries);
        off = addr - m->va;
    }
    if (!m->bytes || m->va % Page || off >= m->extent || n > m->extent - off ||
        off >= module_room(m) || n > module_room(m) - off ||
        !(mapped_mode(m, off / Page) & X))
        return 0;
    if (window_size(m) && off - main_window.rva < WindowSize)
        return code_page((off - main_window.rva) / Page) + off % Page;
    return image_table(m, off, n);
}
// Each instruction checks its complete operand before committing any
// architectural changes. A null result terminates this instruction only.
static u8 *cpu_access(u64 addr, unsigned n, int mode) {
    if (!n || n > 32)
        fail("CPU transfer length", n);
    if (mode == X) {
        u8 *bytes = image_fetch(addr, n);
        if (bytes)
            return bytes;
    }
    return resolve_address(addr, n, mode, 1);
}
static u64 load(u64 a, unsigned n) {
    return decode(access_at(a, n, R), n);
}
static void save(u64 a, unsigned n, u64 v) {
    encode(access_at(a, n, W), n, v);
}
static u64 sext(u64 x, unsigned bits) {
    u64 sign = 1ul << (bits - 1);
    return ((x & (2 * sign - 1)) ^ sign) - sign;
}
