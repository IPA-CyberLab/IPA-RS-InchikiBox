// Kernel32 synchronization primitives on four guest threads. No CRT.
typedef unsigned long D;
typedef unsigned long long Word;
typedef void *H;
typedef D (*Worker)(void *);
typedef struct {
    Word opaque[5];
} Critical;
typedef struct {
    Word opaque;
} ReaderWriter;
typedef struct {
    Word opaque;
} Condition;
#define API __declspec(dllimport)
API __declspec(noreturn) void ExitProcess(D);
API H CreateThread(void *, Word, Worker, void *, D, D *);
API D GetLastError(void);
API H CreateEventW(void *, int, int, const unsigned short *);
API int SetEvent(H);
API D WaitForSingleObject(H, D);
API int CloseHandle(H);
API void InitializeCriticalSection(Critical *);
API int InitializeCriticalSectionEx(Critical *, D, D);
API int InitializeCriticalSectionAndSpinCount(Critical *, D);
API D SetCriticalSectionSpinCount(Critical *, D);
API void EnterCriticalSection(Critical *);
API int TryEnterCriticalSection(Critical *);
API void LeaveCriticalSection(Critical *);
API void DeleteCriticalSection(Critical *);
API void InitializeSRWLock(ReaderWriter *);
API void AcquireSRWLockExclusive(ReaderWriter *);
API void AcquireSRWLockShared(ReaderWriter *);
API unsigned char TryAcquireSRWLockExclusive(ReaderWriter *);
API unsigned char TryAcquireSRWLockShared(ReaderWriter *);
API void ReleaseSRWLockExclusive(ReaderWriter *);
API void ReleaseSRWLockShared(ReaderWriter *);
API void InitializeConditionVariable(Condition *);
API int SleepConditionVariableCS(Condition *, Critical *, D);
API int SleepConditionVariableSRW(Condition *, ReaderWriter *, D, D);
API void WakeConditionVariable(Condition *);
API void WakeAllConditionVariable(Condition *);
#define CHECK(x, n)                                                                                \
    do {                                                                                           \
        if (!(x))                                                                                  \
            ExitProcess(n);                                                                        \
    } while (0)
static Critical section;
static ReaderWriter rw;
static Condition start_work, finish_work;
static H tried, sleeping, release_readers, ready[2], waiting[2];
static volatile D stage;
static D helper(void *context) {
    Critical *cs = context;
    CHECK(!TryEnterCriticalSection(cs), 41);
    CHECK(SetEvent(tried), 42);
    EnterCriticalSection(cs);
    CHECK(!stage, 43);
    stage = 1;
    CHECK(SetEvent(sleeping), 44);
    while (stage == 1)
        CHECK(SleepConditionVariableCS(&start_work, cs, 3000), 45);
    CHECK(stage == 2 && TryEnterCriticalSection(cs), 46);
    LeaveCriticalSection(cs);
    stage = 3;
    WakeConditionVariable(&finish_work);
    LeaveCriticalSection(cs);
    return 0;
}
static D reader(void *context) {
    Word i = (Word)context;
    if (i)
        AcquireSRWLockShared(&rw);
    else
        CHECK(TryAcquireSRWLockShared(&rw), 51);
    CHECK(SetEvent(ready[i]), 52);
    CHECK(WaitForSingleObject(release_readers, 3000) == 0, 53);
    CHECK(SetEvent(waiting[i]), 54);
    while (stage == 3)
        CHECK(SleepConditionVariableSRW(&start_work, &rw, 3000, 1), 55);
    CHECK(stage == 4 || stage == 5, 56);
    ReleaseSRWLockShared(&rw);
    AcquireSRWLockExclusive(&rw);
    CHECK(stage == 4 || stage == 5, 57);
    stage++;
    WakeAllConditionVariable(&finish_work);
    ReleaseSRWLockExclusive(&rw);
    return 0;
}
void start(void) {
    InitializeCriticalSection(&section);
    EnterCriticalSection(&section);
    CHECK(TryEnterCriticalSection(&section), 1);
    tried = CreateEventW(0, 0, 0, 0);
    sleeping = CreateEventW(0, 0, 0, 0);
    CHECK(tried && sleeping, 2);
    InitializeConditionVariable(&start_work);
    H child = CreateThread(0, 0, helper, &section, 0, 0);
    CHECK(child && !WaitForSingleObject(tried, 3000), 3);
    LeaveCriticalSection(&section);
    CHECK(WaitForSingleObject(sleeping, 0) == 258, 4);
    LeaveCriticalSection(&section);
    CHECK(!WaitForSingleObject(sleeping, 3000), 5);
    EnterCriticalSection(&section);
    CHECK(stage == 1, 6);
    stage = 2;
    WakeConditionVariable(&start_work);
    CHECK(WaitForSingleObject(child, 0) == 258, 7);
    while (stage == 2)
        CHECK(SleepConditionVariableCS(&finish_work, &section, 3000), 8);
    CHECK(stage == 3, 9);
    CHECK(!SleepConditionVariableCS(&start_work, &section, 1) && GetLastError() == 1460, 10);
    LeaveCriticalSection(&section);
    CHECK(!WaitForSingleObject(child, 3000) && CloseHandle(child), 11);
    CHECK(CloseHandle(tried) && CloseHandle(sleeping), 12);
    DeleteCriticalSection(&section);
    CHECK(InitializeCriticalSectionAndSpinCount(&section, 128), 13);
    SetCriticalSectionSpinCount(&section, 64);
    EnterCriticalSection(&section);
    LeaveCriticalSection(&section);
    DeleteCriticalSection(&section);
    CHECK(InitializeCriticalSectionEx(&section, 0, 0), 14);
    DeleteCriticalSection(&section);

    CHECK(TryAcquireSRWLockExclusive(&rw), 15);
    ReleaseSRWLockExclusive(&rw);
    InitializeSRWLock(&rw);
    H workers[2];
    release_readers = CreateEventW(0, 1, 0, 0);
    CHECK(release_readers, 16);
    for (Word i = 0; i < 2; i++) {
        ready[i] = CreateEventW(0, 0, 0, 0);
        waiting[i] = CreateEventW(0, 0, 0, 0);
        CHECK(ready[i] && waiting[i], 17);
        workers[i] = CreateThread(0, 0, reader, (void *)i, 0, 0);
        CHECK(workers[i] && !WaitForSingleObject(ready[i], 3000), 18);
    }
    CHECK(!TryAcquireSRWLockExclusive(&rw), 19);
    CHECK(SetEvent(release_readers), 20);
    for (Word i = 0; i < 2; i++)
        CHECK(!WaitForSingleObject(waiting[i], 3000), 21);
    AcquireSRWLockExclusive(&rw);
    stage = 4;
    WakeAllConditionVariable(&start_work);
    while (stage != 6)
        CHECK(SleepConditionVariableSRW(&finish_work, &rw, 3000, 0), 22);
    CHECK(!SleepConditionVariableSRW(&finish_work, &rw, 1, 0) && GetLastError() == 1460, 23);
    ReleaseSRWLockExclusive(&rw);
    AcquireSRWLockShared(&rw);
    CHECK(!SleepConditionVariableSRW(&finish_work, &rw, 0, 1) && GetLastError() == 1460, 24);
    ReleaseSRWLockShared(&rw);
    for (Word i = 0; i < 2; i++) {
        CHECK(!WaitForSingleObject(workers[i], 3000), 25);
        CHECK(CloseHandle(workers[i]) && CloseHandle(waiting[i]) && CloseHandle(ready[i]), 26);
    }
    CHECK(CloseHandle(release_readers), 27);
    ExitProcess(0);
}
