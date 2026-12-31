#include "api.h"

API Q CreateThread(void *, Q, D (*)(Q), Q, D, D *);
API D WaitForSingleObject(Q, D);
API int GetExitCodeThread(Q, D *);
API int CloseHandle(Q);
API D CoGetApartmentType(D *, D *);
API D CoInitializeEx(void *, D);
API void CoUninitialize(void);

static int apartment(D expected) {
    D kind = 77, qualifier = 88;
    return !CoGetApartmentType(&kind, &qualifier) && kind == expected && !qualifier;
}

static D reader(Q text) {
    Q copy = 0;
    if (RoInitialize(1) || !apartment(1) || CoInitializeEx(0, 0) != 1)
        return 40;
    if (WindowsDuplicateString(text, &copy) || !matches(copy, L"東京\0\U0001f5fb", 5) ||
        WindowsDeleteString(copy))
        return 41;
    CoUninitialize();
    if (!apartment(1))
        return 42;
    RoUninitialize();
    return 0;
}

static void thread(Q text) {
    D result = 0;
    Q t = CreateThread(0, 0, reader, text, 0, 0);
    if (!t || WaitForSingleObject(t, 5000) || !GetExitCodeThread(t, &result) || !CloseHandle(t))
        ExitProcess(39);
    if (result)
        ExitProcess(result);
}

static void empty(void) {
    Q a = 7, b = 8;
    int has = 9;
    if (WindowsCreateString(0, 0, &a) || a || !matches(a, L"", 0) ||
        WindowsStringHasEmbeddedNull(a, &has) || has || WindowsDuplicateString(a, &b) || b ||
        WindowsDeleteString(a) || WindowsDeleteString(b))
        ExitProcess(3);
}

static Q fastpass(void) {
    struct {
        Q before;
        Header header;
        Q after;
    } temp;
    temp.before = 123;
    temp.after = 456;
    W source[] = {0x6771, 0x4eac, 0, 0xd83d, 0xddfb, 0};
    Q h = 0, dup = 0;
    if (WindowsCreateStringReference(source, 5, &temp.header, &h) ||
        WindowsGetStringRawBuffer(h, 0) != source || !matches(h, L"東京\0\U0001f5fb", 5))
        ExitProcess(4);
    int has = 0;
    if (WindowsStringHasEmbeddedNull(h, &has) || !has || WindowsDuplicateString(h, &dup) ||
        WindowsDeleteString(h) || temp.before != 123 || temp.after != 456)
        ExitProcess(5);
    source[0] = 1;
    if (!matches(dup, L"東京\0\U0001f5fb", 5))
        ExitProcess(6);
    return dup;
}

static void strings(Q text) {
    W name[] = {0x6771, 0x4eac, 0, 'Z', '!'};
    Q a = 0, b = 0, joined = 0, sub = 0, tail = 0;
    if (WindowsCreateString(name, 4, &a) || !a)
        ExitProcess(7);
    name[1] = 0;
    if (!matches(a, L"東京\0Z", 4) || WindowsDuplicateString(a, &b) || WindowsDeleteString(a) ||
        !matches(b, L"東京\0Z", 4))
        ExitProcess(8);
    int order = 99;
    if (WindowsCompareStringOrdinal(text, b, &order) || order != 1 ||
        WindowsCompareStringOrdinal(b, text, &order) || order != -1 ||
        WindowsCompareStringOrdinal(b, b, &order) || order)
        ExitProcess(9);
    if (WindowsConcatString(b, text, &joined) || WindowsDeleteString(b) ||
        !matches(joined, L"東京\0Z東京\0\U0001f5fb", 9))
        ExitProcess(10);
    if (WindowsSubstringWithSpecifiedLength(joined, 3, 3, &sub) || !matches(sub, L"Z東京", 3) ||
        WindowsSubstring(joined, 7, &tail) || !matches(tail, L"\U0001f5fb", 2) ||
        WindowsDeleteString(sub) || WindowsDeleteString(tail))
        ExitProcess(11);
    if (WindowsSubstring(joined, 9, &tail) || tail ||
        WindowsSubstring(joined, 10, &sub) != 0x8000000b ||
        WindowsSubstringWithSpecifiedLength(joined, 8, 2, &sub) != 0x8000000b ||
        WindowsSubstringWithSpecifiedLength(joined, 1, ~0u, &sub) != 0x80070057 ||
        WindowsDeleteString(joined))
        ExitProcess(12);
}

static void buffers(void) {
    W *p = 0;
    Q b = 0, s = 0;
    if (WindowsPreallocateStringBuffer(3, &p, &b) || !b || !p || p[3])
        ExitProcess(13);
    p[0] = 0x65e5;
    p[1] = 0x672c;
    p[2] = 0x8a9e;
    if (WindowsPromoteStringBuffer(b, &s) || !matches(s, L"日本語", 3) ||
        WindowsGetStringRawBuffer(s, 0) != p || WindowsDeleteString(s))
        ExitProcess(14);
    for (D i = 0; i < 600; i++)
        if (WindowsPreallocateStringBuffer(2, &p, &b) || WindowsDeleteStringBuffer(b))
            ExitProcess(15);
}

void start(void) {
    if (RoInitialize(0) || !apartment(3) || RoInitialize(0) != 1 || RoInitialize(1) != 0x80010106)
        ExitProcess(1);
    RoUninitialize();
    if (!apartment(3))
        ExitProcess(2);
    empty();
    Q text = fastpass();
    strings(text);
    buffers();
    thread(text);
    if (!matches(text, L"東京\0\U0001f5fb", 5) || WindowsDeleteString(text))
        ExitProcess(16);
    RoUninitialize();
    ExitProcess(0);
}
