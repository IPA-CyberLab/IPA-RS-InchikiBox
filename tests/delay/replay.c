// Hold on to a delay thunk after the initial resolution, then call it
// deliberately. A saved import pointer need not follow subsequent IAT writes.
#include "common.h"
API H GetModuleHandleA(const char *);
API H LoadLibraryExA(const char *, H, U);
API int FreeLibrary(H);
API H GetProcAddress(H, const char *);
API U GetCurrentProcessId(void);
API U GetLastError(void);
API Q Store(Q, Q, Q, Q, Q, Q, Q, Q);
API Q ReadBack(void);
API double Mix(double, double, double, double, double);
API U ProcessNumber(void);
API void RememberError(U);
API int MultiByteToWideChar(U, U, const char *, int, unsigned short *, int);
typedef Q (*StoreCall)(Q, Q, Q, Q, Q, Q, Q, Q);
typedef struct {
    U flags, name, module, iat, names, bound, unload, timestamp;
} Delay;
typedef struct {
    H *entry, original, resolved;
} Saved;
_Static_assert(sizeof(Delay) == 32 && sizeof(H) == 8, "PE32+ delay-load layout");
static Saved slots[6];
static volatile U calls, modules, replays;
static H *loaded[2];
#define CHECK(x, code)                                                                             \
    do {                                                                                           \
        if (!(x))                                                                                  \
            ExitProcess(code);                                                                     \
    } while (0)
H __delayLoadHelper2(const Delay *d, H *entry) {
    unsigned char *base = GetModuleHandleA(0);
    CHECK(base && d && d->flags == 1 && !d->bound && !d->unload && !d->timestamp, 50);
    for (U i = 0; i < calls; i++) {
        if (slots[i].entry == entry) {
            CHECK(*entry == slots[i].resolved, 56);
            ++replays;
            return *entry;
        }
    }
    Q index = entry - (H *)(base + d->iat);
    CHECK(index < 5 && calls < 6, 51);
    Q key = ((const Q *)(base + d->names))[index];
    H *module = (H *)(base + d->module);
    if (!*module) {
        CHECK(modules < 2, 52);
        const char *name = (const char *)(base + d->name);
        mark('h');
        *module = LoadLibraryExA(name, 0, name[0] == 'I' ? 0x200 : 0x800);
        CHECK(*module, 53);
        loaded[modules++] = module;
    }
    int ordinal = (int)(key >> 63);
    const char *symbol = ordinal ? (const char *)(key & 65535) : (const char *)base + key + 2;
    H address = GetProcAddress(*module, symbol);
    CHECK(address && *entry && address != *entry, 54);
    slots[calls++] = (Saved){entry, *entry, address};
    *entry = address;
    mark(ordinal ? 'o' : 'n');
    return address;
}
static void reset(void) {
    while (calls) {
        const Saved *saved = slots + --calls;
        *saved->entry = saved->original;
    }
    while (modules) {
        H *cell = loaded[--modules];
        H module = *cell;
        *cell = 0;
        CHECK(FreeLibrary(module), 55);
    }
}
static void visit(void) {
    CHECK(!GetModuleHandleA("IBNotes.dll"), 10);
    CHECK(Store(1, 2, 3, 4, 5, 6, 7, 8) == 209 && calls == 1 && modules == 1, 11);
    CHECK(GetModuleHandleA("IBNotes.dll"), 12);
    CHECK(Store(8, 7, 6, 5, 4, 3, 2, 1) == 329 && calls == 1, 13);
    mark('r');
    StoreCall cached = (StoreCall)slots[0].original;
    StoreCall resolved = (StoreCall)*slots[0].entry;
    U before = replays;
    CHECK(resolved(0, 0, 0, 0, 0, 0, 0, 0) == 329 && replays == before, 21);
    CHECK(cached(0, 0, 0, 0, 0, 0, 0, 0) == 329 && calls == 1 && replays == before + 1, 22);
    mark('c');
    CHECK(ReadBack() == 329 && calls == 2, 14);
    CHECK(Mix(1.25, 2.5, 3.75, 4.0, 6.5) == 18.0 && calls == 3, 15);
    CHECK(ProcessNumber() == GetCurrentProcessId() && calls == 4, 16);
    RememberError(123456);
    CHECK(GetLastError() == 123456 && calls == 5, 17);
    unsigned short text[4];
    CHECK(MultiByteToWideChar(932, 0, "\x93\xfa\x96\x7b", -1, text, 4) == 3, 18);
    CHECK(text[0] == 0x65e5 && text[1] == 0x672c && !text[2] && calls == 6 && modules == 2, 19);
    reset();
    CHECK(!GetModuleHandleA("IBNotes.dll"), 20);
}
void start(void) {
    mark('s');
    visit();
    mark('-');
    visit();
    mark('e');
    ExitProcess(0);
}
int _fltused;
