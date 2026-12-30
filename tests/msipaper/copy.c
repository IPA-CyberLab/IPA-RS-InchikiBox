// LLVM 18 at -Oz emits an external copy for the 112-byte request on
// AArch64. This freestanding object supplies it without a guest CRT.
void *memcpy(void *out, const void *in, unsigned long long bytes) {
    unsigned char *dst = out;
    const unsigned char *src = in;
    for (unsigned long long i = 0; i < bytes; i++)
        dst[i] = src[i];
    return out;
}
