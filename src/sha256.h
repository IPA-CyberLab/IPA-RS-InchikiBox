#pragma once
// SHA-256 only, FIPS 180-4 sections 4, 5.1.1, 5.3.3 and 6.2.
// No pointers in an incremental context. The byte count is bounded by
// the per-worker CNG work allowance long before the bit count can wrap.
typedef struct {
    u64 count;
    u32 state[8];
    u8 pending[64];
} Sha256;
_Static_assert(sizeof(Sha256) == 104, "fixed SHA-256 object layout");
static void sha256_begin(Sha256 *s) {
    *s = (Sha256){.state = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c,
                            0x1f83d9ab, 0x5be0cd19}};
}
static u32 sha256_rotate(u32 value, unsigned n) {
    return value >> n | value << (32 - n);
}
static void sha256_block(Sha256 *s, const u8 *p) {
    static const u32 k[64] = {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4,
        0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe,
        0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f,
        0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7,
        0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc,
        0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b,
        0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116,
        0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
        0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7,
        0xc67178f2};
    u32 w[64];
    for (unsigned i = 0; i < 16; i++, p += 4)
        w[i] = (u32)p[0] << 24 | (u32)p[1] << 16 | (u32)p[2] << 8 | p[3];
    for (unsigned i = 16; i < 64; i++) {
        u32 x = w[i - 15], y = w[i - 2];
        u32 s0 = sha256_rotate(x, 7) ^ sha256_rotate(x, 18) ^ (x >> 3);
        u32 s1 = sha256_rotate(y, 17) ^ sha256_rotate(y, 19) ^ (y >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    u32 a = s->state[0], b = s->state[1], c = s->state[2], d = s->state[3];
    u32 e = s->state[4], f = s->state[5], g = s->state[6], h = s->state[7];
    for (unsigned i = 0; i < 64; i++) {
        u32 choice = (e & f) ^ (~e & g);
        u32 majority = (a & b) ^ (b & c) ^ (c & a);
        u32 high = sha256_rotate(e, 6) ^ sha256_rotate(e, 11) ^ sha256_rotate(e, 25);
        u32 low = sha256_rotate(a, 2) ^ sha256_rotate(a, 13) ^ sha256_rotate(a, 22);
        u32 first = h + high + choice + k[i] + w[i];
        h = g;
        g = f;
        f = e;
        e = d + first;
        d = c;
        c = b;
        b = a;
        a = first + low + majority;
    }
    s->state[0] += a;
    s->state[1] += b;
    s->state[2] += c;
    s->state[3] += d;
    s->state[4] += e;
    s->state[5] += f;
    s->state[6] += g;
    s->state[7] += h;
}
static void sha256_feed(Sha256 *s, const u8 *data, unsigned n) {
    unsigned held = s->count % 64;
    s->count += n;
    if (held) {
        unsigned copy = n < 64 - held ? n : 64 - held;
        memcpy(s->pending + held, data, copy);
        if (copy != 64 - held)
            return;
        sha256_block(s, s->pending);
        data += copy;
        n -= copy;
    }
    while (n >= 64) {
        sha256_block(s, data);
        data += 64;
        n -= 64;
    }
    if (n)
        memcpy(s->pending, data, n);
}
static void sha256_end(Sha256 *s, u8 out[32]) {
    unsigned used = s->count % 64;
    s->pending[used++] = 0x80;
    if (used > 56) {
        memset(s->pending + used, 0, 64 - used);
        sha256_block(s, s->pending);
        used = 0;
    }
    memset(s->pending + used, 0, 56 - used);
    for (unsigned i = 0; i < 8; ++i)
        s->pending[63 - i] = (u8)((s->count * 8) >> (i * 8));
    sha256_block(s, s->pending);
    for (unsigned i = 0; i < 32; ++i)
        out[i] = s->state[i / 4] >> (24 - (i % 4) * 8);
    memset(s, 0, sizeof *s);
}
