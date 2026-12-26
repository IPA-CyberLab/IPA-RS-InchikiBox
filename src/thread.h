// One interpreter per PE. Context switches occur only between instructions
// and never in the middle of an API, TLS notification or read-modify-write.
#define TLS_VECTOR (TEB + 0x3000)
#define SLOTS (TEB + 0x1480)
enum { ThreadHandle = 0x60000, Quantum = 512, Runnable = 0, Suspended, Blocked, Terminated };
typedef struct {
    u64 regs[32], ip, start, parameter, second, waiting_on, until;
    u8 simd[32][16];
    FloatState floating;
    int z, c, n, v, p, started, open;
    u32 state, status, join, error_mode, native_wait;
} GuestThread;
static GuestThread threads[ThreadLimit];
static u32 process_id;
static u32 process_error_mode;
static u32 service_command;
static unsigned yield_thread, quantum = Quantum, nesting;
typedef struct {
    u64 target, base;
    int dll_main;
} LoaderCall;
static LoaderCall callbacks[32];
static unsigned callback_map[4][32];
static u64 dynamic_mask, entry;
static unsigned attached_count, callback_index, notification_reason = 1;
static int in_callback;
static u32 exit_code;
static u8 tls_template[0x4000];
static unsigned tls_length, tls_modules, tls_offset[LibraryLimit + 1];
static u32 thread_id(unsigned i) {
    return guest_tid(process_id, i);
}
static _Noreturn void finish_process(u32 status) {
    // A Unix exit status has only eight bits. Send all 32 Windows bits
    // before exiting, then let the broker signal completion after wait4.
    if (child_mode && process_id == guest_pid(1)) {
        Message m = {.op = ProcessFinished, .a = status};
        if (!rpc(&m))
            fail("child status", status);
    }
    quit(status);
}
static void identity(unsigned index) {
    u64 teb = TEB_AT(index), base = STACK_AT(index);
    save(teb + 8, 8, base + StackSize);
    save(teb + 16, 8, base);
    save(teb + 0x30, 8, teb);
    save(teb + 0x40, 8, process_id);
    save(teb + 0x48, 8, thread_id(index));
    save(teb + 0x60, 8, PEB);
    if (tls_modules) {
        save(teb + 0x58, 8, teb + 0x3000);
        for (unsigned i = 0; i < tls_modules; i++)
            save(teb + 0x3000 + 8 * i, 8, teb + 0x4000 + tls_offset[i]);
        if (tls_length)
            memcpy(access_at(teb + 0x4000, tls_length, W), tls_template, tls_length);
    }
}
static void image_span(u64 base, u64 va, u64 length, int mode) {
    if (va - base >= Capacity || length > Capacity - (va - base))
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
static void prepare_thread(void) {
    entry = pc;
    threads[0].started = 1;
    threads[0].state = Runnable;
    save(PEB + 16, 8, exe.va);
    if (arm)
        reg[18] = TEB;
    unsigned first[LibraryLimit], end[LibraryLimit];
    for (unsigned i = 0; i < library_count; i++) {
        unsigned index = attach_order[i];
        Module *m = &libraries[index];
        first[index] = attached_count;
        prepare_module_tls(m->va, m->dir[9], m->size[9]);
        if (m->entry) {
            if (attached_count == 32)
                fail("DLL loader callback quota", m->entry);
            callbacks[attached_count++] = (LoaderCall){m->entry, m->va, 1};
        }
        end[index] = attached_count;
    }
    prepare_module_tls(exe.va, exe.dir[9], exe.size[9]);
    // Windows notifies dependencies first for process attach. A new
    // thread observes load order. Detach reverses process initialization.
    // A module's TLS callbacks precede its DllMain for all four reasons.
    for (unsigned reason = 0; reason < 4; reason++) {
        unsigned at = 0;
        for (unsigned i = 0; i < library_count; i++) {
            unsigned index = reason == 1   ? attach_order[i]
                             : reason == 2 ? load_order[i]
                                           : attach_order[library_count - 1 - i];
            for (unsigned j = first[index]; j < end[index]; j++)
                callback_map[reason][at++] = j;
        }
        for (; at < attached_count; at++)
            callback_map[reason][at] = at;
    }
    identity(0);
}
static void setup_call(u64 address, u64 arg, u64 reason, u64 return_to) {
    pc = address;
    u64 top = STACK_AT(running) + StackSize;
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
        setup_call(entry, 0, 0, 0);
        return;
    case 2:
        setup_call(t->start, t->parameter, t->second, THREAD_RETURN);
        return;
    case 3: {
        Message retired = {.op = RetireThread, .a = running, .b = t->status};
        if (rpc(&retired))
            fail("thread retirement", running);
        t->state = Terminated;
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
    if (in_callback || !attached_count)
        finish_process(status);
    exit_code = status;
    notify_threads(0);
}
static void end_thread(u32 status) {
    if (in_callback)
        fail("thread exit inside TLS callback", pc);
    int others = 0;
    for (unsigned i = 0; i < thread_count; i++)
        others += i != running && threads[i].state != Terminated;
    if (!others) {
        exit_process(status);
        return;
    }
    threads[running].status = status;
    notify_threads(3);
}
static u64 thread_api(unsigned id, u64 key, u64 value) {
    if (id == ApiGetCurrentThreadId)
        return thread_id(running);
    if (id == ApiGetCurrentProcessId)
        return process_id;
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
