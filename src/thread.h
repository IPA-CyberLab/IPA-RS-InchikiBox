// One interpreter per PE. Context switches occur only between instructions
// and never in the middle of an API, TLS notification or read-modify-write.
#define TLS_RETURN (GATE + 4096)
#define THREAD_RETURN (GATE + 12288)
#define TLS_VECTOR (TEB + 0x3000)
#define SLOTS (TEB + 0x1480)
enum { ThreadHandle = 0x60000, Quantum = 512, Runnable = 0, Suspended, Blocked, Terminated };
typedef struct {
    u64 regs[32], ip, start, parameter, waiting_on, until;
    u8 simd[32][16];
    int z, c, n, v, p, started, open;
    u32 state, status, join;
} GuestThread;
static GuestThread threads[ThreadLimit];
static u32 process_id;
static unsigned yield_thread, quantum = Quantum;
static u64 dynamic_mask, callbacks[32], entry;
static unsigned attached_count, callback_index, notification_reason = 1;
static int in_callback;
static u32 exit_code;
static u8 tls_template[0x4000];
static unsigned tls_length;
static u32 thread_id(unsigned i) {
    return process_id * 1024 + 4 + 4 * i;
}
static void identity(unsigned index) {
    u64 teb = TEB_AT(index), base = STACK_AT(index);
    save(teb + 8, 8, base + StackSize);
    save(teb + 16, 8, base);
    save(teb + 0x30, 8, teb);
    save(teb + 0x40, 8, process_id);
    save(teb + 0x48, 8, thread_id(index));
    save(teb + 0x60, 8, PEB);
    if (dir[9]) {
        save(teb + 0x58, 8, teb + 0x3000);
        save(teb + 0x3000, 8, teb + 0x4000);
        if (tls_length)
            memcpy(access_at(teb + 0x4000, tls_length, W), tls_template, tls_length);
    }
}
static void image_span(u64 va, u64 length, int mode) {
    if (va - exe.va >= Capacity || length > Capacity - (va - exe.va))
        fail("TLS image span", va);
    if (length)
        access_at(va, length, mode);
}
static void prepare_thread(void) {
    entry = pc;
    threads[0].started = 1;
    threads[0].state = Runnable;
    save(PEB + 16, 8, exe.va);
    if (arm)
        reg[18] = TEB;
    if (dir[9]) {
        if (size[9] != 40)
            fail("TLS directory size", size[9]);
        u64 d = exe.va + dir[9];
        u64 begin = load(d, 8), end = load(d + 8, 8), index = load(d + 16, 8),
            list = load(d + 24, 8);
        u32 zeroes = load(d + 32, 4), flags = load(d + 36, 4);
        if (end < begin || end - begin > sizeof tls_template ||
            zeroes > sizeof tls_template - (end - begin) || (flags & ~0xf00000u) ||
            (flags >> 20) == 15)
            fail("TLS template", d);
        if (end != begin) {
            image_span(begin, end - begin, R);
            tls_length = end - begin;
            memcpy(tls_template, access_at(begin, tls_length, R), tls_length);
        }
        image_span(index, 4, W);
        save(index, 4, 0);
        if (list)
            for (;; list += 8) {
                image_span(list, 8, R);
                u64 target = load(list, 8);
                if (!target)
                    break;
                if (attached_count == 32)
                    fail("TLS callback quota", list);
                image_span(target, arm ? 4 : 1, X);
                callbacks[attached_count++] = target;
            }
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
    if (callback_index < attached_count) {
        in_callback = 1;
        setup_call(callbacks[callback_index++], exe.va, notification_reason, TLS_RETURN);
        return;
    }
    in_callback = 0;
    GuestThread *t = &threads[running];
    switch (notification_reason) {
    case 0:
        quit(exit_code);
    case 1:
        setup_call(entry, 0, 0, 0);
        return;
    case 2:
        setup_call(t->start, t->parameter, 0, THREAD_RETURN);
        return;
    case 3:
        t->state = Terminated;
        thread_memory &= ~(1u << running);
        yield_thread = 1;
        return;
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
        quit(status);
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
    if (id == ApiGetModuleHandleW) {
        if (!key)
            return exe.va;
        fail("GetModuleHandleW named lookup", key);
    }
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
