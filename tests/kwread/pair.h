// PEs in the same private volume. Only the writer reads the random input.
// The receiver subscribes to the parent before permitting each mutation.
#define KEY_SELF
#include "../ntkeys/api.h"
API H CreateEventW(H, int, int, const W *);
API int CloseHandle(H);
API int SetEvent(H);
API int ResetEvent(H);
API U WaitForSingleObject(H, U);
API U RegNotifyChangeKeyValue(H, int, U, H, int);
#define Branch L"受信箱"
#define EntryName L"順番"
#define CHECK(expr, n)                                                                             \
    do {                                                                                           \
        if (!(expr))                                                                               \
            ExitProcess(n);                                                                        \
    } while (0)
enum { LastSet = 4 };
static inline H branch(H parent, const W *name) {
    H key;
    U disposition;
    CHECK(!RegCreateKeyExW(parent, name, 0, 0, 0, ALL, 0, &key, &disposition) && disposition == 1,
          61);
    return key;
}
static inline void gone(H parent, const W *name) {
    CHECK(!RegDeleteKeyW(parent, name), 62);
}
static inline void shut(H h) {
    CHECK(!RegCloseKey(h), 63);
}
static inline void drop(H h) {
    CHECK(CloseHandle(h), 64);
}
static inline void reset(H h) {
    CHECK(ResetEvent(h), 65);
}
static inline H event(int state) {
    H h = CreateEventW(0, 1, state, 0);
    CHECK(h, 66);
    return h;
}
API int ReadFile(H, void *, U, U *, H);
static const W mailbox[] = L"Software\\InchikiBox\\通知";
enum { Cycles = 12 };
static H turn, finished;
typedef struct {
    U serial;
    unsigned char token[8];
} Letter;
static Letter letter;
_Static_assert(sizeof(Letter) == 12, "registry payload");
static void connect(void) {
    turn = CreateEventW(0, 0, 0, L"次の設定");
    finished = CreateEventW(0, 0, 0, L"設定終了");
    CHECK(turn && finished, 73);
}
static void disconnect(void) {
    drop(turn);
    drop(finished);
    ExitProcess(0);
}
