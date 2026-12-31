// Compare only inside this process. No names, PID or session identifiers
// ever appear in the output, including on the Windows reference runner.
#include "imports.h"
static void sample(D selector, D session, int wide) {
    void *data = 0;
    D bytes = 0;
    int ok = wide ? WTSQuerySessionInformationW(0, selector, 4, &data, &bytes)
                  : WTSQuerySessionInformationA(0, selector, 4, &data, &bytes);
    D status = ok ? 0 : GetLastError();
    append("/");
    number(!!ok);
    append(",");
    number(status);
    append(",");
    number(ok ? bytes : 0);
    append(",");
    number(ok && data && bytes == 4 && *(D *)data == session);
    if (ok)
        WTSFreeMemory(data);
}
void start(void) {
    const unsigned char *peb;
#ifdef _M_ARM64
    __asm__("ldr %0, [x18, #96]" : "=r"(peb));
#else
    __asm__("movq %%gs:0x60, %0" : "=r"(peb));
#endif
    D id = 0, pid = GetCurrentProcessId();
    int ok = ProcessIdToSessionId(pid, &id);
    D status = ok ? 0 : GetLastError();
    number(!!ok);
    append(",");
    number(status);
    append(",");
    number(ok && *(const D *)(peb + 0x2c0) == id);
    sample(-1, id, 0);
    sample(-1, id, 1);
    if (ok) {
        sample(id, id, 0);
        sample(id, id, 1);
    } else
        append("/0,0,0,0/0,0,0,0");
    finish(0);
}
