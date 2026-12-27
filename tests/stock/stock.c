// This stock is local to the process that loaded the DLL.
typedef unsigned U;
typedef void *H;
static U available = 100, attachments;
static H module;

int DllMain(H base, U reason, H reserved) {
    if (reason == 1) {
        if (attachments || !base || !reserved)
            return 0;
        module = base;
        attachments++;
    }
    return 1;
}

__declspec(dllexport) H Warehouse(U *machine, U *visits) {
#ifdef _M_ARM64
    *machine = 0xaa64;
#elif defined(_M_X64)
    *machine = 0x8664;
#else
#error Unsupported machine
#endif
    *visits = attachments;
    return module;
}

__declspec(dllexport) U Adjust(int delta) {
    available += delta;
    return available;
}
