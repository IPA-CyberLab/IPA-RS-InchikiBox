// Waiters are local to a process even when the word is in a shared view.
// The bytes are compared only on entry. The caller rechecks on wake.
typedef struct {
    u64 address, ticket;
} AddressWait;
static AddressWait address_waits[ThreadLimit];
static void finish_address_wait(unsigned i, int timeout) {
    if (threads[i].waiting_on != LOCAL_WAIT || !address_waits[i].address)
        fail("address wait state", i);
    address_waits[i] = (AddressWait){0};
    if (threads[i].native_wait) {
        resume_wait(&threads[i], timeout ? WaitTimedOut : 0);
        return;
    }
    if (timeout)
        save(TEB_AT(i) + 0x68, 4, TimeoutError);
    resume_wait(&threads[i], !timeout);
}
static void wake_address(u64 address, int single) {
    if (!address)
        return;
    for (;;) {
        unsigned first = ThreadLimit;
        for (unsigned i = 0; i < thread_count; i++)
            if (address_waits[i].address == address &&
                (first == ThreadLimit || address_waits[i].ticket < address_waits[first].ticket))
                first = i;
        if (first == ThreadLimit)
            return;
        finish_address_wait(first, 0);
        if (single)
            return;
    }
}
static int address_equal(const u64 *a) {
    if (!a[0] || !a[1] || (a[2] != 1 && a[2] != 2 && a[2] != 4 && a[2] != 8))
        return -1;
    u8 bytes[8], comparand[8];
    copy_buffer(a[1], comparand, a[2], R);
    copy_buffer(a[0], bytes, a[2], R);
    return decode(bytes, a[2]) == decode(comparand, a[2]);
}
static void enqueue_address(u64 address) {
    if ((nesting && !in_action_body()) || in_callback)
        fail("blocking address wait inside callback", address);
    address_waits[running] = (AddressWait){address, ++last_ticket};
}
static u64 address_api(unsigned id, const u64 *a) {
    if (!a[0])
        return error(87);
    if (id != ApiWaitOnAddress) {
        wake_address(a[0], id == ApiWakeByAddressSingle);
        return 0;
    }
    int same = address_equal(a);
    if (same < 0)
        return error(87);
    if (!same)
        return 1;
    if (!(u32)a[3])
        return error(TimeoutError);
    enqueue_address(a[0]);
    return block_until(LOCAL_WAIT, 0, a[3]);
}
