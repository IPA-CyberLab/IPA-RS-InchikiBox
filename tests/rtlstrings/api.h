// NT counted strings use byte counts for both code-unit widths. Do not
// include numerical pointer values or uninitialized padding in observations.
typedef unsigned U;
typedef unsigned short W;
typedef unsigned char B;
typedef void *H;
typedef struct {
    W len, max;
    H data;
} String;
_Static_assert(sizeof(String) == 16, "64-bit guest counted string");
#define API __declspec(dllimport)
API H GetStdHandle(U);
API int WriteFile(H, const void *, U, U *, H);
API __declspec(noreturn) void ExitProcess(U);
API U GetLastError(void);
API void SetLastError(U);
API void RtlInitUnicodeString(String *, const W *);
API void RtlInitAnsiString(String *, const char *);
API void RtlInitString(String *, const char *);
API void RtlCopyUnicodeString(String *, const String *);
API void RtlCopyString(String *, const String *);
API U RtlAppendUnicodeStringToString(String *, const String *);
API U RtlAppendUnicodeToString(String *, const W *);
API B RtlEqualUnicodeString(const String *, const String *, B);
API B RtlPrefixUnicodeString(const String *, const String *, B);
API int RtlCompareUnicodeString(const String *, const String *, B);
API int RtlCompareString(const String *, const String *, B);
API B RtlEqualString(const String *, const String *, B);
API W RtlUpcaseUnicodeChar(W);
API W RtlDowncaseUnicodeChar(W);
API B RtlUpperChar(B);
API U RtlAnsiStringToUnicodeString(String *, const String *, B);
API U RtlUnicodeStringToAnsiString(String *, const String *, B);
API void RtlFreeUnicodeString(String *);
API void RtlFreeAnsiString(String *);
API U RtlUpcaseUnicodeString(String *, const String *, B);
API U RtlDowncaseUnicodeString(String *, const String *, B);
API U RtlUnicodeStringToInteger(const String *, U, U *);
API U RtlIntegerToUnicodeString(U, U, String *);
API U RtlCharToInteger(const char *, U, U *);
API U RtlUnicodeToUTF8N(B *, U, U *, const W *, U);
API U RtlUTF8ToUnicodeN(W *, U, U *, const B *, U);
#ifndef RTL_SELF
static U output[96], used;
static void note(U value) {
    if (used >= 95)
        ExitProcess(96);
    output[used++] = value;
}
static inline U size(String s) {
    return s.len + ((U)s.max << 16);
}
static __declspec(noreturn) void finish(void) {
    output[95] = used;
    U written;
    ExitProcess(WriteFile(GetStdHandle(-11), output, sizeof output, &written, 0) &&
                        written == sizeof output
                    ? 0
                    : 97);
}
#endif
