// Private command set of a memory-backed test device. No hardware I/O.
typedef unsigned int U;
typedef unsigned short W;
typedef unsigned long long Q;
typedef unsigned char B;
typedef void *H;
#define API __declspec(dllimport)
enum {
    Type = 0x8057,
    Report = 0x80576040u, // METHOD_BUFFERED, FILE_READ_DATA
    Echo = 0x8057e044u,   // METHOD_BUFFERED, read and write
    Reject = 0x8057a048u, // Private error for NT callers
    Bytes = 192
};
typedef struct {
    U opens, flushes, cleanups, closes;
    U pid, access, share, options;
    Q position;
} ReportData;
