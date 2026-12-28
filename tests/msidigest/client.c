// Only open the read-only MSI database. Bind the catalog key as data.
// Neither the installer sequence nor a loader sees the stream contents.
#include "../cng/api.h"
API D MsiRecordReadStream(D, D, B *, D *);
static B data[4096];
static W name[64], path[1024];
// One unquoted key and an optional absolute Windows path. The latter
// is supplied by the reference runner and may be quoted as one argument.
static const W *arguments(void) {
    const W *cmd = GetCommandLineW();
    int quoted = 0;
    while (*cmd) {
        if (*cmd == '"')
            quoted = !quoted;
        if (*cmd == ' ' && !quoted)
            break;
        cmd++;
    }
    while (*cmd == ' ')
        ++cmd;
    D n = 0;
    while (*cmd && *cmd != ' ') {
        CHECK(n < 63 && ((*cmd >= '0' && *cmd <= '9') || (*cmd >= 'A' && *cmd <= 'Z') ||
                         (*cmd >= 'a' && *cmd <= 'z') || *cmd == '_' || *cmd == '.'),
              10);
        name[n++] = *cmd++;
    }
    CHECK(n, 10);
    while (*cmd == ' ')
        ++cmd;
    if (!*cmd)
        return L"D:\\Package.msi";
    quoted = *cmd == '"';
    cmd += quoted;
    n = 0;
    while (*cmd && *cmd != '"') {
        CHECK(n < 1023 && (quoted || *cmd != ' '), 11);
        path[n++] = *cmd++;
    }
    CHECK(n > 3 && path[1] == ':' && path[2] == '\\' && (quoted ? *cmd == '"' && !cmd[1] : !*cmd),
          11);
    return path;
}
void start(void) {
    D db, view, row, end;
    const W *file = arguments();
    CHECK(!MsiOpenDatabaseW(file, 0, &db), 12);
    CHECK(!MsiDatabaseOpenViewW(db, L"SELECT `Data` FROM `Binary` WHERE `Name` = ?", &view), 13);
    D param = MsiCreateRecord(1);
    CHECK(param && !MsiRecordSetStringW(param, 1, name), 14);
    CHECK(!MsiViewExecute(view, param), 15);
    D status = MsiViewFetch(view, &row);
    CHECK(!status || status == 259, 16);
    CHECK(status || MsiViewFetch(view, &end) == 259, 17);
    CHECK(!MsiCloseHandle(param) && !MsiCloseHandle(view), 18);
    if (status) {
        CHECK(!MsiCloseHandle(db), 19);
        ExitProcess(20);
    }
    D length = 0;
    CHECK(!MsiRecordReadStream(row, 1, 0, &length) && length <= 16u * 1024 * 1024, 21);
    Q hash;
    CHECK(!BCryptCreateHash(SHA256_HANDLE, &hash, 0, 0, 0, 0, 0), 22);
    D total = 0;
    for (;;) {
        D n = sizeof(data);
        CHECK(!MsiRecordReadStream(row, 1, data, &n), 23);
        CHECK(n <= sizeof(data) && n <= length - total, 24);
        if (!n)
            break;
        CHECK(!BCryptHashData(hash, data, n, 0), 25);
        total += n;
    }
    CHECK(total == length, 26);
    B digest[32];
    CHECK(!BCryptFinishHash(hash, digest, sizeof(digest), 0), 27);
    CHECK(!BCryptDestroyHash(hash) && !MsiCloseHandle(row) && !MsiCloseHandle(db), 28);
    number(total);
    append(" ");
    digest_text(digest);
    finish(0);
}
