// Only fixed strings, with the same ASCII coding as cchforms.
#include "../pathslots/output.h"
API D PathCchCanonicalizeEx(W *, Q, const W *, D);
API D PathCchCombineEx(W *, Q, const W *, const W *, D);
static W word[96];
static const struct {
    const W *path;
    D flags;
} cases[] = {{L"a\\..", 0},
             {L"a\\..\\..", 0},
             {L"a\\..\\..\\b", 0},
             {L"a\\b\\..\\c", 0},
             {L"a\\b\\..\\..\\x", 0},
             {L"x\\.\\", 0},
             {L"x\\..\\", 0},
             {L".\\..\\x", 0},
             {L"..\\x", 0},
             {L"..\\", 0},
             {L"\\..\\x", 0},
             {L"\\.\\x", 0},
             {L"\\x\\..\\x", 0},
             {L"\\\\n\\s\\a\\..\\", 0},
             {L"\\\\n\\s\\..", 0},
             {L"\\\\n\\s\\..\\..\\z", 0},
             {L"\\\\n\\s\\.", 0},
             {L"\\\\n\\s\\", 0},
             {L"\\\\n\\s\\..\\b", 16},
             {L"C:x\\..\\b", 0},
             {L"C:..\\b", 0},
             {L"C:.", 0},
             {L"C:abc...", 0},
             {L"C:", 16},
             {L"C:a", 16},
             {L"\\a..", 16},
             {L".", 16},
             {L"..", 16},
             {L"a..", 16},
             {L"a\\\\..\\x", 0},
             {L"a\\\\.\\x", 0},
             {L"a\\\\", 0},
             {L"C:\\\\x\\\\..\\b", 0},
             {L"C:\\.\\..\\z", 0},
             {L"C:\\a..\\", 0},
             {L"C:\\a.\\x..", 0},
             {L"a.\\.", 0},
             {L"a..\\b\\..", 0},
             {L"...", 0},
             {L"....", 0},
             {L" .", 0},
             {L" ..", 0},
             {L" . ", 0},
             {L"a... ", 0},
             {L"*...", 32},
             {L"X:\\a...", 32},
             {L"\\x.", 32},
             {L"X:\\x\\..", 8},
             {L"a\\..\\b", 8},
             {L"..\\a.", 8}};
static void emit(D status) {
    if (pos)
        append("/");
    if (status) {
        append("!");
        number(status);
        return;
    }
    append("0");
    for (D i = 0; i < 96; ++i) {
        W c = word[i];
        if (!c)
            return;
        CHECK(c == '.' || c == '?' || c == '*' || c == ':' || c == ' ' || c == '\\' ||
                  (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'),
              42);
        char s[2] = {(char)(c == '\\' ? '-' : c == ' ' ? '_' : c), 0};
        append(s);
    }
    ExitProcess(43);
}
void start(void) {
    for (D i = 0; i < sizeof cases / sizeof cases[0]; ++i)
        emit(PathCchCanonicalizeEx(word, 96, cases[i].path, cases[i].flags));
    emit(PathCchCombineEx(word, 96, L"a", L"\\q", 0));
    emit(PathCchCombineEx(word, 96, L"", L"\\q", 0));
    emit(PathCchCombineEx(word, 96, L"C:", L"q", 0));
    emit(PathCchCombineEx(word, 96, L"C:xy", L"\\q", 0));
    emit(PathCchCombineEx(word, 96, L"a", L"b", 16));
    finish(0);
}
