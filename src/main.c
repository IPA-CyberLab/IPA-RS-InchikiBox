#include "linux.h"
#include "bytes.h"
#include "broker.h"
#include "memory.h"
#include "nt.h"
#include "apis.h"
#include "heap.h"
#include "virtual.h"
#include "nls.h"
#include "files.h"
#include "clipapi.h"
#include "pe.h"
#include "thread.h"
#include "flags.h"
#include "arm.h"
#include "x64.h"
#include "window.h"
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
static int same_option(const char *a, const char *b) {
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}
void boot(long *args) {
    desktop = args[0] == 4 && same_option((char *)args[2], "--desktop");
    int pair = desktop || (args[0] == 4 && same_option((char *)args[2], "--session"));
    if (!pair && args[0] != 2 && args[0] != 3)
        fail("usage: inchiki program.exe [library.dll] | --session a.exe b.exe | --desktop a.exe "
             "b.exe",
             0);
    read_blob(&program, &exe, args[pair ? 3 : 2]);
    if (pair || args[0] == 3)
        read_blob(&dependency, &library, args[pair ? 4 : 3]);
    unsigned slot = isolate(pair ? 2 : 1);
    if (slot)
        exe.bytes = library.bytes;
    if (args[0] == 3)
        load_pe(&dependency, 1);
    load_pe(slot ? &dependency : &program, 0);
    prepare_thread();
    next_startup_call();
    for (;;)
        instruction();
}
static void instruction(void) {
    static unsigned steps;
    if (++steps > 1000000)
        fail("instruction limit", pc);
    fault_pc = pc;
    if (pc == TLS_RETURN && in_callback)
        next_startup_call();
    else if (pc - GATE < ApiCount * 16)
        gateway();
    else if (arm)
        step_arm();
    else
        step_x64();
}
