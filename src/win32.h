static u64 invoke(unsigned api, u64 handle, u64 buf, u32 n, u64 count, u64 overlapped) {
    if (api >= 8)
        return event_api(api, handle, buf, n, count);
    if (api == 4 && handle >= FirstFile) {
        Message m = {.op = CloseObject, .value = handle};
        return rpc(&m);
    }
    if (api == 4)
        return close_handle(handle);
    if (api == 5)
        return last_error;
    if (api == 6) {
        last_error = (u32)handle;
        return 0;
    }
    if (api == 0) {
        if ((u32)handle == (u32)-10)
            return 4;
        if ((u32)handle == (u32)-11)
            return 8;
        if ((u32)handle == (u32)-12)
            return 12;
        fail("unsupported standard handle", handle);
    }
    if (overlapped)
        fail("unsupported OVERLAPPED", overlapped);
    if (!count)
        fail("missing byte count", api);
    save(count, 4, 0);
    int reading = api == 1;
    if (handle >= FirstFile)
        return file_io(handle, reading, buf, n, count);
    if (!check_stream(handle, reading))
        return 0;
    if (!n)
        return 1;
    u8 *p = access_at(buf, n, reading ? W : R);
    if (n > Chunk)
        n = Chunk;
    Message msg = {.op = reading ? Input : handle == 12 ? ErrorOutput : Output, .n = n};
    if (!reading)
        for (unsigned i = 0; i < n; i++)
            msg.data[i] = p[i];
    rpc(&msg);
    if (reading)
        for (unsigned i = 0; i < msg.n; i++)
            p[i] = msg.data[i];
    save(count, 4, msg.n);
    if (reading && !msg.n && input_pipe)
        return error(BrokenPipe);
    return reading || msg.n != 0;
}
static void gateway(void) {
    unsigned id = (pc - GATE) / 16;
    if ((pc & 15) || !(imports & (1u << id)))
        fail("unbound import", pc);
    static const u8 arity[] = {1, 5, 5, 1, 1, 0, 1, 7, 4, 1, 1, 2,
                               6, 8, 0, 0, 0, 0, 2, 1, 0, 2, 1, 1};
    _Static_assert(sizeof arity == ApiCount, "missing API arity");
    u64 a[8] = {0}, sp = reg[4];
    if (arm) {
        if (reg[31] & 15)
            fail("ARM64 SP alignment", reg[31]);
        for (unsigned i = 0; i < arity[id]; i++)
            a[i] = reg[i];
    } else {
        if ((sp & 15) != 8)
            fail("x64 RSP alignment", sp);
        access_at(sp, 40, R);
        const unsigned ids[] = {1, 2, 8, 9};
        for (unsigned i = 0; i < arity[id]; i++)
            a[i] = i < 4 ? reg[ids[i]] : load(sp + 8 * (i + 1), 8);
    }
    if (id == 3) {
        exit_process(a[0]);
        return;
    }
    last_error = load(TEB + 0x68, 4);
    if (id >= 19)
        reg[0] = thread_api(id, a[0], a[1]);
    else if (id >= 12)
        reg[0] = language_api(id, a);
    else if (id == 7)
        reg[0] = create_file(a[0], a[1], a[2], a[3], a[4], a[5], a[6]);
    else
        reg[0] = invoke(id, a[0], a[1], a[2], a[3], a[4]);
    save(TEB + 0x68, 4, last_error);
    if (arm)
        pc = reg[30];
    else {
        pc = load(sp, 8);
        reg[4] += 8;
    }
}
