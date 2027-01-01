// Never retain an IPC buffer or a host pointer while running a callback.
typedef struct {
    u32 source, target, total, done, phase, stream;
} CopyView;
static __attribute__((noinline)) int begin_copy(CopyView *v, const u64 *a, int wide, int keep_acl,
                                                int cancelled) {
    Message m = {.op = StartCopyDisk, .b = (u32)a[5] | (cancelled ? 2u : 0u), .c = keep_acl};
    *v = (CopyView){0};
    for (unsigned i = 0; i < 2; i++) {
        v->phase = i + 1;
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
    if (!rpc(&m)) {
        v->phase = m.c;
        if (m.c == 2) {
            v->stream = 1;
            v->total = m.a;
        }
        return 0;
    }
    *v = (CopyView){.source = m.a, .target = m.b, .total = m.c, .phase = 4, .stream = 1};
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
// Keep the IPC credit, revision and range checks at each inline page.
// Group pages into one progress notification for a complete stream
// that fits with its preallocated destination in an ordinary volume.
enum { CopyQuantum = LargestVolume / 2 };
static unsigned copy_span(const CopyView *v) {
    u32 remaining = v->total - v->done;
    return remaining < CopyQuantum ? remaining : CopyQuantum;
}
static int copy_chunk(CopyView *v) {
    u32 end = v->done + copy_span(v);
    while (v->done < end)
        if (!copy_step(v, CopyNext))
            return 0;
    return 1;
}
// Windows leaves a partial stream on STOP, but removes a nonempty
// destination when the final chunk itself is rejected.
static unsigned copy_termination(const CopyView *v, u32 action, int completed_chunk) {
    return action == 2 && !(completed_chunk && v->done == v->total) ? CopyStop : CopyCancel;
}
static u64 copy_with_progress(const u64 *a, int wide) {
    if ((u32)a[5] & ~1u)
        return error(50);
    if (!a[0] || !a[1])
        return error(87);
    u64 proc = a[2], cancel = a[4];
    if (proc && !window_callback(proc))
        return 0;
    int cancelled = cancel && load(cancel, 4);
    if (cancelled && !proc)
        return error(1235);
    CopyView v;
    if (!begin_copy(&v, a, wide, 0, cancelled))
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
        if (action == 1 || action == 2 || cancelled || (cancel && load(cancel, 4))) {
            if (!copy_step(&v, copy_termination(&v, action, v.done != 0)))
                return 0;
            return error(1235);
        }
        if (v.done == v.total)
            return copy_step(&v, CopyFinish);
        if (!copy_chunk(&v))
            return 0;
    }
}
// The COPYFILE2_MESSAGE union has a fixed 64-bit Windows layout. It lives
// above the callback's own stack frame and is rebuilt on each notification.
enum { ChunkBegin = 1, ChunkEnd, StreamBegin, StreamEnd, CopyError = 6 };
typedef struct {
    u64 proc, context, cancel;
    u32 chunk, size, status;
} CopyNotify;
static u32 copy_notify(CopyNotify *n, const CopyView *v, unsigned type) {
    if (!n->proc)
        return 0;
    u64 *sp = &reg[arm ? 31 : 4], top = *sp;
    if (!guest_stack_room(top, 96 + 256))
        fail("CopyFile2 message stack", top);
    u64 p = (top - 80) & ~15ul;
    u8 *m = access_at(p, 80, W);
    memset(m, 0, 80);
    encode(m, 4, type);
    if (type == CopyError) {
        encode(m + 8, 4, v->phase);
        encode(m + 12, 4, v->stream);
        encode(m + 16, 4, n->status);
        encode(m + 24, 8, n->chunk);
        encode(m + 32, 8, v->total);
        encode(m + 40, 8, v->done);
        encode(m + 48, 8, v->total);
        encode(m + 56, 8, v->done);
    } else {
        encode(m + 8, 4, 1);
        encode(m + 16, 8, v->source);
        encode(m + 24, 8, v->target);
        unsigned offset = 32;
        if (type == ChunkBegin || type == ChunkEnd) {
            encode(m + offset, 8, n->chunk);
            encode(m + offset + 8, 8, n->size);
            offset += 16;
        }
        for (unsigned i = 0; i < 2; i++) {
            encode(m + offset, 8, v->total);
            offset += 8;
            if (type == ChunkEnd || type == StreamEnd) {
                encode(m + offset, 8, v->done);
                offset += 8;
            }
        }
    }
    *sp = p;
    u32 action = call_guest5(n->proc, p, n->context, 0, 0, 0);
    *sp = top;
    if (action == 3) {
        n->proc = 0;
        return 0;
    }
    return action;
}
static u32 copy_failure(void) {
    return 0x80070000u | (last_error & 0xffff);
}
static u32 notify_failure(CopyNotify *n, const CopyView *v) {
    n->status = copy_failure();
    copy_notify(n, v, CopyError);
    return n->status; // A nested guest API may have changed LastError.
}
static u32 copy_file2(const u64 *a) {
    u32 flags = 0;
    CopyNotify n = {0};
    if (!a[0] || !a[1])
        return 0x80070057;
    if (a[2]) {
        if (load(a[2], 4) != 32)
            return 0x80070057;
        const u8 *args = access_at(a[2], 32, R);
        flags = decode(args + 4, 4);
        n.cancel = decode(args + 8, 8);
        n.proc = decode(args + 16, 8);
        n.context = decode(args + 24, 8);
        if (flags & ~1u)
            return 0x80070032;
        if (n.proc && !window_callback(n.proc))
            return copy_failure();
    }
    int cancelled = n.cancel && load(n.cancel, 4);
    if (cancelled && !n.proc)
        return 0x800704d3;
    CopyView v;
    u64 names[] = {a[0], a[1], 0, 0, 0, flags};
    if (!begin_copy(&v, names, 1, 1, cancelled))
        return notify_failure(&n, &v);
    unsigned phase = StreamBegin;
    for (;;) {
        u32 action = copy_notify(&n, &v, phase);
        if (!action && (cancelled || (n.cancel && load(n.cancel, 4))))
            action = 1;
        if (action) {
            if ((action == 1 || action == 2) && phase != StreamEnd)
                copy_notify(&n, &v, StreamEnd);
            if (!copy_step(&v, copy_termination(&v, action, phase == ChunkEnd)))
                return notify_failure(&n, &v);
            // No restart journal. PAUSE must not imply a resumable copy.
            return action == 4 ? 0x80070032u : action > 4 ? 0x80070057u : 0x800704d3u;
        }
        if (phase == StreamEnd)
            return copy_step(&v, CopyFinish) ? 0 : notify_failure(&n, &v);
        if (phase == ChunkBegin) {
            if (!copy_chunk(&v))
                return notify_failure(&n, &v);
            phase = ChunkEnd;
            continue;
        }
        if (phase == ChunkEnd)
            n.chunk++;
        n.size = copy_span(&v);
        phase = n.size ? ChunkBegin : StreamEnd;
    }
}
