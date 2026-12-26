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
    if (timeout)
        save(TEB_AT(i) + 0x68, 4, TimeoutError);
    resume_wait(&threads[i], !timeout);
}
static u64 address_api(unsigned id, const u64 *a) {
    if (!a[0])
        return error(87);
    if (id != ApiWaitOnAddress) {
        for (;;) {
            unsigned first = ThreadLimit;
            for (unsigned i = 0; i < thread_count; i++)
                if (address_waits[i].address == a[0] &&
                    (first == ThreadLimit || address_waits[i].ticket < address_waits[first].ticket))
                    first = i;
            if (first == ThreadLimit)
                return 0;
            finish_address_wait(first, 0);
            if (id == ApiWakeByAddressSingle)
                return 0;
        }
    }
    if (!a[1] || (a[2] != 1 && a[2] != 2 && a[2] != 4 && a[2] != 8))
        return error(87);
    u8 bytes[8], comparand[8];
    copy_buffer(a[1], comparand, a[2], R);
    copy_buffer(a[0], bytes, a[2], R);
    if (decode(bytes, a[2]) != decode(comparand, a[2]))
        return 1;
    if (!(u32)a[3])
        return error(TimeoutError);
    if (nesting || in_callback)
        fail("blocking address wait inside callback", a[0]);
    address_waits[running] = (AddressWait){a[0], ++last_ticket};
    return block_until(LOCAL_WAIT, 0, a[3]);
}
