// Check native flag words before the compiler can overwrite them.
typedef unsigned U;
typedef unsigned long long Q;
typedef void *H;
#define API __declspec(dllimport)
API H CreateThread(H, Q, U (*)(H), H, U, U *);
API U WaitForSingleObject(H, U);
API int GetExitCodeThread(H, U *);
API int CloseHandle(H);
API __declspec(noreturn) void ExitProcess(U);
#define CHECK(x, n)                                                                                \
    do {                                                                                           \
        if (!(x))                                                                                  \
            ExitProcess(n);                                                                        \
    } while (0)
typedef struct {
    Q value, flags;
} Pair;
void combine(Q a, Q b, Q input, Pair out[4]);
void retain(Q mask, Q out[7]);

static const Q values[] = {0,
                           1,
                           15,
                           16,
                           0x7fffffff,
                           0x80000000,
                           0xffffffff,
                           0x7fffffffffffffffULL,
                           0x8000000000000000ULL,
                           0x8000000080000000ULL,
                           0xffffffff80000000ULL,
                           0xabcdef0123456789ULL,
                           0x5555555555555555ULL,
                           0xaaaaaaaaaaaaaaaaULL,
                           ~1ULL,
                           ~0ULL};

// Count carries one bit at a time, independent of the interpreter ALU.
// Subtraction is a + ~b + !borrow. On x64 convert the carries to borrows.
static int valid(Q a, Q b, U input, U sub, U width, Pair actual) {
    Q value = 0;
    U carry = input ^ sub, previous = 0;
#ifdef _M_X64
    U half = 0, even = 1;
#endif
    if (sub)
        b = ~b;
    for (U i = 0; i < width; i++) {
        previous = carry;
        U total = (a & 1) + (b & 1) + carry;
        value |= (Q)(total & 1) << i;
        carry = total >> 1;
#ifdef _M_X64
        if (i == 3)
            half = carry ^ sub;
        if (i < 8)
            even ^= total & 1;
#endif
        a >>= 1;
        b >>= 1;
    }
    U sign = value >> (width - 1), z = !value, v = previous ^ carry;
#ifdef _M_X64
    U expected = (carry ^ sub) | (even << 2) | (half << 4) | (z << 6) | (sign << 7) | (v << 11);
    return actual.value == value && (actual.flags & 0x8d5) == expected;
#else
    U expected = (sign << 31) | (z << 30) | (carry << 29) | (v << 28);
    return actual.value == value && actual.flags == expected;
#endif
}

#ifdef GROUPED
API const unsigned short *GetCommandLineW(void);
static U group;
#endif
static U run(H side) {
    for (U i = 0; i < 8; i++) {
#ifdef GROUPED
        if (i != group)
            continue;
#endif
        Q state[7];
#ifdef _M_X64
        Q request = side ? 0xed7 : 0x202;
        retain(request, state);
        CHECK((state[0] & 0xed7) == request, 10);
        CHECK(state[1] == (request & 255), 11);
        CHECK((state[2] & 0xcd5) == (request & 0xc00), 12);
        CHECK((state[3] & 0x401) == 0x401 && !(state[4] & 0x401), 13);
#else
        Q request = (Q)(i + (side ? 8 : 0)) << 28;
        retain(request, state);
        CHECK(state[0] == request && state[6] == request, 14);
        CHECK(state[1] == ((i & 4) ? 0 : 8), 15);
        CHECK(state[2] == ((i & 4) ? 0 : ~7u) && state[3] == ((i & 4) ? 0 : -7ULL), 16);
        CHECK(state[4] == !!(i & 2) && state[5] == ((i & 2) ? 0 : ~0ULL), 17);
#endif
        Q a = values[i + (side ? 8 : 0)];
        for (U j = 0; j < 16; j++)
            for (U c = 0; c < 2; c++) {
                Pair result[4];
                combine(a, values[j], c, result);
                for (U k = 0; k < 4; k++)
                    CHECK(valid(a, values[j], c, k & 1, k < 2 ? 64 : 32, result[k]), 20 + k);
            }
    }
    return 47;
}
void start(void) {
#ifdef GROUPED
    const unsigned short *line = GetCommandLineW();
    U n = 0;
    while (line[n])
        n++;
    CHECK(n >= 2 && line[n - 2] == ' ' && line[n - 1] >= '0' && line[n - 1] <= '7', 5);
    group = line[n - 1] - '0';
#endif
    H thread = CreateThread(0, 0, run, (H)1, 0, 0);
    CHECK(thread, 1);
    CHECK(run(0) == 47, 2);
    U result;
    CHECK(WaitForSingleObject(thread, 5000) == 0 && GetExitCodeThread(thread, &result) &&
              result == 47,
          3);
    CHECK(CloseHandle(thread), 4);
    ExitProcess(0);
}
