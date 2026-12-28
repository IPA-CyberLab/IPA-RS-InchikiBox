// Read-only local SCM query. One record per requested short service name.
// No driver, registry, network or elevation is needed.
#include "../services/winsvc.h"
API W **CommandLineToArgvW(const W *, int *);
API W *GetCommandLineW(void);
API H LocalFree(H);
static void print_record(const W *name, const char *what, D value) {
    char line[96], digits[10];
    D used = 0, n = 0, written;
    while (*name)
        line[used++] = (char)*name++;
    while (*what)
        line[used++] = *what++;
    do {
        digits[n++] = '0' + value % 10;
        value /= 10;
    } while (value);
    while (n)
        line[used++] = digits[--n];
    line[used++] = '\n';
    CHECK(WriteFile(GetStdHandle(-11), line, used, &written, 0) && written == used, 83);
}
void start(void) {
    int count;
    W **names = CommandLineToArgvW(GetCommandLineW(), &count);
    CHECK(names && count >= 2 && count <= 17, 80);
    for (int i = 1; i < count; i++) {
        CHECK(*names[i], 81);
        for (D j = 0; names[i][j]; j++) {
            W c = names[i][j];
            CHECK(j < 63 && ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                             (c >= '0' && c <= '9') || c == '-' || c == '.' || c == '_'),
                  81);
        }
    }
    H manager = OpenSCManagerW(0, 0, 1); // SC_MANAGER_CONNECT
    CHECK(manager, 82);
    D unavailable = 0;
    for (int i = 1; i < count; ++i) {
        H svc = OpenServiceW(manager, names[i], 4); // SERVICE_QUERY_STATUS
        if (!svc) {
            print_record(names[i], " open-error ", GetLastError());
            ++unavailable;
            continue;
        }
        Process p;
        D needed;
        if (!QueryServiceStatusEx(svc, 0, &p, sizeof p, &needed)) {
            print_record(names[i], " query-error ", GetLastError());
            ++unavailable;
        } else {
            print_record(names[i], " state ", p.status.state);
            if (p.status.state != 4) // SERVICE_RUNNING
                ++unavailable;
        }
        CHECK(CloseServiceHandle(svc), 84);
    }
    CHECK(CloseServiceHandle(manager), 85);
    CHECK(!LocalFree(names), 86);
    ExitProcess(unavailable);
}
