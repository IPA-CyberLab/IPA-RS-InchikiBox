#include "../cchjoin/api.h"
static void release(W *text) {
    note(text && !LocalFree(text));
}
void start(void) {
    W *a = 0, *b = 0;
    note(PathAllocCanonicalize(L"C:\\表\\.\\資料\\..\\ソ", Slash, &a));
    CHECK(a, 21);
    note(equal(a, L"C:\\表\\ソ\\"));
    note(PathAllocCombine(a, L"\\文書.txt", 0, &b));
    CHECK(b, 22);
    note(a != b && equal(b, L"C:\\文書.txt"));
    note(equal(a, L"C:\\表\\ソ\\"));
    release(a);
    note(equal(b, L"C:\\文書.txt"));
    release(b);
    a = 0;
    note(PathAllocCombine(0, L"\\\\node\\share\\表", Extended, &a));
    note(a && equal(a, L"\\\\?\\UNC\\node\\share\\表"));
    release(a);
    a = 0;
    note(PathAllocCombine(L"C:\\one\\two\\..\\three", 0, 0, &a));
    note(a && equal(a, L"C:\\one\\three"));
    release(a);
    a = 0;
    note(PathAllocCanonicalize(L"D:\\作業. ", Keep, &a));
    note(a && equal(a, L"D:\\作業. "));
    release(a);
    a = 0;
    fill();
    note(PathAllocCanonicalize(path, Long | Force, &a));
    note(a && equal(a, path));
    release(a);
    a = 0;
    note(PathAllocCombine(path, L"..\\完了", Long | Force, &a));
    path[303] = 0x5b8c;
    path[304] = 0x4e86;
    note(a && equal(a, path));
    release(a);
    a = 0;
    note(PathAllocCombine(L"C:\\one", L"two", Force, &a));
    note(!a);
    if (a)
        LocalFree(a);
    finish();
}
