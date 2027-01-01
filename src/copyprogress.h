// Never retain an IPC buffer or a host pointer while running a callback.
typedef struct {
    u32 source, target, total, done;
} CopyView;
static __attribute__((noinline)) int begin_copy(CopyView *v, const u64 *a, int wide) {
    Message m = {.op = StartCopyDisk, .b = (u32)a[5]};
    for (unsigned i = 0; i < 2; i++) {
        ResolvedPath path;
        if (!resolve_path(a[i], wide, 0, &path))
            return 0;
        if (path.trailing || !path.relative.ch[0])
            return error(3);
        unsigned n = units(&path.relative) * 2;
        memcpy(m.data + m.n, path.relative.ch, n);
        m.n += n;
        if (!i)
            m.a = n;
    }
    if (!rpc(&m))
        return 0;
    *v = (CopyView){m.a, m.b, m.c, 0};
    return 1;
}
static __attribute__((noinline)) int copy_step(CopyView *v, u32 action) {
    Message m = {.op = StepCopyDisk, .value = v->source, .a = v->target, .b = action};
    if (!rpc(&m))
        return 0;
    if (action == CopyNext) {
        if (m.c <= v->done || m.c > v->total)
            fail("invalid copy progress", m.c);
        v->done = m.c;
    }
    return 1;
}
static u64 copy_with_progress(const u64 *a, int wide) {
    if ((u32)a[5] & ~1u)
        return error(50);
    if (!a[0] || !a[1])
        return error(87);
    u64 proc = a[2], cancel = a[4];
    if (proc && !window_callback(proc))
        return 0;
    if (cancel && load(cancel, 4))
        return error(1235);
    CopyView v;
    if (!begin_copy(&v, a, wide))
        return 0;
    for (;;) {
        u32 action = 0;
        if (proc) {
            u64 tail[] = {v.done ? 0 : 1, v.source, v.target, a[3]};
            action = call_guest_args(proc, v.total, v.done, v.total, v.done, 1, tail);
            if (action == 3)
                proc = 0; // PROGRESS_QUIET still observes pbCancel.
        }
        if (action > 3) {
            if (!copy_step(&v, CopyCancel))
                return 0;
            return error(87);
        }
        if (action == 1 || action == 2 || (cancel && load(cancel, 4))) {
            if (!copy_step(&v, action == 2 ? CopyStop : CopyCancel))
                return 0;
            return error(1235);
        }
        if (v.done == v.total)
            return copy_step(&v, CopyFinish);
        if (!copy_step(&v, CopyNext))
            return 0;
    }
}
