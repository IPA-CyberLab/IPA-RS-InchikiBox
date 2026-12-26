// All addresses in the CPU and loader are guest integers.
enum { R = 1, W = 2, X = 4, Page = 4096, Capacity = 2 * 1024 * 1024, StackSize = 65536 };
#define STACK 0x700000000000ul
#define GATE 0x710000000000ul
#define TEB (STACK + 0x20000ul)
#define PEB (TEB + 0x2000ul)
#define STATIC_TLS (TEB + 0x4000ul)
#include "arena.h"
static u8 environment[0x8000];
typedef struct {
    u8 *bytes, modes[Capacity / Page];
    u64 va;
} Module;
static Module exe, library, *current = &exe;
static u8 stack[StackSize];
static u64 pc, fault_pc, reg[32];
static int arm;
static u8 vectors[32][16];
static u64 decode(const u8 *p, unsigned n) {
    u64 x = 0;
    for (unsigned i = 0; i < n; i++)
        x |= (u64)p[i] << (8 * i);
    return x;
}
static void encode(u8 *p, unsigned n, u64 x) {
    for (unsigned i = 0; i < n; i++)
        p[i] = x >> (8 * i);
}
static u8 *access_at(u64 addr, u64 n, int mode) {
    u64 off = addr - STACK;
    if (!(mode & X) && off < StackSize && n <= StackSize - off)
        return stack + off;
    off = addr - TEB;
    if (!(mode & X) && off < sizeof environment && n <= sizeof environment - off)
        return environment + off;
    off = addr - HEAP_BASE;
    if (off < HeapBytes) {
        Block *b = containing(off);
        if (!b || (mode & X) || (b->owned && (mode & W)) || n > b->span - (off - b->offset))
            fail("heap bounds", addr);
        return pool + off;
    }
    off = addr - VIRTUAL_BASE;
    if (off < VirtualBytes) {
        if (!virtual_access(off, n, mode))
            fail("private page permission", addr);
        return private_bytes + off;
    }
    Module *region = &exe;
    if (library.va && addr - library.va < Capacity)
        region = &library;
    off = addr - region->va;
    if (region->va && off < Capacity && n && n <= Capacity - off) {
        for (u64 i = off / Page; i <= (off + n - 1) / Page; i++)
            if ((region->modes[i] & mode) != mode)
                fail("page permission", addr);
        return region->bytes + off;
    }
    fail("guest address", addr);
}
static u64 load(u64 a, unsigned n) {
    return decode(access_at(a, n, R), n);
}
static void save(u64 a, unsigned n, u64 v) {
    encode(access_at(a, n, W), n, v);
}
static u64 sext(u64 x, unsigned bits) {
    u64 sign = 1ul << (bits - 1);
    return ((x & (2 * sign - 1)) ^ sign) - sign;
}
