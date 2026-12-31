#include "api.h"
static W out[384];
static W leaf[80] = L"..\\文書.txt";
static W exact[8] = L"???#XY";
static void observe(U status, const W *want) {
    note(status);
    note(!status && equal(out, want));
}
void start(void) {
    observe(PathCchCanonicalize(out, 384, L"C:\\表\\..\\ソ\\.\\a..."), L"C:\\ソ\\a");
    observe(PathCchCanonicalize(out, 384, L"x/./a/b"), L"x/./a/b");
    observe(PathCchCanonicalize(out, 384, L""), L"\\");
    observe(PathCchCanonicalize(out, 384, L"C:\\..\\x"), L"C:\\x");
    observe(PathCchCanonicalize(out, 384, L"D:\\*..."), L"D:\\*.");
    observe(PathCchCanonicalizeEx(out, 384, L"C:\\a. ", Keep), L"C:\\a. ");
    observe(PathCchCanonicalizeEx(out, 384, L"E:\\a\\..\\表", Slash), L"E:\\表\\");
    observe(PathCchCombine(out, 384, L"C:\\one", L"two"), L"C:\\one\\two");
    observe(PathCchCombine(out, 384, out, L"..\\日本語"), L"C:\\one\\日本語");
    observe(PathCchCombine(out, 384, out, L"\\new"), L"C:\\new");
    observe(PathCchCombine(out, 384, out, L"D:\\x"), L"D:\\x");
    note(PathCchCombine(leaf, 80, L"D:\\文書\\作業", leaf));
    note(equal(leaf, L"D:\\文書\\文書.txt"));
    observe(PathCchCombine(out, 384, 0, L"C:\\one"), L"C:\\one");
    observe(PathCchCombine(out, 384, L"C:\\one", 0), L"C:\\one");
    observe(PathCchAppend(out, 384, L"\\two"), L"C:\\one\\two");
    observe(PathCchAppendEx(out, 384, L"..\\表", Slash), L"C:\\one\\表\\");
    observe(PathCchAppend(out, 384, L"\\\\node\\share\\folder"), L"\\\\node\\share\\folder");
    observe(PathCchCombineEx(out, 384, out, L"..\\file", 0), L"\\\\node\\share\\file");
    observe(PathCchCombineEx(out, 384, L"D:\\作業", L"a.", Extended), L"\\\\?\\D:\\作業\\a.");
    note(PathCchCombine(exact, 4, L"C:\\", L"X"));
    note(exact[4] == 'X');
    note(PathCchCombine(exact, 5, L"C:\\", L"X"));
    note(equal(exact, L"C:\\X") && exact[5] == 'Y');
    note(PathCchCombine(out, 0, L"C:\\", L"Y"));
    note(PathCchCanonicalizeEx(out, 384, L"D:\\a", Force));
    note(PathCchCanonicalizeEx(out, 384, L"D:\\a", Long | Force | Short));
    fill();
    observe(PathCchCanonicalizeEx(out, 384, path, Long | Force), path);
    U status = PathCchCanonicalizeEx(out, 384, path, Long | Short);
    note(status);
    note(!status && out[0] == '\\' && out[1] == '\\' && out[2] == '?' && out[3] == '\\' &&
         equal(out + 4, path));
    finish();
}
