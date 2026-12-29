#include "../src/linux.h"
static _Noreturn void fail(const char *s, u64 x) {
    (void)s;
    (void)x;
    quit(254);
}
#include "../src/bytes.h"
#include "../src/memory.h"
#include "../src/nt.h"
#include "../src/flags.h"
#include "../src/arm.h"
#include "../src/x64.h"
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            quit(__LINE__);                                                                        \
    } while (0)
static unsigned sampled[2];
static u64 uptime_sample(void) {
    ++sampled[0];
    return 0xaabbccdd00000000ul | sampled[0];
}
static u64 utc_sample(int local) {
    CHECK(!local);
    ++sampled[1];
    return 0x0123456789abcdeful;
}
static void clock_view(void) {
    const u64 base = SHARED_USER + 8;
    read_guest_ticks = uptime_sample;
    read_guest_time = utc_sample;
    CHECK(!resolve_address(base, 4, R, OptionalRead));
    for (arm = 0; arm <= 1; ++arm) {
        initialize_shared_user();
        sampled[0] = sampled[1] = 0;
        CHECK(!resolve_address(base - 1, 2, R, OptionalRead));
        CHECK(!resolve_address(base, 0, R, OptionalRead));
        CHECK(!resolve_address(base, ~0ul, R, OptionalRead));
        CHECK(!resolve_address(base + 23, 2, R, OptionalRead));
        handler_count = 1;
        for (unsigned mode = W; mode <= (X | R); ++mode) {
            pending_trap = 0;
            CHECK(!cpu_access(base, 8, mode) && pending_trap == GuestAccess);
        }
        pending_trap = handler_count = 0;
        CHECK(!sampled[0] && !sampled[1]);
        CHECK(load(base, 8) == 0xaabbccdd00000001ul);
        CHECK(load(base + 4, 8) == 0xaabbccddaabbccddul);
        CHECK(sampled[0] == 2 && !sampled[1]);
        CHECK(load(base + 8, 8) == 0x89abcdefaabbccddul);
        CHECK(load(base + 16, 8) == 0x0123456701234567ul);
        CHECK(sampled[0] == 3 && sampled[1] == 2);
    }
    read_guest_ticks = 0;
    read_guest_time = 0;
    arm = shared_user = 0;
}
static void feature_view(void) {
    const u64 base = SHARED_USER + FeatureOffset;
    CHECK(!resolve_address(base, 1, R, OptionalRead));
    for (arm = 0; arm <= 1; ++arm) {
        initialize_shared_user();
        CHECK(load(base + 34, 1) == (unsigned)arm);
        CHECK(load(base + PfSse2, 1) == (unsigned)!arm);
        CHECK(resolve_address(base, FeatureCount, R, OptionalRead) == user_features);
        CHECK(!resolve_address(base, 0, R, OptionalRead));
        CHECK(!resolve_address(base - 1, 2, R, OptionalRead));
        CHECK(!resolve_address(base + 63, 2, R, OptionalRead));
        CHECK(!resolve_address(base + 64, 1, R, OptionalRead));
        CHECK(!resolve_address(base + 31, ~0ul, R, OptionalRead));
        handler_count = 1;
        for (unsigned mode = W; mode <= (X | R); ++mode) {
            pending_trap = 0;
            CHECK(!cpu_access(base + 34, 1, mode) && pending_trap == GuestAccess);
            CHECK(access_parameters[0] == (mode & X ? 8 : 1) && access_parameters[1] == base + 34);
        }
        pending_trap = handler_count = 0;
        CHECK(load(base + 34, 1) == (unsigned)arm);
    }
    arm = shared_user = 0;
}
static void wide_stacks(void) {
    static u8 pool[2 << 20], local[3 * STRIDE];
    StackRegion a, b, c;
    stack_pool = pool;
    stack_pool_size = sizeof pool;
    extra_stack = local;
    default_stack_reserve = 1 << 20;
    default_stack_commit = Page;
    CHECK(!plan_stack(~0ul, StackReserveFlag, &a) && !plan_stack(~0ul, 0, &b));
    CHECK(plan_stack(1 << 20, StackReserveFlag, &a));
    CHECK(a.offset == 0 && a.commit == Page && a.reserve == 1 << 20);
    assign_stack(1, a);
    running = 1;
    thread_count = 2;
    thread_memory = 3;
    CHECK(plan_stack(65537, 0, &b));
    CHECK(b.offset == 1 << 20 && b.commit == 65536 + Page && b.reserve == 1 << 20);
    assign_stack(2, b);
    thread_count = 3;
    thread_memory = 7;
    CHECK(!plan_stack(65537, 0, &c));
    CHECK(plan_stack(32 << 20, StackReserveFlag, &c));
    CHECK(c.capacity == StackSize && c.commit == Page && c.reserve == 32 << 20);
    assign_stack(3, c);
    thread_count = 4;
    thread_memory |= 8;
    running = 3;
    for (unsigned i = 1; i < StackSize / Page; i++)
        CHECK(cpu_access(stack_floor(3) - 1, 1, R));
    CHECK(stack_bytes(3) == StackSize && !wide_stack_address(stack_floor(3) - 1, 1, R, 1));
    CHECK(!wide_stack_address(stack_floor(3) - 1, 1, W, 1) && stack_bytes(3) == StackSize);
    thread_memory &= ~8u;
    thread_count = 3;
    running = 1;
    u64 floor = stack_floor(1);
    CHECK(!wide_stack_address(floor, 8, X, 1));
    CHECK(!wide_stack_address(floor - 1, 1, W, OptionalRead));
    CHECK(!wide_stack_address(floor - 1, 1, R, 0));
    CHECK(!wide_stack_address(floor - Page - 1, 1, R, 1));
    CHECK(!wide_stack_address(stack_top(1) - 1, 2, W, 1));
    CHECK(!wide_stack_address(stack_floor(2) - 1, 1, R, 1));
    CHECK(stack_floor(1) == floor && stack_bytes(2) == b.commit);
    CHECK(cpu_access(floor - 2, 4, W) == pool + a.reserve - Page - 2);
    CHECK(stack_floor(1) == floor - Page && load(TEB + 16, 8) == floor - Page);
    save(floor - 1, 1, 99);
    save(floor, 1, 88);
    thread_memory &= ~2u;
    CHECK(!wide_stack_address(floor, 1, R, 1) && plan_stack(1 << 20, StackReserveFlag, &c));
    CHECK(c.offset == 0 && c.commit == Page);
    assign_stack(3, c);
    running = 3;
    thread_memory |= 8;
    thread_count++;
    CHECK(stack_floor(3) != floor && !load(stack_floor(3), 1));
    CHECK(!*cpu_access(stack_floor(3) - 1, 1, R));
    CHECK(!wide_stack_address(floor, 1, R, 1));
    thread_count = thread_memory = 1;
    running = 0;
    memset(stack_regions, 0, sizeof stack_regions);
    stack_pool = extra_stack = 0;
    stack_pool_size = 0;
}
static void prefetch_hints(void) {
    // Independent Arm assembly cases with both offsets at their limits.
    // The register operands intentionally point outside guest mappings.
    static const u32 words[] = {0xf9800021, 0xf9bfff65, 0xf8a27bf4, 0xf8a2c8ab, 0xf8a15841,
                                0xf8a1f8b2, 0xf890002c, 0xf88ff3e0, 0xd8002001, 0xd8fff010};
    arm = 1;
    u64 original[32];
    for (unsigned i = 0; i < 32; ++i)
        original[i] = reg[i] = ~0ul - i * 16;
    reservation = STACK;
    exclusive_bytes = 8;
    for (unsigned i = 0; i < sizeof words / sizeof words[0]; ++i)
        for (unsigned op = 0; op < 24; ++op) {
            if ((op & 6) == 6)
                continue;
            pc = fault_pc = exe.va;
            u32 before = arm_nzcv();
            encode(exe.bytes, 4, (words[i] & ~31u) | op);
            step_arm();
            CHECK(!pending_trap && pc == exe.va + 4 && arm_nzcv() == before);
            CHECK(exclusive_bytes == 8 && reservation == STACK);
            for (unsigned j = 0; j < 32; ++j)
                CHECK(reg[j] == original[j]);
        }
    memset(reg, 0, sizeof reg);
    exclusive_bytes = arm = 0;
    reservation = 0;
}
static void privilege_reads(void) {
    arm = 1;
    for (unsigned i = 0; i < 32; ++i) {
        pc = fault_pc = exe.va;
        reg[i] = 0xa5;
        u32 before = arm_nzcv();
        encode(exe.bytes, 4, 0xd5384240 | i);
        step_arm();
        CHECK(!pending_trap && reg[i] == (i == 31 ? 0xa5 : 0) && pc == exe.va + 4);
        CHECK(arm_nzcv() == before);
        reg[i] = 0;
    }
    arm = 0;
    u32 saved = x64_status();
    for (unsigned id = 0; id < 16; ++id) {
        for (unsigned size = 0; size < 3; ++size) {
            unsigned at = 0;
            pc = fault_pc = exe.va;
            if (size == 0)
                exe.bytes[at++] = 0x66;
            if (id >= 8 || size == 2)
                exe.bytes[at++] = (size == 2 ? 0x48 : 0x40) | (id >> 3);
            exe.bytes[at++] = 0x8c;
            exe.bytes[at++] = 0xc8 | (id & 7);
            reg[id] = ~0ul;
            step_x64();
            CHECK(!pending_trap && pc == exe.va + at && x64_status() == saved);
            CHECK(reg[id] == (size == 0 ? 0xffffffffffff0033ul : 0x33));
        }
        reg[id] = 0;
    }
    pc = fault_pc = exe.va;
    encode(exe.bytes, 3, 0x088c48); // REX.W MOV [RAX], CS writes only m16.
    reg[0] = STACK + 1;
    save(STACK, 8, ~0ul);
    step_x64();
    CHECK(!pending_trap && load(STACK, 8) == 0xffffffffff0033fful);
    handler_count = 1;
    pc = fault_pc = exe.va;
    reg[0] = STACK + StackSize - 1;
    save(reg[0], 1, 0x42);
    step_x64();
    CHECK(pending_trap == GuestAccess && access_parameters[0] == 1 &&
          access_parameters[1] == reg[0]);
    CHECK(load(reg[0], 1) == 0x42 && x64_status() == saved);
    pending_trap = handler_count = 0;
    reg[0] = 0;
    save(STACK, 8, 0);
}
#if defined(__x86_64__)
// Differential test on the local Linux CPU, using only the test's own
// arithmetic operands. Never execute bytes from an image or guest memory.
static void host_double(unsigned w, int right, u64 d, u64 s, unsigned count) {
    unsigned n = count & (w == 8 ? 63 : 31);
    if (n > w * 8)
        return; // architecturally undefined
    u64 expected = d;
    int c, o, p, z, sign;
#define SHIFT(op, size)                                                                            \
    __asm__ volatile(op " %%cl, %" size "[source], %" size "[dest]"                                \
                     : [dest] "+r"(expected), "=@ccc"(c), "=@cco"(o), "=@ccp"(p), "=@ccz"(z),      \
                       "=@ccs"(sign)                                                               \
                     : "c"(count), [source] "r"(s))
    if (w == 2) {
        if (right)
            SHIFT("shrdw", "w");
        else
            SHIFT("shldw", "w");
    } else if (w == 4) {
        if (right)
            SHIFT("shrdl", "k");
        else
            SHIFT("shldl", "k");
    } else {
        if (right)
            SHIFT("shrdq", "q");
        else
            SHIFT("shldq", "q");
    }
#undef SHIFT
    u64 result = x64_double_shift(right, d & mask(w), s & mask(w), w, count);
    CHECK(expected == (result | (w == 2 ? d & ~65535ul : 0)));
    if (n)
        CHECK(carry == c && negative == sign && parity == p && zero == z &&
              (n != 1 || overflow == o));
}
#endif
static void double_shifts(void) {
    const u64 original = 0xb5623f10768fc014ul;
    const u64 source = 0x4761883aba482f93ul;
    u32 saved = x64_status();
    for (unsigned w = 2; w <= 8; w *= 2) {
        for (unsigned op = 0; op < 4; op++) {
            for (unsigned count = 0; count < 256; count++) {
                int right = op & 2, cl = op & 1;
                unsigned at = 0;
                if (w == 2)
                    exe.bytes[at++] = 0x66;
                exe.bytes[at++] = w == 8 ? 0x4d : 0x45;
                exe.bytes[at++] = 0x0f;
                exe.bytes[at++] = (right ? 0xac : 0xa4) + cl;
                exe.bytes[at++] = 0xd1; // R9, R10
                if (!cl)
                    exe.bytes[at++] = count;
                pc = fault_pc = exe.va;
#if defined(__x86_64__)
                if (!cl) {
                    host_double(w, right, original, source, count);
                    host_double(w, right, source, ~original, count);
                    host_double(w, right, 0, 0, count);
                    host_double(w, right, ~0ul, ~0ul, count);
                }
#endif
                reg[1] = 0x812300 + count;
                reg[9] = original;
                reg[10] = source;
                set_x64_status(0x8d5);
                u32 flags = x64_status();
                // Independent bit-at-a-time rotation of a pair of words.
                u64 lo = original & mask(w), hi = source & mask(w);
                unsigned last = 0, n = count & (w == 8 ? 63 : 31);
                for (unsigned i = 0; i < n; i++) {
                    u64 a = lo, b = hi;
                    last = (right ? a : a >> (w * 8 - 1)) & 1;
                    if (right) {
                        lo = (a >> 1) | ((b & 1) << (w * 8 - 1));
                        hi = (b >> 1) | ((a & 1) << (w * 8 - 1));
                    } else {
                        lo = ((a << 1) | (b >> (w * 8 - 1))) & mask(w);
                        hi = ((b << 1) | (a >> (w * 8 - 1))) & mask(w);
                    }
                }
                step_x64();
                CHECK(!pending_trap && pc == exe.va + at && reg[10] == source);
                CHECK(reg[9] == (lo | (w == 2 ? original & ~65535ul : 0)));
                if (!n)
                    CHECK(x64_status() == flags);
                else if (n <= w * 8) {
                    CHECK(carry == (int)last && zero == !lo &&
                          negative == (int)(lo >> (w * 8 - 1)));
                    CHECK(parity == !__builtin_parity((u8)lo));
                    if (n == 1)
                        CHECK(overflow == (int)(((original ^ lo) >> (w * 8 - 1)) & 1));
                }
            }
        }
    }
    // Alias CL with the destination and the source. REX.W overrides 66.
    u8 alias[] = {0x66, 0x48, 0x0f, 0xad, 0xc9};
    memcpy(exe.bytes, alias, sizeof alias);
    pc = fault_pc = exe.va;
    reg[1] = 1;
    step_x64();
    CHECK(reg[1] == 1ul << 63 && carry && negative && overflow && parity && !zero);
    // The RIP-relative base includes the imm8. Only the second page
    // can be written, and an access fault cannot change flags or data.
    u8 rip[] = {0x0f, 0xa4, 0x15, 0, 0, 0, 0, 4};
    encode(rip + 3, 4, Page - sizeof rip);
    memcpy(exe.bytes, rip, sizeof rip);
    exe.modes[1] = R;
    encode(exe.bytes + Page, 4, 0xd2345678);
    pc = fault_pc = exe.va;
    reg[2] = 0x90000000;
    u32 before = x64_status();
    handler_count = 1;
    step_x64();
    CHECK(pending_trap == GuestAccess && x64_status() == before);
    CHECK(decode(exe.bytes + Page, 4) == 0xd2345678);
    handler_count = pending_trap = 0;
    exe.modes[1] = R | W;
    pc = fault_pc = exe.va;
    step_x64();
    CHECK(!pending_trap && pc == exe.va + sizeof rip && carry);
    CHECK(decode(exe.bytes + Page, 4) == 0x23456789);
    exe.modes[1] = 0;
    set_x64_status(saved);
    reg[1] = reg[2] = reg[9] = reg[10] = 0;
}
static void shuffle_words(void) {
    u32 before = x64_status();
    for (unsigned high = 0; high <= 1; high++) {
        for (unsigned order = 0; order < 256; order++) {
            for (unsigned form = 0; form < 3; form++) {
                pc = fault_pc = exe.va;
                unsigned at = 0;
                exe.bytes[at++] = high ? 0xf3 : 0xf2;
                if (form == 1)
                    exe.bytes[at++] = 0x45; // REX.R+B, same source and destination
                exe.bytes[at++] = 0x0f;
                exe.bytes[at++] = 0x70;
                exe.bytes[at++] = form == 0 ? 0xca : form == 1 ? 0xc9 : 0x15;
                if (form == 2) {
                    encode(exe.bytes + at, 4, 7); // RIP includes the trailing imm8
                    at += 4;
                }
                exe.bytes[at++] = order;
                u8 *src = form == 0 ? vectors[2] : form == 1 ? vectors[9] : exe.bytes + 16;
                u8 *dest = vectors[form == 0 ? 1 : form == 1 ? 9 : 2];
                memset(dest, 0xfe, 16);
                for (unsigned i = 0; i < 8; i++)
                    encode(src + i * 2, 2, 0x1001 * (i + 1));
                step_x64();
                CHECK(!pending_trap && pc == exe.va + at && x64_status() == before);
                for (unsigned i = 0; i < 8; i++) {
                    unsigned lane = i;
                    if (i / 4 == high)
                        lane = high * 4 + ((order >> ((i % 4) * 2)) & 3);
                    CHECK(decode(dest + i * 2, 2) == 0x1001 * (lane + 1));
                    if (src != dest)
                        CHECK(decode(src + i * 2, 2) == 0x1001 * (i + 1));
                }
            }
        }
    }
    pc = fault_pc = exe.va;
    encode(exe.bytes, 5, 0x1b08700ff2ul); // PSHUFLW $27,(%rax),%xmm1
    handler_count = 1;
    reg[0] = 0;
    encode(vectors[1], 8, 0xabcdef);
    step_x64();
    CHECK(pending_trap == GuestAccess && !access_parameters[0] && !access_parameters[1]);
    CHECK(decode(vectors[1], 8) == 0xabcdef && x64_status() == before);
    pending_trap = handler_count = 0;
    memset(vectors, 0, sizeof vectors);
}
static void near_returns(void) {
    u32 saved = x64_status();
    for (unsigned extra = 0; extra <= 0xffff; ++extra) {
        pc = fault_pc = exe.va;
        encode(exe.bytes, 3, 0xc2 | (extra << 8));
        reg[4] = STACK;
        save(STACK, 8, 0x140001023ull);
        step_x64();
        CHECK(!pending_trap && pc == 0x140001023ull && reg[4] == STACK + 8 + extra);
        CHECK(x64_status() == saved && load(STACK, 8) == pc);
    }
    encode(exe.bytes, 2, 0xc3f3);
    pc = fault_pc = exe.va;
    reg[4] = STACK;
    step_x64();
    CHECK(!pending_trap && pc == 0x140001023ull && reg[4] == STACK + 8);
    handler_count = 1;
    encode(exe.bytes, 3, 0x10c2);
    pc = fault_pc = exe.va;
    reg[4] = 0;
    step_x64();
    CHECK(pending_trap == GuestAccess && !access_parameters[0] && !access_parameters[1]);
    CHECK(!reg[4] && x64_status() == saved);
    pending_trap = handler_count = 0;
    save(STACK, 8, 0);
}
static void fetch_policy(void) {
    static u8 first[Page * 2], second[Page];
    const u64 base = 0x210000;
    Module *m = &libraries[0];
    CHECK(!library_count && !m->va);
    library_count = handler_count = 1;
    m->va = base;
    m->extent = Page * 2;
    m->bytes = first;
    m->modes[0] = X;
    u64 saved_pc = pc, a = reg[0], c = reg[1], d = reg[2];
    // A decoder may share the current execute check across prefix, opcode,
    // ModRM, SIB and displacement, but may never cache the next instruction.
    reg[1] = 7;
    reg[2] = 11;
    encode(first, 8, 0x123456788a848d48ULL); // lea rax,[rdx + rcx*4 + disp32]
    pc = base;
    step_x64();
    CHECK(!pending_trap && pc == base + 8 && reg[0] == 0x12345678 + 39);
    first[4] = 0;
    pc = base;
    step_x64();
    CHECK(!pending_trap && pc == base + 8 && reg[0] == 0x12345600 + 39);
    m->modes[0] = R;
    pc = base;
    step_x64();
    CHECK(pending_trap == GuestAccess && access_parameters[0] == 8 &&
          access_parameters[1] == base && pc == base && reg[0] == 0x12345600 + 39);
    pending_trap = 0;
    m->modes[0] = X;
    first[Page - 1] = 0x90;
    pc = base + Page - 1;
    step_x64();
    CHECK(!pending_trap && pc == base + Page);
    encode(first + Page - 4, 5, 0x87654321b8ULL); // mov eax,imm32
    pc = base + Page - 4;
    step_x64();
    CHECK(pending_trap == GuestAccess && access_parameters[0] == 8 &&
          access_parameters[1] == base + Page && reg[0] == 0x12345600 + 39);
    pending_trap = 0;
    m->modes[1] = X;
    pc = base + Page - 4;
    step_x64();
    CHECK(!pending_trap && pc == base + Page + 1 && reg[0] == 0x87654321);
    m->modes[1] = 0;
    first[0] = 0x11;
    CHECK(cpu_access(base, 1, X) == first && cpu_access(base, 1, X)[0] == 0x11);
    first[0] = 0x22;
    CHECK(cpu_access(base, 1, X)[0] == 0x22);
    CHECK(!cpu_access(base, 1, R) && pending_trap == GuestAccess && access_parameters[0] == 0);
    pending_trap = 0;
    m->modes[0] = R;
    CHECK(!cpu_access(base, 1, X) && pending_trap == GuestAccess && access_parameters[0] == 8);
    pending_trap = 0;
    m->modes[0] = R | X;
    CHECK(cpu_access(base + Page - 1, 1, X) == first + Page - 1);
    CHECK(!cpu_access(base + Page - 1, 2, X) && pending_trap == GuestAccess &&
          access_parameters[0] == 8 && access_parameters[1] == base + Page);
    pending_trap = 0;
    m->modes[1] = R | X;
    CHECK(cpu_access(base + Page - 1, 2, X) == first + Page - 1);
    m->va = 0;
    CHECK(!cpu_access(base, 1, X) && pending_trap == GuestAccess);
    pending_trap = 0;
    m->va = base;
    m->bytes = second;
    m->extent = Page;
    m->retained = Page;
    CHECK(cpu_access(base, 4, X) == second);
    encode(second, 5, 0xabcdeffeb8ULL);
    pc = base;
    step_x64();
    CHECK(!pending_trap && pc == base + 5 && reg[0] == 0xabcdeffe);
    pc = saved_pc;
    reg[0] = a;
    reg[1] = c;
    reg[2] = d;
    CHECK(!cpu_access(base + Page, 1, X) && pending_trap == GuestAccess);
    pending_trap = 0;
    library_count = 0;
    CHECK(!cpu_access(base, 1, X) && pending_trap == GuestAccess);
    *m = (Module){0};
    pending_trap = handler_count = 0;
}
void boot(void) {
    static u8 bytes[2 * Page];
    exe.bytes = bytes;
    exe.va = 0x10000;
    exe.modes[0] = R | X;
    arm = 1;
    pc = exe.va;
    encode(exe.bytes, 4, 0xd43e0060);
    step_arm();
    CHECK(pending_trap == GuestFailFast && pc == exe.va + 4);
    pending_trap = 0;
    arm = 0;
    fetch_policy();
    clock_view();
    feature_view();
    wide_stacks();
    prefetch_hints();
    privilege_reads();
    shuffle_words();
    double_shifts();
    near_returns();
    pc = exe.va;
    encode(exe.bytes, 2, 0x29cd);
    step_x64();
    CHECK(pending_trap == GuestFailFast && pc == exe.va + 2);
    pending_trap = 0;
    arm = 1;
    pc = exe.va;
    reg[9] = STACK;
    reg[0] = STACK + 16;
    reg[8] = 2;
    save(STACK + 2, 2, 0x8a9e);
    encode(exe.bytes, 4, 0x7868692a);     // ldrh w10,[x9,x8]
    encode(exe.bytes + 4, 4, 0x7828680a); // strh w10,[x0,x8]
    step_arm();
    step_arm();
    CHECK(reg[10] == 0x8a9e && load(STACK + 18, 2) == 0x8a9e);
    pc = exe.va;
    reg[8] = 0xffffffff;
    reg[9] = STACK + 4;
    encode(exe.bytes, 4, 0x7868d92a); // ldrh w10,[x9,w8,sxtw #1]
    step_arm();
    CHECK(reg[10] == 0x8a9e);
    pc = exe.va;
    reg[20] = 0x1234abcd;
    encode(exe.bytes, 4, 0x92400e88); // and x8,x20,#15
    step_arm();
    CHECK(reg[8] == 13);
    pc = exe.va;
    reg[0] = ~0ul;
    encode(exe.bytes, 4, 0x92009c01); // and x1,x0,#0x00ff00ff00ff00ff
    step_arm();
    CHECK(reg[1] == 0x00ff00ff00ff00fful);
    pc = exe.va;
    encode(exe.bytes, 4, 0xf2410001); // ands x1,x0,#0x8000000000000000
    step_arm();
    CHECK(reg[1] == (1ul << 63) && negative && !zero && !carry && !overflow);
    for (unsigned nz = 0; nz < 2; nz++)
        for (unsigned value = 0; value < 2; value++) {
            pc = fault_pc = exe.va;
            reg[0] = value;
            encode(exe.bytes, 4, 0x34000040 | (nz << 24)); // cb[z/nz] w0, +8
            step_arm();
            CHECK(pc == exe.va + (nz == value ? 8 : 4));
        }
    pc = exe.va;
    reg[8] = 3;
    reg[22] = 0;
    encode(exe.bytes, 4, 0x0b160116); // add w22,w8,w22
    step_arm();
    CHECK(reg[22] == 3);
    pc = exe.va;
    reg[31] = STACK + StackSize;
    reg[30] = 0x12345678;
    encode(exe.bytes, 4, 0xf81f0ffe); // str x30,[sp,#-16]!
    step_arm();
    CHECK(reg[31] == STACK + StackSize - 16 && load(reg[31], 8) == reg[30]);
    pc = exe.va;
    reg[30] = 0;
    encode(exe.bytes, 4, 0xf84107fe); // ldr x30,[sp],#16
    step_arm();
    CHECK(reg[31] == STACK + StackSize && reg[30] == 0x12345678);
    reg[31] -= 16;
    pc = exe.va;
    reg[8] = 0xdeadbeefUL;
    encode(exe.bytes, 4, 0x290123ff); // stp wzr,w8,[sp,#8]
    step_arm();
    CHECK(load(reg[31] + 8, 8) == 0xdeadbeef00000000ul);
    pc = exe.va;
    encode(exe.bytes, 4, 0x294127e8); // ldp w8,w9,[sp,#8]
    step_arm();
    CHECK(!reg[8] && reg[9] == 0xdeadbeef);
    CHECK(arithmetic(0, 1, 4, 1, 1) == 0xffffffff && !carry && negative);
    CHECK(arithmetic(0x7fffffff, 1, 4, 0, 1) == 0x80000000 && overflow);
    pc = exe.va;
    reg[8] = reg[9] = 0x672c65e5;
    zero = 1;
    encode(exe.bytes, 4, 0x7a480120); // ccmp w9,w8,#0,eq
    step_arm();
    CHECK(zero && carry);
    zero = 0;
    pc = exe.va;
    step_arm();
    CHECK(!zero && !negative && !overflow && !carry);
    pc = exe.va;
    reg[0] = ~0ul;
    encode(exe.bytes, 4, 0x12003c08);
    step_arm();
    CHECK(reg[8] == 65535);
    pc = exe.va;
    reg[31] = STACK;
    save(STACK + 48, 8, 0x123456789abcdef0ul);
    encode(exe.bytes, 4, 0xfd401be0);
    encode(exe.bytes + 4, 4, 0x9e660008);
    step_arm();
    step_arm();
    CHECK(reg[8] == 0x123456789abcdef0ul);
    pc = exe.va;
    reg[9] = TEB + 0x3000;
    reg[8] = 3;
    save(reg[9] + 24, 8, 0x9876);
    encode(exe.bytes, 4, 0xf8687928); // ldr x8,[x9,x8,lsl #3]
    step_arm();
    CHECK(reg[8] == 0x9876);
    pc = exe.va;
    reg[31] = STACK + 64;
    reg[30] = 1;
    reg[21] = 2;
    encode(exe.bytes, 4, 0xa9be57fe);
    step_arm();
    CHECK(reg[31] == STACK + 32 && load(STACK + 32, 8) == 1 && load(STACK + 40, 8) == 2);
    pc = exe.va;
    reg[0] = 0x10000;
    encode(exe.bytes, 4, 0x72003c1f);
    step_arm();
    CHECK(zero && !carry && !negative && reg[31] == STACK + 32);
    pc = exe.va;
    reg[23] = 99;
    reg[8] = 42;
    encode(exe.bytes, 4, 0x1a970102);
    step_arm();
    CHECK(reg[2] == 42);
    pc = exe.va;
    encode(exe.bytes, 4, 0x94000003);
    step_arm();
    CHECK(reg[30] == exe.va + 4 && pc == exe.va + 12);
    arm = 0;
    pc = exe.va;
    reg[0] = 0x8100;
    encode(exe.bytes, 2, 0xc084); // test al,al
    step_x64();
    CHECK(zero && !negative && reg[0] == 0x8100);
    pc = exe.va;
    reg[0] = 0x8180;
    step_x64();
    CHECK(!zero && negative && !carry && !overflow && reg[0] == 0x8180);
    pc = exe.va;
    reg[8] = 0x123456789abc65e5ul;
    reg[0] = reg[2] = STACK;
    reg[1] = 2;
    encode(exe.bytes, 5, 0x0804894466ul);      // mov word ptr [rax+rcx],r8w
    encode(exe.bytes + 5, 5, 0x11043b4466ul);  // cmp r8w,[rcx+rdx]
    encode(exe.bytes + 10, 5, 0x08048b4466ul); // mov r8w,[rax+rcx]
    step_x64();
    step_x64();
    CHECK(zero && load(STACK + 2, 2) == 0x65e5);
    save(STACK + 2, 2, 0x672c);
    step_x64();
    CHECK(reg[8] == 0x123456789abc672cul);
    pc = exe.va;
    reg[7] = STACK;
    save(STACK + 21, 4, 0x12345678);
    encode(exe.bytes, 4, 0xe51647c6); // mov byte ptr [rdi+22],0xe5
    step_x64();
    CHECK(load(STACK + 21, 4) == 0x1234e578);
    pc = exe.va;
    reg[6] = 0x9876abcd;
    encode(exe.bytes, 3, 0xc6b70f); // movzx eax,si
    step_x64();
    CHECK(reg[0] == 0xabcd);
    pc = exe.va;
    reg[0] = 0x10000;
    encode(exe.bytes, 3, 0xc08566);
    step_x64();
    CHECK(zero && !carry);
    pc = exe.va;
    reg[5] = 123;
    reg[8] = 0xffffffff0000002aul; // untaken CMOVNE r8d,ebp also clears the high half
    encode(exe.bytes, 4, 0xc5450f44);
    step_x64();
    CHECK(reg[8] == 42);
    pc = exe.va;
    save(TEB + 0x58, 8, 0x1234);
    encode(exe.bytes, 8, 0x58250c8b4865ul);
    exe.bytes[8] = 0; // mov rcx,gs:[0x58]
    step_x64();
    CHECK(reg[1] == 0x1234 && pc == exe.va + 9);
    CHECK(arithmetic(0, 1, 4, 1, 1) == 0xffffffff && carry && negative);
    CHECK(arithmetic(255, 1, 1, 0, 1) == 0 && zero && carry && parity);
    pc = exe.va;
    reg[0] = ~0ul;
    encode(exe.bytes, 2, 0xc031); // xor eax,eax
    step_x64();
    CHECK(!reg[0] && zero && !carry && !overflow);
    pc = exe.va;
    reg[0] = 258;
    encode(exe.bytes, 5, 0x1023d); // cmp eax, WAIT_TIMEOUT
    step_x64();
    CHECK(zero && !carry && reg[0] == 258);
    pc = exe.va;
    reg[0] = 0xff000411;
    encode(exe.bytes, 4, 0x04113d66);
    step_x64();
    CHECK(zero);
    pc = exe.va;
    reg[4] = STACK;
    encode(exe.bytes, 3, 0xc0570f);
    encode(exe.bytes + 3, 5, 0x302444110ful);
    step_x64();
    step_x64();
    CHECK(!load(STACK + 48, 8) && !load(STACK + 56, 8));
    exe.modes[1] = R | W;
    encode(exe.bytes + Page - 2, 4, 0x78563412);
    CHECK(load(exe.va + Page - 2, 4) == 0x78563412);
    save(exe.va + Page + 3, 8, ~0ul);
    CHECK(load(exe.va + Page + 3, 8) == ~0ul);
    CHECK(check_stream(4, 1) && check_stream(8, 0) && check_stream(12, 0));
    CHECK(!check_stream(8, 1) && last_error == AccessDenied);
    CHECK(close_handle(4) && !close_handle(4) && last_error == InvalidHandle);
    CHECK(!check_stream(4, 1) && !check_stream(~0ul, 0));
    quit(0);
}
