// Look through the mapped headers from inside the guest. The security
// directory points at a file offset chosen to coincide with part of this
// uninitialised array if someone incorrectly interprets it as an RVA.
typedef unsigned char Byte;
typedef unsigned long long Address;
__declspec(dllimport) Byte *GetModuleHandleW(const unsigned short *);
__declspec(dllimport) __declspec(noreturn) void ExitProcess(unsigned);
static volatile Byte zeros[OFFSET + 256];

static unsigned value(const Byte *p) {
    return (unsigned)p[0] | (unsigned)p[1] << 8 | (unsigned)p[2] << 16 | (unsigned)p[3] << 24;
}
void start(void) {
    Byte *image = GetModuleHandleW(0);
    if (!image)
        ExitProcess(1);
    const Byte *info = image + value(image + 60) + 24 + 112 + 8 * 4;
    unsigned offset = value(info), bytes = value(info + 4);
    if (offset != OFFSET || bytes != TABLE)
        ExitProcess(2);
    Address index = (Address)image + offset - (Address)zeros;
    if (index > sizeof zeros - TABLE)
        ExitProcess(3);
    for (unsigned i = 0; i < TABLE; i++)
        if (zeros[index + i])
            ExitProcess(4);
    zeros[index] = 0x55;
    ExitProcess(zeros[index] != 0x55 ? 5 : 0);
}
