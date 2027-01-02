// One interpreter per PE. Context switches occur only between instructions
// and never in the middle of an API, TLS notification or read-modify-write.
#define TLS_VECTOR (TEB + 0x3000)
#define SLOTS (TEB + 0x1480)
enum {
    ThreadHandle = 0x60000,
    Quantum = 512,
    Runnable = 0,
    Suspended,
    Blocked,
    Terminated,
    PoolIdle
};
typedef struct {
    u64 regs[32], ip, start, parameter, second, third, fourth, waiting_on, until;
    unsigned pool_thread, next_job;
    u8 simd[32][16];
    FloatState floating;
    int z, c, n, v, p, af, df, started, open;
    u32 handle_flags, native_port_pending, crt_owned_handle;
    u32 state, status, join, error_mode, native_wait, alertable, report_yield;
    u64 crt_errno, ucrt_errors, invalid_handler, description;
    u64 tokens[2][2];
    u32 com_depth, com_apartment, dialog_error;
    int priority;
    u32 disable_boost, io_ready, suspensions;
} GuestThread;
_Static_assert((int)ThreadLimit == (int)StackSlots, "stack slot count");
static GuestThread threads[ThreadLimit];
static unsigned mib_active[ThreadLimit];
// A message wake may be only a hint. Keep the original deadline across
// gate retries, with no saved pointers into a guest array of handles.
typedef struct {
    u64 end;
    u32 interest, result;
    int retry;
} MessageWait;
static MessageWait message_waits[ThreadLimit];
static u32 process_id, process_session;
// The broker gave this worker one immutable PID. Never accept a slot
// index from an application or infer it from the executable name.
static unsigned process_slot(void) {
    unsigned slot = process_id / 4 - 1;
    if (slot >= Clients || process_id != guest_pid(slot))
        fail("invalid process slot", process_id);
    return slot;
}
static u32 process_error_mode;
static u32 disable_process_boost, fault_flags;
static u32 service_command;
static unsigned yield_thread, quantum = Quantum, nesting;
static unsigned scheduling_quantum = Quantum;
static void select_scheduling_quantum(unsigned slot) {
    // Long, bounded installer actions otherwise poll every 512 guest
    // instructions while another thread waits. Explicit yields still
    // schedule immediately. Instruction and host resource limits stay fixed.
    scheduling_quantum = install_slices && slot == 1 ? 4096 : Quantum;
    quantum = scheduling_quantum;
}
typedef struct {
    u64 target, base;
    int dll_main;
} LoaderCall;
static LoaderCall callbacks[32];
static unsigned callback_map[4][32];
static u64 dynamic_mask, entry;
static unsigned attached_count, callback_index, notification_reason = 1;
static int in_callback;
// Only the outer, immediate MSI action can suspend its guest frame.
// The caller keeps the borrowed installer handle for the entire call.
static unsigned action_caller;
static const char *action_thread_limit;
static int in_action_body(void) {
    return action_caller == running + 1 && nesting == 1 && !in_callback;
}
// A single outer application WNDPROC can leave its host frame parked
// while a non-alertable guest wait completes. Do not grant that ability
// to unrelated calls by the thread which is currently scheduled.
static unsigned window_caller;
static int in_window_body(void) {
    return window_caller == running + 1 && nesting == 1 && !in_callback;
}
static u32 exit_code;
static u8 tls_template[0x4000];
static unsigned inactive_tls, tls_length, tls_modules, tls_offset[LibraryLimit + 1];
static u32 thread_id(unsigned i) {
    return guest_tid(process_id, i);
}
static _Noreturn void finish_process(u32 status) {
    if (status && action_caller && action_thread_limit) {
        say("inchiki: MSI worker saw CreateThread limit=");
        say(action_thread_limit);
        say("\n");
    }
    // A Unix exit status has only eight bits. Send all 32 Windows bits
    // before exiting, then let the broker signal completion after wait4.
    if ((child_mode && process_slot()) || program_worker(process_slot())) {
        Message m = {.op = ProcessFinished, .a = status};
        if (!rpc(&m))
            fail("child status", status);
    }
    quit(status);
}
static void reset_slot(u64 teb, unsigned slot, int active) {
    unsigned offset = tls_offset[slot];
    unsigned end = slot + 1 == tls_modules ? tls_length : tls_offset[slot + 1];
    u64 target = teb + 0x4000 + offset;
    save(teb + 0x3000 + 8 * slot, 8, active ? target : 0);
    u8 *p = access_at(target, end - offset, W);
    if (active)
        memcpy(p, tls_template + offset, end - offset);
    else
        memset(p, 0, end - offset);
}
static void identity(unsigned index) {
    u64 teb = TEB_AT(index), base = STACK_AT(index);
    save(teb + 8, 8, stack_top(index));
    save(teb + 16, 8, base);
    save(teb + 0x30, 8, teb);
    save(teb + 0x40, 8, process_id);
    save(teb + 0x48, 8, thread_id(index));
    save(teb + 0x60, 8, PEB);
    if (tls_modules) {
        save(teb + 0x58, 8, teb + 0x3000);
        for (unsigned i = 0; i < tls_modules; i++)
            reset_slot(teb, i, !(inactive_tls & (1u << i)));
    }
}
static void image_span(u64 base, u64 va, u64 length, int mode) {
    Module *m = module_at(base);
    if (!m || base != m->va || va - base >= m->extent || length > m->extent - (va - base))
        fail("TLS image span", va);
    if (length)
        access_at(va, length, mode);
}
static void prepare_module_tls(u64 base, u64 directory, u64 bytes) {
    if (!directory)
        return;
    if (bytes != 40)
        fail("TLS directory size", bytes);
    u64 d = base + directory;
    u64 begin = load(d, 8), end = load(d + 8, 8), index = load(d + 16, 8), list = load(d + 24, 8);
    u32 zeroes = load(d + 32, 4), flags = load(d + 36, 4);
    unsigned alignment = flags >> 20;
    if (end < begin || end - begin > sizeof tls_template ||
        zeroes > sizeof tls_template - (end - begin) || (flags & ~0xf00000u) || alignment >= 15 ||
        tls_modules == LibraryLimit + 1)
        fail("TLS template", d);
    unsigned align_mask = alignment ? (1u << (alignment - 1)) - 1 : 15;
    unsigned offset = (tls_length + align_mask) & ~align_mask;
    if (offset >= sizeof tls_template || end - begin + zeroes > sizeof tls_template - offset)
        fail("combined TLS template", d);
    tls_offset[tls_modules] = offset;
    tls_length = offset + (end - begin) + zeroes;
    if (tls_length == offset)
        tls_length++;
    if (end != begin) {
        image_span(base, begin, end - begin, R);
        memcpy(tls_template + offset, access_at(begin, end - begin, R), end - begin);
    }
    image_span(base, index, 4, W);
    save(index, 4, tls_modules++);
    if (list)
        for (;; list += 8) {
            image_span(base, list, 8, R);
            u64 target = load(list, 8);
            if (!target)
                break;
            if (attached_count == 32)
                fail("TLS callback quota", list);
            image_span(base, target, arm ? 4 : 1, X);
            callbacks[attached_count++] = (LoaderCall){target, base, 0};
        }
}
// Slot numbers and callback records remain stable until process exit, even
// when the application drops and later reloads a DLL. Only active callbacks
// participate in process/thread notifications.
typedef struct {
    unsigned first, end, slot, length;
} LibraryEvents;
static LibraryEvents library_events[LibraryLimit];
static unsigned exe_first, exe_end;
static void refresh_notifications(void) {
    for (unsigned reason = 0; reason < 4; reason++) {
        unsigned at = 0;
        for (unsigned i = 0; i < attached; i++) {
            unsigned index = reason == 1   ? attach_order[i]
                             : reason == 2 ? load_order[i]
                                           : attach_order[attached - 1 - i];
            LibraryEvents *e = library_events + index;
            for (unsigned j = e->first; j < e->end; j++)
                callback_map[reason][at++] = j;
        }
        for (unsigned j = exe_first; j < exe_end; j++)
            callback_map[reason][at++] = j;
        attached_count = at;
    }
}
static void prepare_library(unsigned index) {
    Module *m = &libraries[index];
    LibraryEvents *e = library_events + index;
    e->first = attached_count;
    e->slot = tls_modules;
    prepare_module_tls(m->va, m->dir[9], m->size[9]);
    if (tls_modules != e->slot)
        e->length = tls_length - tls_offset[e->slot];
    if (m->entry) {
        if (attached_count == 32)
            fail("DLL loader callback quota", m->entry);
        callbacks[attached_count++] = (LoaderCall){m->entry, m->va, 1};
    }
    e->end = attached_count;
}
// Reuse the unaddressable tail of the loader's existing mapping. The
// guest-visible extent ends at the last validated section. Zero pages
// require no backing for reload, even for a large uninitialized section.
static void copy_writable(unsigned index, int restore) {
    Module *m = &libraries[index];
    u16 *pristine = tables[index].pristine;
    ZeroSection *z = m->zero;
    if (z) {
        // Drop all reservations made by the last attachment. Initial
        // allocations such as TLS indices belong to the pristine image.
        if (restore) {
            for (unsigned i = z->first / ZeroBlock; i < z->end / ZeroBlock; i++)
                if (z->pages[i] * Page >= z->baseline)
                    z->pages[i] = 0;
            z->used = z->baseline;
        } else
            z->baseline = z->used;
    }
    unsigned dense = dense_length(m) / Page;
    unsigned pages = z ? z->used / Page : dense;
    unsigned tail = z ? image_storage(m) / Page : pages;
    for (unsigned page = 0; page < pages; page++) {
        if (page < dense && !(dense_mode(m, page) & W))
            continue;
        u8 *p = m->bytes + page * Page;
        if (restore) {
            if (pristine[page])
                memcpy(p, m->bytes + pristine[page] * Page, Page);
            else
                memset(p, 0, Page);
            continue;
        }
        unsigned i = 0;
        while (i < Page && !p[i])
            i++;
        if (i == Page)
            continue;
        if (z ? tail <= pages : tail >= image_storage(m) / Page)
            fail("DLL reload data quota", index);
        pristine[page] = z ? --tail : tail++;
        memcpy(m->bytes + pristine[page] * Page, p, Page);
    }
    if (z && !restore)
        z->limit = tail * Page;
}
static void prepare_thread(void) {
    entry = pc;
    threads[0].started = 1;
    threads[0].state = Runnable;
    save(PEB + 16, 8, exe.va);
    save(PEB + 0x2c0, 4, process_session); // SessionId in both 64-bit Windows layouts.
    if (arm)
        reg[18] = TEB;
    for (unsigned i = 0; i < attached; i++)
        prepare_library(attach_order[i]);
    exe_first = attached_count;
    prepare_module_tls(exe.va, exe.dir[9], exe.size[9]);
    exe_end = attached_count;
    for (unsigned i = 0; i < library_count; i++) {
        if (!tables[i].deferred_base)
            continue;
        prepare_library(i);
        LibraryEvents *e = library_events + i;
        if (e->length)
            inactive_tls |= 1u << e->slot;
        copy_writable(i, 0);
        libraries[i].va = 0;
    }
    refresh_notifications();
    identity(0);
}
static void setup_call(u64 address, u64 arg, u64 reason, u64 return_to) {
    pc = address;
    u64 top = stack_top(running);
    if (arm) {
        reg[0] = arg;
        reg[1] = reason;
        reg[2] = 0;
        reg[18] = TEB;
        reg[30] = return_to;
        reg[31] = top;
    } else {
        reg[1] = arg;
        reg[2] = reason;
        reg[8] = 0;
        reg[4] = top - 40;
        save(reg[4], 8, return_to);
    }
}
static void begin_thread_entry(GuestThread *t) {
    setup_call(t->start, t->parameter, t->second, THREAD_RETURN);
    reg[arm ? 2 : 8] = t->third;
    if (t->pool_thread)
        reg[arm ? 3 : 9] = t->fourth;
    t->next_job = 0;
}
#include "threadcopy.h"
#include "threadtime.h"
#include "apc.h"
static void start_apc(void);
static void next_startup_call(void) {
    unsigned *order = callback_map[notification_reason];
    if (callback_index && callbacks[order[callback_index - 1]].dll_main &&
        notification_reason == 1 && !(u32)reg[0])
        fail("DllMain refused process attach", callbacks[order[callback_index - 1]].base);
    if (callback_index < attached_count) {
        in_callback = 1;
        LoaderCall call = callbacks[order[callback_index++]];
        setup_call(call.target, call.base, notification_reason, TLS_RETURN);
        if (call.dll_main && notification_reason <= 1)
            reg[arm ? 2 : 8] = PEB; // opaque, non-NULL for static binding and process exit
        return;
    }
    in_callback = 0;
    GuestThread *t = &threads[running];
    switch (notification_reason) {
    case 0:
        finish_process(exit_code);
    case 1:
        // /ENTRY is a real call even when the executable has no CRT.
        setup_call(entry, 0, 0, THREAD_RETURN);
        return;
    case 2:
        begin_thread_entry(t);
        if (apcs[running].count)
            start_apc();
        return;
    case 3: {
        Message retired = {.op = RetireThread, .a = running, .b = t->status};
        if (rpc(&retired))
            fail("thread retirement", running);
        if (t->crt_errno) {
            discard(by_handle(t->crt_errno));
            t->crt_errno = 0;
        }
        if (t->ucrt_errors) {
            discard(by_handle(t->ucrt_errors));
            t->ucrt_errors = 0;
        }
        // Pair this transition with yield_thread so thread_boundary
        // verifies service status before it can choose another thread.
        mark_thread_time(running, 1);
        t->state = Terminated;
        release_thread_name(t);
        thread_memory &= ~(1u << running);
        yield_thread = 1;
        return;
    }
    default:
        fail("TLS reason", notification_reason);
    }
}
static void notify_threads(unsigned reason) {
    notification_reason = reason;
    callback_index = 0;
    next_startup_call();
}
static void exit_process(u32 status) {
    // A nested ExitProcess in DLL_PROCESS_DETACH cannot replace the
    // exit status already chosen by the process. Do not restart the list.
    if (in_callback && notification_reason == 0)
        finish_process(exit_code);
    if (in_callback || !attached_count)
        finish_process(status);
    exit_code = status;
    notify_threads(0);
}
#include "fls.h"
static void end_thread(u32 status) {
    if (in_callback)
        fail("thread exit inside TLS callback", pc);
    if (threads[running].pool_thread)
        fail("thread exit inside pool callback", running);
    if (mib_active[running])
        fail("thread exit inside IP Helper notification", running);
    retire_fiber();
    int others = 0;
    for (unsigned i = 0; i < thread_count; i++)
        others += i != running && threads[i].state != Terminated && threads[i].state != PoolIdle;
    if (!others) {
        exit_process(status);
        return;
    }
    if (sc_waiting)
        sc_exit_thread(running);
    if (timer_waiting)
        timer_exit_thread(running);
    apcs[running].count = apcs[running].deliver = apcs[running].depth = 0;
    threads[running].status = status;
    notify_threads(3);
}
static u64 thread_api(unsigned id, u64 key, u64 value) {
    if (id == ApiGetCurrentThreadId)
        return thread_id(running);
    if (id == ApiGetCurrentProcessId)
        return process_id;
    if (id == ApiFlsAlloc || id == ApiFlsFree || id == ApiFlsSetValue || id == ApiFlsGetValue)
        return fiber_api(id, key, value);
    if (id == ApiTlsAlloc) {
        for (unsigned i = 0; i < 64; i++)
            if (!(dynamic_mask & (1ul << i))) {
                dynamic_mask |= 1ul << i;
                for (unsigned j = 0; j < thread_count; j++)
                    if (thread_memory & (1u << j))
                        save(TEB_AT(j) + 0x1480 + 8 * i, 8, 0);
                return i;
            }
        last_error = 8;
        return 0xffffffffu;
    }
    unsigned i = key;
    if (i >= 64 || !(dynamic_mask & (1ul << i)))
        return error(87);
    if (id == ApiTlsGetValue) {
        last_error = 0;
        return load(SLOTS + 8 * i, 8);
    }
    if (id == ApiTlsFree) {
        dynamic_mask &= ~(1ul << i);
        value = 0;
    }
    save(SLOTS + 8 * i, 8, value);
    return 1;
}
#include "scheduler.h"
