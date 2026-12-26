// Session-local pseudo handles. The broker never receives these values.
static u64 invoke(unsigned api, u64 handle, u64 buf, u32 n, u64 count, u64 overlapped) {
    OpenFile *f = find_file(handle);
    if (api == 4 && f) {
        f->file = 0;
        return 1;
    }
    if (api == 4)
        return close_handle(handle);
    if (api == 5)
        return last_error;
    if (api == 6) {
        last_error = (u32)handle;
        return 0;
    }
    if (api == 3)
        quit((u32)handle);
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
    if (f)
        return file_io(f, reading, buf, n, count);
    if (!check_stream(handle, reading))
        return 0;
    if (!n)
        return 1;
    u8 *p = access_at(buf, n, reading ? W : R);
    if (n > Chunk)
        n = Chunk;
    Message msg = {reading ? Input : handle == 12 ? ErrorOutput : Output, n, {0}};
    if (!reading)
        for (unsigned i = 0; i < n; i++)
            msg.data[i] = p[i];
    if (!exact(Write, requests[1], &msg, sizeof msg) ||
        !exact(Read, replies[0], &msg, sizeof msg) || msg.n > n)
        fail("IO transport", api);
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
    if (arm) {
        if (reg[31] & 15)
            fail("ARM64 SP alignment", reg[31]);
        reg[0] = id == 7 ? create_file(reg[0], reg[1], reg[2], reg[3], reg[4], reg[5], reg[6])
                         : invoke(id, reg[0], reg[1], reg[2], reg[3], reg[4]);
        pc = reg[30];
    } else {
        u64 sp = reg[4];
        if ((sp & 15) != 8)
            fail("x64 RSP alignment", sp);
        access_at(sp, 40, R);
        u64 fifth = (id == 1 || id == 2) ? load(sp + 40, 8) : 0;
        reg[0] = id == 7 ? create_file(reg[1], reg[2], reg[8], reg[9], load(sp + 40, 4),
                                       load(sp + 48, 4), load(sp + 56, 8))
                         : invoke(id, reg[1], reg[2], reg[8], reg[9], fifth);
        pc = load(sp, 8);
        reg[4] += 8;
    }
}
