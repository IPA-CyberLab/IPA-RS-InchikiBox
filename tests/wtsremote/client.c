// Read only the calling process's session. Do not print the actual console
// or process identifiers, station names, or protocol selected by a viewer.
#include "../wtsself/imports.h"
API D WTSGetActiveConsoleSessionId(void);
API int GetSystemMetrics(int);
static void probe(D kind, D stride, int remote) {
    void *data = 0;
    D bytes = 0;
    int ok = stride == 1 ? WTSQuerySessionInformationA(0, -1, kind, &data, &bytes)
                         : WTSQuerySessionInformationW(0, -1, kind, &data, &bytes);
    D code = ok ? 0 : GetLastError();
    int shape = 0;
    if (ok && data) {
        if (kind == 6 && bytes >= stride && bytes % stride == 0) {
            const unsigned char *end = (unsigned char *)data + bytes;
            shape = end[-1] == 0 && (stride == 1 || end[-2] == 0);
        } else if (kind == 8 && bytes == 4)
            shape = *(D *)data <= 9;
        else if (kind == 16 && bytes == 2)
            shape = !!*(W *)data == remote;
        else if (kind == 29 && bytes)
            shape = !!*(unsigned char *)data == remote;
    }
    append("/");
    number(!!ok);
    append(",");
    number(code);
    append(",");
    number(ok && kind != 6 ? bytes : 0);
    append(",");
    number(shape);
    if (ok)
        WTSFreeMemory(data);
}
void start(void) {
    D id;
    CHECK(ProcessIdToSessionId(GetCurrentProcessId(), &id), 1);
    int remote = !!GetSystemMetrics(0x1000);
    D console = WTSGetActiveConsoleSessionId();
    number((id == console) == !remote);
    for (D stride = 1; stride <= 2; ++stride) {
        probe(6, stride, remote);
        probe(8, stride, remote);
        probe(16, stride, remote);
        probe(29, stride, remote);
    }
    finish(0);
}
