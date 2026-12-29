// Read-only type-34 inventory. No action dispatch, command output,
// executable names from the MSI, arguments, property contents or scripts.
#include "../msipkg/output.h"
static W text[4097];
static D field(D row, D col) {
    D n = 4097;
    CHECK(!MsiRecordGetStringW(row, col, text, &n) && n < 4097 && !text[n], 10);
    return n;
}
static int eq(W a, W b) {
    return a == b || (a >= 'A' && a <= 'Z' && a + 32 == b) ||
           (b >= 'A' && b <= 'Z' && b + 32 == a);
}
static int starts(D i, const W *s) {
    while (*s)
        if (!text[i] || !eq(text[i++], *s++))
            return 0;
    return 1;
}
// Match a leading property to a declared assignment, without expanding
// it or printing either the name or the assigned text.
static D assignment(D db, const W *key) {
    D view, flags = 0;
    CHECK(!MsiDatabaseOpenViewW(db, L"SELECT `Type`,`Source`,`Target` FROM `CustomAction`", &view), 31);
    CHECK(!MsiViewExecute(view, 0), 32);
    for (D i = 0;; i++) {
        D row, code = MsiViewFetch(view, &row);
        if (code == 259)
            break;
        CHECK(!code && i < 512, 33);
        if ((MsiRecordGetInteger(row, 1) & 63) == 51 && field(row, 2) && same(text, key)) {
            field(row, 3);
            flags |= starts(0, L"[#") ? 1 : starts(0, L"[") ? 2 : 4;
        }
        CHECK(!MsiCloseHandle(row), 34);
    }
    CHECK(!MsiCloseHandle(view), 35);
    return flags;
}
static void describe(D db, D row, D type) {
    D label = field(row, 4);
    CHECK(label && label <= 72, 36);
    for (D i = 0; i < label; i++) {
        W c = text[i];
        CHECK((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') ||
              (c >= 'a' && c <= 'z') || c == '_' || c == '.', 37);
        out[pos++] = c;
    }
    append(" ");
    D n = field(row, 2);
    D dir = same(text, L"SystemFolder") ? 1 : same(text, L"System64Folder") ? 2 :
            same(text, L"WindowsFolder") ? 3 : same(text, L"TARGETDIR") ? 4 :
            same(text, L"INSTALLDIR") ? 6 : n ? 5 : 0;
    n = field(row, 3);
    D quoted = n && text[0] == '"', end = quoted;
    while (end < n && (quoted ? text[end] != '"' : text[end] != ' ' && text[end] != '\t'))
        end++;
    D root = starts(quoted, L"[SystemFolder]") ? 1 : starts(quoted, L"[System64Folder]") ? 2 :
             starts(quoted, L"[WindowsFolder]") ? 3 : starts(quoted, L"[#") ? 4 :
             starts(quoted, L"[$") ? 5 : starts(quoted, L"[") ? 6 : 0;
    D kind = 0, mask = 0;
    for (D i = 0; i < n; i++) {
        if (i >= quoted && i < end && (i == quoted || text[i - 1] == '\\' || text[i - 1] == ']')) {
            if (i + 14 == end && starts(i, L"powershell.exe"))
                kind = 1;
            if (i + 7 == end && starts(i, L"cmd.exe"))
                kind = 2;
            if (i + 7 == end && starts(i, L"reg.exe"))
                kind = 3;
            if (i + 6 == end && starts(i, L"sc.exe"))
                kind = 4;
        }
        if (text[i] == '[' && i + 1 < n) {
            W c = text[i + 1];
            mask |= c == '#' ? 2 : c == '$' ? 4 : c == '!' ? 8 :
                    c == '%' ? 16 : c == '~' ? 32 : c == '\\' ? 64 : 1;
        }
        if (text[i] == '{' || text[i] == '}')
            mask |= 128;
    }
    append("type="); number(type);
    append(" dir="); number(dir);
    append(" quoted="); number(quoted);
    append(" root="); number(root);
    append(" tool="); number(kind);
    append(" format="); number(mask);
    append(" args="); number(n > end + quoted);
    if (root == 6) {
        W prop[73];
        D k = quoted + 1, at = 0;
        for (; k < end && text[k] != ']'; k++) {
            CHECK(at < 72, 38);
            prop[at++] = text[k];
        }
        prop[at] = 0;
        append(" whole="); number(k + 1 == end);
        append(" property=");
        number(starts(quoted, L"[ClientGUI]") ? 1 : starts(quoted, L"[PowerShell]") ? 2 :
               starts(quoted, L"[COMSPEC]") ? 3 : starts(quoted, L"[INSTALLDIR]") ? 4 :
               starts(quoted, L"[WindowsVolume]") ? 5 : 0);
        append(" assignment="); number(assignment(db, prop));
    }
    append("\n");
    D written;
    CHECK(WriteFile(GetStdHandle(-11), out, pos, &written, 0) && written == pos, 20);
    pos = 0;
}
void start(void) {
    D db, view;
    CHECK(!MsiOpenDatabaseW(L"D:\\Package.msi", 0, &db), 11);
    CHECK(!MsiDatabaseOpenViewW(db, L"SELECT `Type`,`Source`,`Target`,`Action` FROM `CustomAction`", &view), 12);
    CHECK(!MsiViewExecute(view, 0), 13);
    for (D i = 0;; i++) {
        D row, code = MsiViewFetch(view, &row);
        if (code == 259)
            break;
        CHECK(!code && i < 512, 14);
        D type = MsiRecordGetInteger(row, 1);
        if ((type & 63) == 34)
            describe(db, row, type);
        CHECK(!MsiCloseHandle(row), 15);
    }
    CHECK(!MsiCloseHandle(view), 16);
    CHECK(!MsiDatabaseOpenViewW(db, L"SELECT `Cabinet` FROM `Media` WHERE `DiskId`=1", &view), 41);
    D row;
    CHECK(!MsiViewExecute(view, 0) && !MsiViewFetch(view, &row), 42);
    D n = field(row, 1);
    CHECK(n >= 2 && n <= 63 && text[0] == '#', 43);
    append("embedded=");
    for (D i = 1; i < n; i++) {
        W c = text[i];
        CHECK((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') ||
              (c >= 'a' && c <= 'z') || c == '_' || c == '.', 44);
        out[pos++] = c;
    }
    CHECK(!MsiCloseHandle(row) && !MsiCloseHandle(view) && !MsiCloseHandle(db), 45);
    append("\n");
    finish(0);
}
