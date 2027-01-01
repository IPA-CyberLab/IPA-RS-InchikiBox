// Windows ARM64 peer of the BMI operations. Split a widening product
// into halves. No feature check or extra runtime helper is needed here.
typedef unsigned char Byte;
typedef unsigned long long Q;
typedef unsigned U;

static Q load(const Byte *p, U n) {
    Q v = 0;
    for (U j = 0; j < n; ++j)
        v |= (Q)p[j] << (8 * j);
    return v;
}
static void save(Byte *p, U n, Q v) {
    for (U j = 0; j < n; ++j)
        p[j] = v >> (8 * j);
}
static void lane(const Byte *in, Byte *out, U n) {
    Q x = load(in, n), y = load(in + 16, n);
    U bits = n * 8, start = in[16], length = in[17], k = start % bits;
    Q field = start < bits ? x >> start : 0;
    if (length < bits)
        field &= (1ull << length) - 1;
    Q low = start < bits ? x & ((1ull << start) - 1) : x;
    save(out, n, x & ~y);
    save(out + 16, n, field);
    save(out + 32, n, low);
    Q deposit = 0, extract = 0;
    U position = 0;
    for (U i = 0; i < bits; ++i) {
        if ((x >> i) & 1) {
            deposit |= ((y >> position) & 1) << i;
            extract |= ((y >> i) & 1) << position;
            ++position;
        }
    }
    save(out + 48, n, deposit);
    save(out + 64, n, extract);
    save(out + 80, n, (x >> 13) | (x << (bits - 13)));
    save(out + 96, n, x << k);
    save(out + 112, n, x >> k);
    long long signed_x = n == 4 ? (int)x : (long long)x;
    save(out + 128, n, signed_x >> k);
    unsigned __int128 product = (unsigned __int128)x * y;
    save(out + 144, n, product);
    save(out + 160, n, product >> bits);
}

void transform(const Byte *in, Byte *out) {
    for (U i = 0; i < 16; i += 8)
        lane(in + i, out + i, 8);
    for (U i = 0; i < 16; i += 4)
        lane(in + i, out + 176 + i, 4);
    U a = load(in, 4), b = load(in + 4, 4), c = load(in + 8, 4), d = load(in + 12, 4);
    save(out + 352, 4, a & -a);
    save(out + 356, 4, b & (b - 1));
    save(out + 360, 4, c ^ (c - 1));
    save(out + 364, 4, d ? (U)__builtin_ctz(d) : 32);
}
