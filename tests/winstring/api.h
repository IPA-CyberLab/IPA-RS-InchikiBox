// Independently declared 64-bit Windows Runtime ABI. No SDK or CRT.
typedef unsigned long D;
typedef unsigned long long Q;
typedef unsigned short W;
typedef union {
    Q alignment;
    unsigned char bytes[24];
} Header;
_Static_assert(sizeof(Header) == 24 && sizeof(D) == 4 && sizeof(void *) == 8, "Windows ABI");
#define API __declspec(dllimport)
API __declspec(noreturn) void ExitProcess(D);
API D RoInitialize(D);
API void RoUninitialize(void);
API D WindowsCreateString(const W *, D, Q *);
API D WindowsCreateStringReference(const W *, D, Header *, Q *);
API D WindowsDeleteString(Q);
API D WindowsDuplicateString(Q, Q *);
API D WindowsGetStringLen(Q);
API const W *WindowsGetStringRawBuffer(Q, D *);
API int WindowsIsStringEmpty(Q);
API D WindowsStringHasEmbeddedNull(Q, int *);
API D WindowsCompareStringOrdinal(Q, Q, int *);
API D WindowsConcatString(Q, Q, Q *);
API D WindowsSubstring(Q, D, Q *);
API D WindowsSubstringWithSpecifiedLength(Q, D, D, Q *);
API D WindowsPreallocateStringBuffer(D, W **, Q *);
API D WindowsPromoteStringBuffer(Q, Q *);
API D WindowsDeleteStringBuffer(Q);
static int matches(Q h, const W *expected, D n) {
    D length = ~0u;
    const W *p = WindowsGetStringRawBuffer(h, &length);
    if (!p || length != n || WindowsGetStringLen(h) != n || p[n] || !!WindowsIsStringEmpty(h) != !n)
        return 0;
    for (D i = 0; i < n; i++)
        if (p[i] != expected[i])
            return 0;
    return 1;
}
