// No user interface or filesystem changes in the reference visit.
#include "../ucrtdll/api.h"
API short GetFileTitleW(const W *, W *, W);
API short GetFileTitleA(const char *, char *, W);
API D CommDlgExtendedError(void);
API int GetOpenFileNameW(H);
API int GetSaveFileNameA(H);
static void wide(const W *name, W capacity) {
    W out[32];
    for (D k = 0; k < COUNT(out); k++)
        out[k] = '!';
    int status = GetFileTitleW(name, out, capacity);
    note(status);
    D len = 0, check = 0;
    while (len < COUNT(out) && out[len] && !status) {
        check = (check * 33) + out[len++];
    }
    note(len);
    note(check);
    note(out[0]);
    note(out[capacity]);
}
void start(void) {
    note(CommDlgExtendedError());
    wide(L"C:\\日記\\予定.ibq", 31);
    wide(L"予定.ibq", 7);
    wide(L"予定.ibq", 6);
    wide(L"予定.ibq", 0);
    wide(L"D:\\Folder\\leaf", 31);
    wide(L"folder/name.ibq", 31);
    wide(L"C:leaf", 31);
    wide(L"two words.name1.name2", 31);
    wide(L"folder\\", 31);
    wide(L"C:\\folder\\*.ibq", 31);
    wide(L"?", 31);
    wide(L"", 31);
    wide(L"C:\\[one]\\book.ibq", 31);
    wide(L"\\folder\\[x].ibq", 31);
    wide(L"日記\\買い物メモ", 31);
    char buf[32];
    for (D k = 0; k < COUNT(buf); k++)
        buf[k] = '!';
    note(GetFileTitleA("C:\\file\\two.xyz1", buf, 8));
    note(buf[0]);
    note(GetFileTitleA("C:\\file\\two.xyz1", buf, 9));
    for (D k = 0; k < 10; k++)
        note(buf[k]);
    // Intentionally invalid structure sizes must be rejected before
    // opening a modal dialog or consulting a shell namespace.
    static Q args[19];
    note(GetOpenFileNameW(args) != 0);
    note(CommDlgExtendedError());
    note(CommDlgExtendedError());
    args[0] = 1;
    note(GetSaveFileNameA(args) != 0);
    note(CommDlgExtendedError());
    finish();
}
