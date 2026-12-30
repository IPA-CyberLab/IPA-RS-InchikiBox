// The legacy standard streams write synchronously. The worker only sends
// a bounded broker request; the guest never supplies a Linux descriptor.
enum { CrtText = 0x4000, CrtBinary = 0x8000, CrtError = 0x20 };
static u32 crt_modes[CrtStreams] = {CrtText, CrtText, CrtText};
static u32 crt_errors[CrtStreams];
static LocalGuard *crt_reenter[ThreadLimit];
static int crt_enter(LocalGuard *g) {
    if (crt_reenter[running]) {
        if (crt_reenter[running] != g || g->writer != running + 1)
            fail("invalid CRT retry", g->address);
        crt_reenter[running] = 0;
        return 1;
    }
    if (try_guard(g, running, 0))
        return 1;
    delay_guard(g, 0, 0, 0xffffffffu);
    // The resumed thread owns the stream but must still do the write.
    local_waits[running].retry = 1;
    crt_reenter[running] = g;
    return 0;
}
static int crt_begin(unsigned index) {
    return crt_enter(crt_stream_locks + index);
}
static u32 crt_mode(u32 fd, u32 mode) {
    if (fd >= CrtStreams || (mode != CrtText && mode != CrtBinary)) {
        crt_error(fd >= CrtStreams ? 9 : 22);
        return 0xffffffffu;
    }
    crt_iob();
    u32 prior = crt_modes[fd];
    crt_modes[fd] = mode;
    return prior;
}
static void crt_stream_error(unsigned index, u32 code) {
    u64 p = crt_streams + index * CrtStreamSize + 24;
    u32 flags = load(p, 4) & ~CrtError;
    crt_errors[index] = code;
    save(p, 4, code ? flags | CrtError : flags);
    if (code)
        crt_error(code);
}
static int crt_output_port(unsigned index, u64 handle) {
    if (!index || !handle || handle == ~0ul)
        return 9;
    if (handle < FirstFile)
        return check_stream(handle, 0) ? 0 : 9;
    if (screen_range(handle))
        return 40;
    Message kind = {.op = TypeDisk, .value = handle};
    if (!rpc(&kind))
        return 9;
    // A named pipe requires a separate resumable completion path.
    return kind.a == 1 ? 0 : 40;
}
// The two runtimes own their modes, locks, errno slots and FILE flags.
// Only transport and counting of translated bytes are shared.
static u32 crt_send(u64 handle, int text, int append, u64 guest, const u8 *local, u32 length,
                    u32 *problem) {
    u8 buffer[FileBytes / 2];
    u32 done = 0;
    while (done < length) {
        u32 take = length - done;
        if (take > sizeof buffer)
            take = sizeof buffer;
        const u8 *source = buffer;
        if (local)
            source = local + done;
        else
            copy_buffer(guest + done, buffer, take, R);
        Message m = {0};
        int disk = handle >= FirstFile;
        m.op = disk ? WriteDisk : handle == 12 ? ErrorOutput : Output;
        if (disk) {
            m.value = handle;
            if (append) {
                // Resolve EOF and write within the same broker operation.
                m.op = WriteAtDisk;
                m.c = 2;
            }
        }
        for (u32 i = 0; i < take; i++) {
            if (text && source[i] == '\n')
                m.data[m.n++] = '\r';
            m.data[m.n++] = source[i];
        }
        u32 expected = m.n;
        int success = rpc(&m);
        if (disk && !success) {
            *problem = last_error == 112 ? 28 : last_error == 5 ? 13 : 9;
            break;
        }
        if (m.n != expected) {
            // Report only whole input bytes, including both output bytes
            // for each translated LF.
            u32 sent = 0;
            for (u32 i = 0; i < take; i++) {
                sent += 1 + (text && source[i] == '\n');
                if (sent > m.n)
                    break;
                done++;
            }
            *problem = 5;
            break;
        }
        done += take;
    }
    return done;
}
static u32 crt_output(unsigned index, u64 guest, const u8 *local, u32 length) {
    u64 handle = crt_handles[index];
    u32 problem = crt_output_port(index, handle);
    u32 done =
        problem ? 0
                : crt_send(handle, crt_modes[index] == CrtText, 0, guest, local, length, &problem);
    if (problem)
        crt_stream_error(index, problem);
    return done;
}
static u64 crt_write(const u64 *a) {
    if (!a[1] || !a[2])
        return 0;
    unsigned index = crt_descriptor(a[3]);
    if (!crt_begin(index))
        return 0;
    u64 elements = 0;
    if (!a[0] || a[2] > 0xffffffffu / a[1])
        crt_stream_error(index, 22);
    else {
        u32 count = a[1] * a[2];
        io_buffer(a[0], count, R);
        elements = crt_output(index, a[0], 0, count) / a[1];
    }
    drop_guard(crt_stream_locks + index, 0);
    return elements;
}
static u64 crt_error_flag(unsigned id, u64 stream) {
    unsigned index = crt_descriptor(stream);
    if (!crt_begin(index))
        return 0;
    if (id == Apiclearerr)
        crt_stream_error(index, 0);
    u32 result = crt_errors[index] ? CrtError : 0;
    drop_guard(crt_stream_locks + index, 0);
    return result;
}
static u64 crt_flush(u64 stream) {
    // All output is unbuffered. Take the same lock as a writer so it has
    // completed before returning, and check the captured output handle.
    crt_iob();
    unsigned first = stream ? crt_descriptor(stream) : 1;
    unsigned limit = stream ? first + 1 : CrtStreams;
    if (crt_reenter[running])
        first = crt_reenter[running] - crt_stream_locks;
    for (unsigned i = first; i < limit; i++) {
        if (!crt_begin(i))
            return 0;
        int code = i ? crt_output_port(i, crt_handles[i]) : 0;
        if (code)
            crt_stream_error(i, code);
        drop_guard(crt_stream_locks + i, 0);
        if (code)
            return 0xffffffffu;
    }
    return 0;
}
