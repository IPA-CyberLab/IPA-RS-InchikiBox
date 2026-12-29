// Contexts are snapshots of other interpreted threads in this process.
// All changes are made to a temporary copy before updating the saved CPU.
static int thread_control_ip(u64 address) {
    if (arm && (address & 3))
        return 0;
    if (sparse_address(address))
        return sparse_permissions(address, arm ? 4 : 1, X, 0, 0);
    if (address - VIRTUAL_BASE < VirtualBytes)
        return virtual_access(address - VIRTUAL_BASE, arm ? 4 : 1, X);
    Module *m = module_at(address);
    return m && m->bytes && address - m->va < m->extent &&
           (image_mode(m, (address - m->va) / Page) & X);
}
static u32 thread_control_flags(const GuestThread *t) {
    if (arm)
        return ((u32)t->n << 31) | ((u32)t->z << 30) | ((u32)t->c << 29) | ((u32)t->v << 28);
    return 0x202 | t->c | (t->p << 2) | (t->af << 4) | (t->z << 6) | (t->n << 7) | (t->df << 10) |
           (t->v << 11);
}
static int thread_control(GuestThread *t, unsigned index, u8 *p, int set) {
    unsigned sp = arm ? 31 : 4;
    if (!set) {
        encode(p + ctx_pc(), 8, t->ip);
        encode(p + ctx_sp(), 8, t->regs[sp]);
        encode(p + (arm ? 4 : 68), 4, thread_control_flags(t));
        if (arm) {
            encode(p + ctx_gpr(29), 8, t->regs[29]);
            encode(p + ctx_gpr(30), 8, t->regs[30]);
        } else {
            encode(p + 56, 2, 0x33);
            encode(p + 66, 2, 0x2b);
        }
        return 1;
    }
    u64 ip = decode(p + ctx_pc(), 8), stack = decode(p + ctx_sp(), 8);
    if (stack - STACK_AT(index) > stack_bytes(index) || (arm && (stack & 15)) ||
        (ip != t->ip && !thread_control_ip(ip)))
        return error(87);
    u32 bits = decode(p + (arm ? 4 : 68), 4);
    if (arm) {
        if (bits & 0x0fffffffu)
            return error(50);
        t->regs[29] = decode(p + ctx_gpr(29), 8);
        t->regs[30] = decode(p + ctx_gpr(30), 8);
        t->n = bits >> 31;
        t->z = (bits >> 30) & 1;
        t->c = (bits >> 29) & 1;
        t->v = (bits >> 28) & 1;
    } else {
        if ((bits & ~X64Changeable) != 0x202 || decode(p + 56, 2) != 0x33 ||
            decode(p + 66, 2) != 0x2b)
            return error(50);
        t->c = bits & 1;
        t->p = !!(bits & 4);
        t->af = !!(bits & 16);
        t->z = !!(bits & 64);
        t->n = !!(bits & 128);
        t->df = !!(bits & 1024);
        t->v = !!(bits & 2048);
    }
    t->ip = ip;
    t->regs[sp] = stack;
    return 1;
}
static int thread_float(GuestThread *t, u8 *p, int set) {
    unsigned vectors = arm ? 512 : 256;
    if (!set) {
        if (arm) {
            encode(p + 784, 4, t->floating.fpcr);
            encode(p + 788, 4, t->floating.fpsr);
        } else {
            encode(p + 52, 4, t->floating.mxcsr);
            memset(p + 256, 0, 512);
            encode(p + 256, 2, 0x27f);
            encode(p + 280, 4, t->floating.mxcsr);
        }
        memcpy(p + ctx_vec(0), t->simd, vectors);
        return 1;
    }
    if (arm) {
        u32 fpcr = decode(p + 784, 4), fpsr = decode(p + 788, 4);
        if ((fpcr & ~(31u << 22)) || (fpsr & ~0xf800009fu))
            return error(50);
        t->floating.fpcr = fpcr;
        t->floating.fpsr = fpsr;
    } else {
        u32 mxcsr = decode(p + 52, 4);
        if (mxcsr != decode(p + 280, 4) || mxcsr >> 16 || (mxcsr & 0x1f80) != 0x1f80 ||
            decode(p + 256, 2) != 0x27f)
            return error(50);
        for (unsigned i = 258; i < 416; i++)
            if ((i < 280 || i >= 284) && p[i])
                return error(50); // x87 state is not implemented
        t->floating.mxcsr = mxcsr;
    }
    memcpy(t->simd, p + ctx_vec(0), vectors);
    return 1;
}
static u32 guest_thread_context(unsigned id, const u64 *a) {
    GuestThread *t = thread_object(a[0]);
    if (a[0] == ~1ul)
        return error(50);
    if (!t || t->state == Terminated)
        return error(6);
    if (!thread_permits(a[0], id == ApiSetThreadContext ? ThreadWriteContext : ThreadReadContext))
        return error(5);
    if (!t->suspensions || !t->started || t->state != Runnable || t == threads + running)
        return error(50);
    if (!a[1] || (a[1] & 15))
        return error(87);
    int set = id == ApiSetThreadContext;
    u8 *p = access_at(a[1], context_bytes(), set ? R : R | W);
    u32 flags = decode(p + (arm ? 0 : 48), 4), cpu = arm ? 0x400000 : 0x100000;
    if (!(flags & cpu) || flags == cpu)
        return error(87);
    if (flags & ~(cpu | (arm ? 7u : 11u)))
        return error(50);
    GuestThread next = *t;
    if (flags & 2) {
        for (unsigned i = 0; i < (arm ? 29u : 16u); i++) {
            if (!arm && i == 4)
                continue;
            if (set) {
                u64 value = decode(p + ctx_gpr(i), 8);
                if (arm && i == 18 && value != t->regs[i])
                    return error(50); // platform register, always tied to the TEB
                next.regs[i] = value;
            } else
                encode(p + ctx_gpr(i), 8, t->regs[i]);
        }
    }
    if ((flags & 1) && !thread_control(&next, t - threads, p, set))
        return 0;
    if ((flags & (arm ? 4u : 8u)) && !thread_float(&next, p, set))
        return 0;
    if (set)
        *t = next;
    return 1;
}
static u32 suspension_change(unsigned id, u64 handle) {
    GuestThread *t = thread_object(handle);
    if (!t || t->state == Terminated)
        return error(6), 0xffffffffu;
    if (!thread_permits(handle, ThreadSuspend))
        return error(5), 0xffffffffu;
    unsigned before = t->suspensions;
    if (id == ApiSuspendThread) {
        if (t == threads + running)
            return error(50), 0xffffffffu;
        if (before == 127)
            return error(156), 0xffffffffu;
        t->suspensions++;
    } else if (before) {
        if (!--t->suspensions) {
            if (t->state == Suspended)
                t->state = Runnable;
            yield_thread = 1;
        }
    }
    return before;
}
