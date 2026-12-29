// The mask is private to a worker and generated after fork, before
// seccomp. These API values are opaque to guests and never used as host
// addresses, capabilities or authentication material.
static u64 pointer_mask;
static long prepare_process_random(void) {
    enum { RandomBytes = Audit == 0xc000003e ? 318 : 278 };
    _Static_assert(sizeof process_random <= 256, "keep getrandom request small");
    unsigned words = InitialCookies + (dynamic_set ? ReloadCookies : 0);
    unsigned bytes = 8 * (words + 1);
    for (unsigned attempt = 0; attempt < 4; ++attempt) {
        long n;
        do {
            n = call(RandomBytes, &process_random, bytes, 0);
        } while (n == -4);
        if (n != bytes)
            return n < 0 ? n : -5;
        if (!process_random.pointer || !valid_cookie_batch(words))
            continue;
        pointer_mask = process_random.pointer;
        process_random.pointer = 0;
        return 0;
    }
    return -5;
}
