// Minimal per-process environment for a single initial Windows thread.
// Guest VAs below are offsets into private data, never Linux pointers.
#define TLS_RETURN (GATE + 4096)
#define TLS_VECTOR (TEB + 0x3000)
#define SLOTS (TEB + 0x1480)
static u64 dynamic_mask;
static u64 callbacks[32], entry;
static unsigned attached_count, callback_index;
static int in_callback, detaching;
static u32 exit_code;

static void image_span(u64 va, u64 length, int mode) {
    if (va - exe.va >= Capacity || length > Capacity - (va - exe.va))
        fail("TLS image span", va);
    if (length)
        access_at(va, length, mode);
}
static void prepare_thread(void) {
    entry = pc;
    save(TEB + 8, 8, STACK + StackSize);
    save(TEB + 16, 8, STACK);
    save(TEB + 0x30, 8, TEB);
    save(TEB + 0x60, 8, PEB);
    save(PEB + 16, 8, exe.va);
    if (arm)
        reg[18] = TEB;
    if (!dir[9])
        return;
    if (size[9] != 40)
        fail("TLS directory size", size[9]);
    u64 d = exe.va + dir[9];
    u64 begin = load(d, 8), end = load(d + 8, 8), index = load(d + 16, 8), list = load(d + 24, 8);
    u32 zeroes = load(d + 32, 4), flags = load(d + 36, 4);
    if (end < begin || end - begin > 0x4000 || zeroes > 0x4000 - (end - begin) ||
        (flags & ~0xf00000u) || (flags >> 20) == 15)
        fail("TLS template", d);
    if (end != begin) {
        image_span(begin, end - begin, R);
        memcpy(access_at(STATIC_TLS, end - begin, W), access_at(begin, end - begin, R),
               end - begin);
    }
    image_span(index, 4, W);
    save(index, 4, 0);
    save(TEB + 0x58, 8, TLS_VECTOR);
    save(TLS_VECTOR, 8, STATIC_TLS);
    if (!list)
        return;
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
static void next_startup_call(void) {
    if (callback_index == attached_count) {
        if (detaching)
            quit(exit_code);
        in_callback = 0;
        pc = entry;
        if (arm) {
            reg[31] = STACK + StackSize;
            reg[30] = 0;
        } else {
            reg[4] = STACK + StackSize - 40;
            save(reg[4], 8, 0);
        }
        return;
    }
    in_callback = 1;
    pc = callbacks[callback_index++];
    if (arm) {
        reg[0] = exe.va;
        reg[1] = !detaching;
        reg[2] = 0;
        reg[31] = STACK + StackSize;
        reg[30] = TLS_RETURN;
    } else {
        reg[1] = exe.va;
        reg[2] = !detaching;
        reg[8] = 0;
        reg[4] = STACK + StackSize - 40;
        save(reg[4], 8, TLS_RETURN);
    }
}
static void exit_process(u32 status) {
    if (detaching || in_callback || !attached_count)
        quit(status);
    detaching = 1;
    exit_code = status;
    callback_index = 0;
    next_startup_call();
}
static u64 thread_api(unsigned id, u64 key, u64 value) {
    if (id == ApiGetModuleHandleW) {
        if (!key)
            return exe.va;
        fail("GetModuleHandleW named lookup", key);
    }
    if (id == ApiTlsAlloc) {
        for (unsigned i = 0; i < 64; i++)
            if (!(dynamic_mask & (1ul << i))) {
                dynamic_mask |= 1ul << i;
                save(SLOTS + 8 * i, 8, 0);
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
