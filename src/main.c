#include "linux.h"
#include "broker.h"
#include "memory.h"
#include "nt.h"
#include "files.h"
#include "pe.h"
#include "flags.h"
#include "arm.h"
#include "x64.h"
#include "win32.h"

static _Noreturn void fail(const char *s, u64 x) {
    say("inchiki: ");
    say(s);
    say(" ");
    hex(x);
    if (fault_pc) {
        say(arm ? " ARM64 pc=" : " AMD64 pc=");
        hex(fault_pc);
    }
    say("\n");
    quit(255);
}
void *memset(void *p, int c, u64 n) {
    for (u64 i = 0; i < n; i++)
        ((u8 *)p)[i] = c;
    return p;
}
void *memcpy(void *p, const void *q, u64 n) {
    for (u64 i = 0; i < n; i++)
        ((u8 *)p)[i] = ((const u8 *)q)[i];
    return p;
}
// Reserve private, non-executable pages before the seccomp barrier. Only
// touched pages need backing. No mapped file can change underneath the loader.
static u8 *reserve(u64 n) {
    long p = sys(Map, 0, n, 3, 0x22, -1);
    if (p <= 0)
        fail("anonymous mapping", -p);
    return (u8 *)p;
}
static void read_blob(Blob *blob, Module *module, long path) {
    long fd = call(OpenAt, -100, path, 0x800); // O_NONBLOCK until regular file checked
    if (fd < 3)
        fail("open PE", -fd);
    u8 stat[256];
    if (call(StatFd, fd, stat, 0) || (stat[Audit == 0xc000003e ? 25 : 17] & 0xf0) != 0x80)
        fail("need regular PE file", fd);
    u64 length = decode(stat + 48, 8);
    if (length > Capacity)
        fail("PE too large", length);
    blob->data = reserve(length + 1);
    module->bytes = reserve(Capacity);
    while (blob->used < length + 1) {
        long n = transfer(Read, fd, blob->data + blob->used, length + 1 - blob->used);
        if (n < 0)
            fail("read PE", -n);
        if (!n)
            break;
        blob->used += n;
    }
    call(Close, fd, 0, 0);
    if (blob->used != length)
        fail("PE changed size while reading", blob->used);
}
void boot(long *args) {
    if (args[0] != 2 && args[0] != 3)
        fail("usage: inchiki program.exe [library.dll]", 0);
    read_blob(&program, &exe, args[2]);
    if (args[0] == 3)
        read_blob(&dependency, &library, args[3]);
    isolate();
    if (args[0] == 3)
        load_pe(&dependency, 1);
    load_pe(&program, 0);
    for (unsigned steps = 0; steps < 1000000; steps++) {
        fault_pc = pc;
        if (pc - GATE < ApiCount * 16)
            gateway();
        else if (arm)
            step_arm();
        else
            step_x64();
    }
    fail("instruction limit", pc);
}
