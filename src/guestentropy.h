// Private random bytes, collected once after clone and before seccomp.
// There is no post-filter entropy syscall, seed export, fallback stream,
// recycling, or overlap with the CRT's deterministic rand() state.
enum { EntropyLimit = 16 * 1024 };
static u8 guest_entropy[EntropyLimit];
static unsigned entropy_left;
static void erase_entropy(unsigned start, unsigned count) {
    volatile u8 *p = guest_entropy + start;
    for (unsigned i = 0; i < count; ++i)
        p[i] = 0;
}
static long prepare_entropy(void) {
    enum { RandomBytes = Audit == 0xc000003e ? 318 : 278 };
    entropy_left = 0;
    for (unsigned filled = 0; filled < EntropyLimit;) {
        unsigned request = EntropyLimit - filled;
        long n = call(RandomBytes, guest_entropy + filled, request, 0);
        if (n == -4)
            continue;
        if (n <= 0 || (u64)n > request) {
            erase_entropy(0, EntropyLimit);
            return n < 0 ? n : -5;
        }
        filled += n;
    }
    entropy_left = EntropyLimit;
    return 0;
}
// Reject a request in full before touching either buffer. Keep the
// ProcessPrng SIZE_T length intact even for a very large request.
static int give_entropy(u64 address, u64 size) {
    if (size > entropy_left)
        return 0;
    if (size) {
        u8 *out = access_at(address, size, W);
        unsigned first = EntropyLimit - entropy_left;
        memcpy(out, guest_entropy + first, size);
        erase_entropy(first, size);
        entropy_left -= size;
    }
    return 1;
}
