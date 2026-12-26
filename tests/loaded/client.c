// Compare publicly documented 64-bit PEB fields and PSAPI v2 for this
// process only. Never assume a particular set or order of Windows DLLs.
typedef unsigned long U;
typedef unsigned short W;
typedef unsigned long long Q;
typedef unsigned char B;
typedef void *H;
typedef struct {
    H base;
    U size;
    H entry;
} Info;
typedef struct Link {
    struct Link *next, *previous;
} Link;
#define API __declspec(dllimport)
API __declspec(noreturn) void ExitProcess(U);
API H GetCurrentProcess(void);
API H GetModuleHandleW(const W *);
API H LoadLibraryW(const W *);
API int FreeLibrary(H);
API int K32EnumProcessModules(H, H *, U, U *);
API int K32EnumProcessModulesEx(H, H *, U, U *, U);
API int K32GetModuleInformation(H, H, Info *, U);
API U K32GetModuleBaseNameW(H, H, W *, U);
API U K32GetModuleFileNameExW(H, H, W *, U);
#define CHECK(x, n)                                                                                \
    do {                                                                                           \
        if (!(x))                                                                                  \
            ExitProcess(n);                                                                        \
    } while (0)
#ifdef _M_X64
Q __readgsqword(U);
#pragma intrinsic(__readgsqword)
static B *environment(void) {
    return (B *)__readgsqword(96);
}
#else
static B *environment(void) {
    B *teb;
    __asm__("mov %0, x18" : "=r"(teb));
    return *(B **)(teb + 96);
}
#endif
static W path[512], name[512];
static H handles[512];
static void verify(H wanted) {
    H process = GetCurrentProcess(), one = 0;
    U need = 0, bytes = 0;
    CHECK(K32EnumProcessModules(process, &one, 8, &need), 1);
    CHECK(one == GetModuleHandleW(0) && need >= 24 && need <= sizeof handles, 2);
    CHECK(K32EnumProcessModulesEx(process, handles, sizeof handles, &bytes, 3), 3);
    CHECK(bytes == need && !(bytes & 7), 4);
    U found = 0;
    for (U i = 0; i < bytes / 8; i++)
        if (handles[i] == wanted)
            found++;
    CHECK(found == 1, 5);
    Info info;
    CHECK(K32GetModuleInformation(process, wanted, &info, sizeof info), 6);
    CHECK(info.base == wanted, 7);
    B *opt = (B *)wanted + *(U *)((B *)wanted + 60) + 24;
    CHECK(info.size == *(U *)(opt + 56), 8);
    if (wanted == one)
        CHECK(info.entry == (B *)one + *(U *)(opt + 16), 9);
    U n = K32GetModuleFileNameExW(process, wanted, path, 512);
    U b = K32GetModuleBaseNameW(process, wanted, name, 512);
    CHECK(n && b && n > b && n < 512 && !name[b] && !path[n] && path[n - b - 1] == '\\', 10);
    for (U i = 0; i < b; i++)
        CHECK((path[n - b + i] | 32) == (name[i] | 32), 11);
    B *peb = environment();
    CHECK(peb && *(B **)(peb + 24), 12);
    Link *head = (Link *)(*(B **)(peb + 24) + 32);
    Link *last = head;
    found = 0;
    U seen = 0;
    for (Link *p = head->next; p != head; p = p->next) {
        CHECK(p && p->previous == last && seen++ < 512, 13);
        last = p;
        B *entry = (B *)p - 16;
        if (*(H *)(entry + 48) != wanted)
            continue;
        found++;
        const W *full = *(const W **)(entry + 80);
        CHECK(*(W *)(entry + 72) == 2 * n && *(W *)(entry + 74) >= 2 * n && full, 14);
        for (U i = 0; i < n; i++)
            CHECK((full[i] | 32) == (path[i] | 32), 15);
    }
    CHECK(last == head->previous && found == 1, 16);
}
void start(void) {
    verify(GetModuleHandleW(0));
    verify(GetModuleHandleW(L"ntdll.dll"));
    verify(GetModuleHandleW(L"kernel32.dll"));
    H ui = LoadLibraryW(L"user32.dll");
    CHECK(ui, 17);
    verify(ui);
    CHECK(FreeLibrary(ui), 18);
    verify(GetModuleHandleW(0));
    ExitProcess(0);
}
