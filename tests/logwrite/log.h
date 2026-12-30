// Only for the virtual session. No platform event log is opened in CI.
typedef unsigned long D;
typedef unsigned short W;
typedef unsigned char B;
typedef void *H;
#define API __declspec(dllimport)
#define CHECK(t, code)                                                                             \
    do {                                                                                           \
        if (!(t))                                                                                  \
            ExitProcess(code);                                                                     \
    } while (0)
API __declspec(noreturn) void ExitProcess(D);
API D GetLastError(void);
API H GetStdHandle(D);
API int ReadFile(H, void *, D, D *, H);
API int WriteFile(H, const void *, D, D *, H);
API int GetComputerNameW(W *, D *);
API H CreateEventW(H, int, int, const W *);
API int SetEvent(H);
API int CloseHandle(H);
API D WaitForSingleObject(H, D);
API H RegisterEventSourceA(const char *, const char *);
API H RegisterEventSourceW(const W *, const W *);
API int DeregisterEventSource(H);
API H OpenEventLogA(const char *, const char *);
API H OpenEventLogW(const W *, const W *);
API int CloseEventLog(H);
API int GetNumberOfEventLogRecords(H, D *);
API int GetOldestEventLogRecord(H, D *);
API int ReportEventA(H, W, W, D, H, W, D, const char **, const void *);
API int ReportEventW(H, W, W, D, H, W, D, const W **, const void *);
API int ReadEventLogA(H, D, D, void *, D, D *, D *);
API int ReadEventLogW(H, D, D, void *, D, D *, D *);
typedef struct {
    D length, signature, number, generated, written, id;
    W type, count, category, flags;
    D closing, texts, sidSize, sid, rawSize, raw;
} Record;
_Static_assert(sizeof(Record) == 56 && __builtin_offsetof(Record, texts) == 36, "EVENTLOGRECORD");
static inline H rendezvous(const W *name) {
    H event = CreateEventW(0, 0, 0, name);
    CHECK(event, 90);
    return event;
}
static inline void signal(H e) {
    CHECK(SetEvent(e), 91);
}
static inline void await(H e) {
    CHECK(!WaitForSingleObject(e, 6000), 92);
}
static inline void finish(H a, H b) {
    CHECK(CloseHandle(a) && CloseHandle(b), 93);
    ExitProcess(0);
}
#define TokyoA "\x93\x8c\x8b\x9e"
enum { Packet = 17 };
