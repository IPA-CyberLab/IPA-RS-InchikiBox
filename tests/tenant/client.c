// Disposable Linux sessions only. Each process keeps its handles live until
// all other sessions have completed their own name lookup attempts.
typedef void *H;
typedef unsigned U;
typedef unsigned short W;
typedef unsigned long long Q;
#define API __declspec(dllimport)
API __declspec(noreturn) void ExitProcess(U);
API U GetLastError(void);
API void SetLastError(U);
API H GetStdHandle(U);
API int ReadFile(H, void *, U, U *, H);
API int WriteFile(H, const void *, U, U *, H);
API int CloseHandle(H);
API H CreateFileW(const W *, U, U, H, U, U, H);
API int SetFilePointerEx(H, Q, Q *, U);
API H CreateEventW(H, int, int, const W *);
API H OpenEventW(U, int, const W *);
API H CreateMutexW(H, int, const W *);
API H OpenMutexW(U, int, const W *);
API int ReleaseMutex(H);
API H CreateFileMappingW(H, H, U, U, U, const W *);
API H OpenFileMappingW(U, int, const W *);
API H MapViewOfFile(H, U, U, U, Q);
API int UnmapViewOfFile(const void *);
API H CreateNamedPipeW(const W *, U, U, U, U, U, U, H);
API int WaitNamedPipeW(const W *, U);
API U RegCreateKeyExW(H, const W *, U, W *, U, U, void *, H *, U *);
API U RegOpenKeyExW(H, const W *, U, U, H *);
API U RegCloseKey(H);
API U RegSetValueExW(H, const W *, U, U, const void *, U);
API U RegQueryValueExW(H, const W *, U *, U *, void *, U *);
#define CHECK(c, n)                                                                                \
    do {                                                                                           \
        if (!(c))                                                                                  \
            ExitProcess(n);                                                                        \
    } while (0)
#define ROOT ((H)0xffffffff80000001ull)
#define BAD ((H) - 1)
static const W root[] = L"Software\\InchikiBox-F64A19D5\\顧客試験";
static W path[] = L"\\\\.\\pipe\\A専用";
static W label[3];
static const W *name(char tenant, W kind) {
    label[0] = (W)tenant;
    label[1] = kind;
    return label;
}
static void receive(void *buffer, U n) {
    char *p = buffer;
    while (n) {
        U take;
        CHECK(ReadFile(GetStdHandle(-10), p, n, &take, 0) && take && take <= n, 60);
        p += take;
        n -= take;
    }
}
static void output(H h, const void *p, U n) {
    U used;
    CHECK(WriteFile(h, p, n, &used, 0) && used == n, 61);
}
static void barrier(char done, char next) {
    output(GetStdHandle(-11), &done, 1);
    receive(&done, 1);
    CHECK(done == next, 62);
}
static Q read_word(H f) {
    Q word;
    U n;
    CHECK(SetFilePointerEx(f, 0, 0, 0) && ReadFile(f, &word, 8, &n, 0) && n == 8, 63);
    return word;
}
void start(void) {
    char input[3];
    receive(input, 3);
    int create = input[0] == '1';
    char me = input[1], other = input[2];
    CHECK(me != other && me >= 'A' && me <= 'H' && other >= 'A' && other <= 'H', 1);
    CHECK(create || input[0] == '2', 2);
    H file = CreateFileW(L"共通名.bin", 0xc0000000u, 0, 0, create ? 1 : 3, 128, 0);
    H private = CreateFileW(name(me, L'記'), 0xc0000000u, 0, 0, create ? 1 : 3, 128, 0);
    CHECK(file != BAD && private != BAD, 3);
    H key, own;
    U how;
    Q value;
    if (create) {
        receive(&value, 8);
        output(file, &value, 8);
        output(private, &value, 8);
        CHECK(!RegCreateKeyExW(ROOT, root, 0, 0, 0, 0x2001f, 0, &key, &how) && how == 1, 4);
        CHECK(!RegCreateKeyExW(key, name(me, L'登'), 0, 0, 0, 0x2001f, 0, &own, &how) && how == 1,
              5);
        CHECK(!RegSetValueExW(key, L"試験", 0, 3, &value, 8), 6);
    } else {
        value = read_word(file);
        CHECK(!RegOpenKeyExW(ROOT, root, 0, 0x20019, &key), 7);
        CHECK(!RegOpenKeyExW(key, name(me, L'登'), 0, 0x20019, &own), 8);
    }
    SetLastError(0);
    H mapping = CreateFileMappingW(BAD, 0, 4, 0, 4096, L"各社共通");
    CHECK(mapping && GetLastError() != 183, 9);
    volatile Q *p = MapViewOfFile(mapping, 2, 0, 0, 0);
    CHECK(p && !p[0] && !p[511], 10);
    p[0] = value;
    p[511] = ~value;
    H local = CreateFileMappingW(BAD, 0, 4, 0, 4096, name(me, L'共'));
    H ready = CreateEventW(0, 0, 1, name(me, L'合'));
    H mutex = CreateMutexW(0, 1, name(me, L'錠'));
    path[9] = me;
    H pipe = CreateNamedPipeW(path, 0x80003, 14, 1, 64, 64, 500, 0);
    CHECK(ready && mutex && local && pipe != BAD, 11);
    CHECK(WaitNamedPipeW(path, 1), 12);
    barrier('R', 'G');
    CHECK(!OpenEventW(0x100000, 0, name(other, L'合')) && GetLastError() == 2, 13);
    CHECK(!OpenMutexW(0x100000, 0, name(other, L'錠')) && GetLastError() == 2, 14);
    CHECK(!OpenFileMappingW(4, 0, name(other, L'共')) && GetLastError() == 2, 15);
    CHECK(CreateFileW(name(other, L'記'), 0x80000000u, 0, 0, 3, 128, 0) == BAD &&
              GetLastError() == 2,
          16);
    path[9] = other;
    CHECK(!WaitNamedPipeW(path, 1) && GetLastError() == 2, 17);
    H absent;
    CHECK(RegOpenKeyExW(key, name(other, L'登'), 0, 0x20019, &absent) == 2, 18);
    CHECK(read_word(file) == value && read_word(private) == value, 19);
    CHECK(p[0] == value && p[511] == ~value, 20);
    Q reg = 0;
    U type, bytes = 8;
    CHECK(!RegQueryValueExW(key, L"試験", 0, &type, &reg, &bytes) && type == 3 && bytes == 8 &&
              reg == value,
          21);
    barrier('K', 'Q');
    CHECK(UnmapViewOfFile((const void *)p) && CloseHandle(mapping) && CloseHandle(local), 22);
    CHECK(ReleaseMutex(mutex) && CloseHandle(mutex) && CloseHandle(ready) && CloseHandle(pipe), 23);
    CHECK(CloseHandle(file) && CloseHandle(private) && !RegCloseKey(own) && !RegCloseKey(key), 24);
    output(GetStdHandle(-11), &reg, 8);
    ExitProcess(0);
}
