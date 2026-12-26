// Freestanding Win32 probe. All intrinsic operations lower to guest
// instructions. Each failed observation gets its own process status.
typedef unsigned int U;
typedef U Quad __attribute__((vector_size(16)));
__declspec(dllimport) __declspec(noreturn) void ExitProcess(U);
static volatile U value;
static volatile Quad input = {0xffffffff, 0x80000000, 1, 0xfedcba98};
static volatile Quad delta = {3, 0x80000000, 0xffffffff, 0x12345678};
static volatile Quad result;
#define CHECK(x, n)                                                                                \
    do {                                                                                           \
        if (!(x))                                                                                  \
            ExitProcess(n);                                                                        \
    } while (0)
void start(void) {
    __atomic_store_n(&value, 9, __ATOMIC_RELEASE);
    CHECK(__atomic_load_n(&value, __ATOMIC_ACQUIRE) == 9, 1);
    CHECK(__atomic_fetch_add(&value, 3, __ATOMIC_SEQ_CST) == 9, 2);
    U expected = 42;
    CHECK(
        !__atomic_compare_exchange_n(&value, &expected, 97, 0, __ATOMIC_SEQ_CST, __ATOMIC_ACQUIRE),
        3);
    CHECK(expected == 12, 4);
    CHECK(__atomic_compare_exchange_n(&value, &expected, 73, 0, __ATOMIC_SEQ_CST, __ATOMIC_ACQUIRE),
          5);
    CHECK(__atomic_exchange_n(&value, 0, __ATOMIC_SEQ_CST) == 73, 6);
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    CHECK(value == 0, 7);
    Quad a = input;
    result = (a + delta) ^ a;
    CHECK(result[0] == 0xfffffffd, 8);
    CHECK(result[1] == 0x80000000, 9);
    CHECK(result[2] == 1, 10);
    CHECK(result[3] == ((0xfedcba98u + 0x12345678u) ^ 0xfedcba98u), 11);
    ExitProcess(0);
}
