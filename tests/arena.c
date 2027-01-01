#include "../src/linux.h"
#include "../src/bytes.h"
static u64 fault_address;
static _Noreturn void fail(const char *s, u64 x) {
    (void)s;
    quit(fault_address && x == fault_address ? 0 : 254);
}
#include "../src/memory.h"
#include "../src/nt.h"
#include "../src/apis.h"
#include "../src/heap.h"
#include "../src/nls.h"
#include "../src/winstring.h"
#include "../src/virtual.h"
#include "../src/crtbytecompare.h"
#include "../src/flags.h"
#include "../src/arm.h"
#include "../src/x64.h"
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            quit(__LINE__ % 253 + 1);                                                              \
    } while (0)
#define HEAP(api, ...) heap_api(Api##api, (u64[]){__VA_ARGS__, 0, 0, 0})
#define VM(api, ...) virtual_api(Api##api, (u64[]){__VA_ARGS__, 0, 0, 0})

#define STR(api, ...) win_string_api(ApiWindows##api, (u64[]){__VA_ARGS__, 0, 0, 0})
// Compare the shared prefix search to an independent, direct matcher.
// All arrays hold byte representations, including unpaired surrogates.
static u32 string_random(void) {
    static u32 seed = 743;
    seed = 1664525u * seed + 1013904223u;
    return seed >> 8;
}
static void replacement_test(void) {
    u8 source[96], old[22], value[24], actual[1154], expected[1152];
    static const u16 alphabet[] = {0, 0x65e5, 0x6771, 0xddfb, 0xd83d, 0xffff};
    SearchUnit *pattern = nls_work.pattern;
    for (unsigned trial = 0; trial < 4096; trial++) {
        unsigned n = string_random() % 49, m = 1 + string_random() % 11;
        unsigned r = string_random() % 13, alphabet_size = 1 + string_random() % 6;
        for (unsigned i = 0; i < n; ++i)
            encode(source + 2 * i, 2, alphabet[string_random() % alphabet_size]);
        for (unsigned i = 0; i < m; ++i)
            encode(old + 2 * i, 2, alphabet[string_random() % alphabet_size]);
        for (unsigned i = 0; i < r; ++i)
            encode(value + 2 * i, 2, alphabet[string_random() % 6]);
        unsigned length = 0;
        for (unsigned i = 0; i < n;) {
            unsigned j = 0;
            while (j < m && i + j < n && decode(source + 2 * (i + j), 2) == decode(old + 2 * j, 2))
                ++j;
            if (j == m) {
                memcpy(expected + 2 * length, value, 2 * r);
                i += m;
                length += r;
            } else {
                memcpy(expected + 2 * length++, source + 2 * i++, 2);
            }
        }
        CHECK(ordinal_pattern(pattern, old, m, 0));
        CHECK(hstr_replace_pass(source, n, pattern, m, value, r, 0, ~0u) == length);
        encode(actual + 2 * length, 2, 0x55aa);
        CHECK(hstr_replace_pass(source, n, pattern, m, value, r, actual, length) == length);
        CHECK(decode(actual + 2 * length, 2) == 0x55aa);
        for (unsigned i = 0; i < length * 2; i++)
            CHECK(actual[i] == expected[i]);
        if (length) {
            encode(actual + 2 * (length - 1), 2, 0xaa55);
            CHECK(hstr_replace_pass(source, n, pattern, m, value, r, actual, length - 1) == length);
            CHECK(decode(actual + 2 * (length - 1), 2) == 0xaa55);
        }
    }
    // Force a maximal prefix chain, an overflowing expansion, then a
    // valid expansion that cannot fit the bounded guest allocator.
    u64 out = STACK, slot = STACK + 8;
    CHECK(!STR(PreallocateStringBuffer, ConversionLimit, out, slot));
    u64 raw = load(out, 8), handle = load(slot, 8);
    memset(access_at(raw, ConversionLimit * 2, W), 0x31, ConversionLimit * 2);
    CHECK(!STR(PromoteStringBuffer, handle, slot));
    CHECK(!STR(SubstringWithSpecifiedLength, handle, 0, 1, out));
    u64 single = load(out, 8);
    CHECK(STR(ReplaceString, handle, single, handle, out) == HsInvalid && !load(out, 8));
    CHECK(!STR(SubstringWithSpecifiedLength, handle, 0, 10, out));
    u64 ten = load(out, 8);
    CHECK(STR(ReplaceString, handle, single, ten, out) == HsMemory && !load(out, 8));
    CHECK(!STR(ReplaceString, handle, handle, 0, out) && !load(out, 8));
    CHECK(!STR(DeleteString, handle) && !STR(DeleteString, single) && !STR(DeleteString, ten));
    CHECK(!block_count && !heaps[0].used);
}
static void string_storage(void) {
    u64 src = STACK + 16, result = STACK + 32, out = STACK + 40, ref = STACK + 64;
    save(src, 4, 0x672c65e5);
    CHECK(STR(CreateString, 0, 1, out) == HsPointer && !load(out, 8));
    CHECK(STR(CreateString, src, 1, 0) == HsInvalid);
    save(out, 8, 1);
    CHECK(STR(CreateStringReference, src, 1, ref, out) == HsTerminator && !load(out, 8));
    CHECK(!STR(DeleteStringBuffer, 0));
    CHECK(!STR(CreateString, src, 1, out));
    u64 text = load(out, 8);
    CHECK(text && block_count == 1 && !HEAP(HeapFree, PROCESS_HEAP, 0, text));
    CHECK(STR(DeleteStringBuffer, text) == HsInvalid);
    CHECK(STR(PromoteStringBuffer, text, out) == HsInvalid);
    CHECK(!STR(DuplicateString, text, out) && load(out, 8) == text);
    CHECK(!STR(DeleteString, text) && block_count == 1);
    CHECK(!STR(DeleteString, text) && !block_count);
    CHECK(!STR(PreallocateStringBuffer, 0, result, out));
    CHECK(load(result, 8) && !load(load(result, 8), 2) && load(out, 8));
    CHECK(!STR(PromoteStringBuffer, load(out, 8), out) && !load(out, 8));
    CHECK(!block_count && !heaps[0].used);
    CHECK(STR(PreallocateStringBuffer, ~0u, result, out) == HsTooLarge);
    CHECK(STR(PreallocateStringBuffer, HeapBytes, result, out) == HsMemory);
    CHECK(!load(result, 8) && !load(out, 8) && !block_count);
    CHECK(!STR(PreallocateStringBuffer, 2, result, out));
    u64 buf = load(out, 8), raw = load(result, 8);
    save(raw + 4, 2, 1);
    CHECK(STR(PromoteStringBuffer, buf, out) == HsInvalid && !load(out, 8));
    CHECK(!STR(DeleteStringBuffer, buf) && !block_count && !heaps[0].used);
}
static void denied(char c) {
    if (c == 'P' || c == 'F') {
        CHECK(!STR(PreallocateStringBuffer, 2, STACK, STACK + 8));
        u64 data = load(STACK, 8);
        save(data, 2, 0x65e5);
        CHECK(!STR(PromoteStringBuffer, load(STACK + 8, 8), STACK + 16));
        fault_address = data;
        if (c == 'F') {
            CHECK(!STR(DeleteString, load(STACK + 16, 8)));
            load(data, 2);
        } else
            save(data, 2, 0);
        quit(253);
    }
    if (c == 'd') {
        u64 h = HEAP(HeapCreate, 0, 0, 0);
        u64 p = HEAP(RtlAllocateHeap, h, 8, 64);
        CHECK(h && p && !HEAP(RtlDestroyHeap, h));
        fault_address = p;
        load(p, 1);
    }
    if (c == 'h') {
        u64 p = HEAP(HeapAlloc, PROCESS_HEAP, 0, 16);
        CHECK(HEAP(HeapFree, PROCESS_HEAP, 0, p));
        fault_address = p;
        load(p, 1);
    }
    u64 p = allocate_pages(0, Page * 2, Commit | Reserve, 4);
    CHECK(p);
    if (c == 'r') {
        CHECK(protect_pages(p + Page, 1, 1, STACK));
        fault_address = p + Page - 1;
        load(p + Page - 1, 2);
    }
    if (c == 'w') {
        CHECK(protect_pages(p, 1, 32, STACK));
        fault_address = p;
        save(p, 1, 0);
    }
    if (c == 'x') {
        pc = fault_address = p;
        step_x64();
    }
    quit(253);
}
static void regions(void) {
    u64 at = 0x10000;
    exe.va = at;
    exe.modes[0] = R;
    exe.modes[1] = exe.modes[2] = R | X;
    exe.modes[3] = R | W;
    library_count = 1;
    libraries[0].va = 0x400000;
    libraries[0].modes[0] = R;
    CHECK(query_pages(at + Page + 27, STACK, 48) == 48);
    CHECK(load(STACK, 8) == at + Page && load(STACK + 8, 8) == at && load(STACK + 16, 4) == 128);
    CHECK(load(STACK + 24, 8) == Page * 2 && load(STACK + 36, 4) == 32 &&
          load(STACK + 40, 4) == 0x1000000);
    CHECK(query_pages(at + 2 * Page, STACK, 48) == 48 && load(STACK + 24, 8) == Page);
    CHECK(query_pages(at + 3 * Page, STACK, 48) == 48 && load(STACK + 36, 4) == 4);
    CHECK(query_pages(at + 4 * Page, STACK, 48) == 48 && load(STACK + 32, 4) == FreeState &&
          load(STACK + 24, 8) == libraries[0].va - at - 4 * Page);
    CHECK(query_pages(0, STACK, 48) == 48 && load(STACK + 24, 8) == at && !load(STACK + 8, 8));
    CHECK(query_pages(libraries[0].va + 1, STACK, 48) == 48 &&
          load(STACK + 8, 8) == libraries[0].va);
    CHECK(query_pages(STACK + Page + 8, STACK, 48) == 48 && load(STACK + 8, 8) == STACK &&
          load(STACK + 24, 8) == StackSize - Page && load(STACK + 40, 4) == PrivateState);
    CHECK(query_pages(HEAP_BASE + 48, STACK, 48) == 48 && load(STACK + 24, 8) == HeapBytes);
    thread_count = 2;
    thread_memory = 3;
    CHECK(query_pages(TEB_AT(1), STACK, 48) == 48 && load(STACK + 8, 8) == TEB_AT(1));
    thread_memory = 1;
    CHECK(query_pages(TEB_AT(1), STACK, 48) == 48 && load(STACK + 32, 4) == FreeState);
    thread_count = 1;
    CHECK(!query_pages(~0ul, STACK, 48) && last_error == 87);
    CHECK(!query_pages(at, STACK, 47) && last_error == 87);
    u64 p = allocate_pages(VIRTUAL_BASE + Granularity, Page, Reserve, 2);
    CHECK(p && query_pages(HEAP_BASE + HeapBytes, STACK, 48) == 48 &&
          load(STACK + 24, 8) == p - HEAP_BASE - HeapBytes && load(STACK + 32, 4) == FreeState);
    CHECK(query_pages(p, STACK, 48) == 48 && load(STACK + 32, 4) == Reserve);
    CHECK(free_pages(p, 0, Release));
    exe.va = libraries[0].va = 0;
    library_count = 0;
}
static void byte_order(void) {
    // All unequal byte pairs with extreme opposing suffix bits must
    // preserve unsigned order, including differences next to a NUL.
    for (unsigned i = 0; i < 2; i++) {
        save(STACK + 1, 1, i ? 255 : 0);
        save(STACK + 9, 1, i ? 0 : 255);
        for (unsigned a = 0; a < 256; a++)
            for (unsigned b = 0; b < 256; b++) {
                if (a == b)
                    continue;
                int d = crt_arm_difference(STACK, STACK + 8, 2, 0, a, b);
                CHECK(d && (d < 0) == (a < b) && d >= -255 && d <= 255);
            }
    }
    u64 end = STACK + StackSize - 1;
    CHECK(crt_arm_difference(end, end - 8, 1, 0, 'A', 'C') == -128);
    CHECK(crt_arm_difference(STACK, end, 16, 0, 'A', 'C') == -65);
    CHECK(!pending_trap && !view_access);
}
static void guard(void) {
    CHECK(!allocate_pages(0, Page, Commit, 0x101) && last_error == 87);
    CHECK(!allocate_pages(0, Page, Commit, 0x140) && last_error == 87);
    u64 p = allocate_pages(0, 2 * Page, Commit, 0x104);
    CHECK(p && !virtual_access(0, 4, W));
    handler_count = 1;
    CHECK(query_pages(p, STACK, 48) == 48 && load(STACK + 16, 4) == 0x104 &&
          load(STACK + 24, 8) == 2 * Page && load(STACK + 36, 4) == 0x104);
    CHECK(!cpu_access(p + 3, 2, R) && pending_trap == 0x80000001u && access_parameters[0] == 0 &&
          access_parameters[1] == p + 3);
    pending_trap = 0;
    CHECK(cpu_access(p + 3, 2, R) && !pending_trap);
    CHECK(query_pages(p, STACK, 48) == 48 && load(STACK + 24, 8) == Page &&
          load(STACK + 36, 4) == 4);
    CHECK(resolve_address(p + Page - 2, 2, R, OptionalRead));
    CHECK(!resolve_address(p + Page - 2, 4, R, OptionalRead) && !pending_trap);
    CHECK(crt_byte_window(p + Page, 3, 2) == 12 && !pending_trap);
    CHECK(crt_byte_window(p + Page - 1, 3, 2) == 12 && !pending_trap);
    CHECK(!resolve_address(STACK + StackSize - 2, 4, R, OptionalRead));
    CHECK(!resolve_address(VIEW_BASE, 2, R, OptionalRead));
    CHECK(!resolve_address(0xfffffffffffffffeul, 4, R, OptionalRead));
    CHECK(!cpu_access(p + Page - 2, 8, W) && pending_trap == 0x80000001u &&
          access_parameters[0] == 1 && access_parameters[1] == p + Page);
    pending_trap = 0;
    CHECK(cpu_access(p + Page - 2, 8, W) && !pending_trap);
    save(p, 4, 0x52800020); // mov w0,#1
    CHECK(protect_pages(p, 4, 0x120, STACK));
    arm = 1;
    pc = p;
    reg[0] = 2;
    step_arm();
    CHECK(pc == p && reg[0] == 2 && pending_trap == 0x80000001u && access_parameters[0] == 8);
    pending_trap = 0;
    step_arm();
    CHECK(pc == p + 4 && reg[0] == 1 && !pending_trap);
    handler_count = 0;
    CHECK(free_pages(p, 0, Release));
}
// policyview/x64 decrements the counted UTF-16 length with 66 FF 0A.
// Use an odd address and sentinels so a widened load/store is visible.
static void word_inc_dec(void) {
    const u8 code[] = {0x66, 0xff, 0x0a, 0x66, 0xff, 0xc0, 0xf0, 0x66, 0xff,
                       0x02, 0x66, 0xf0, 0xff, 0x0a, 0x66, 0x48, 0xff, 0xc0};
    u64 page = allocate_pages(0, Page, Commit, 4), data = allocate_pages(0, Page, Commit, 4);
    CHECK(page && data);
    memcpy(access_at(page, sizeof code, W), code, sizeof code);
    CHECK(protect_pages(page, sizeof code, 32, STACK));
    arm = 0;
    reg[2] = data + 1;
    save(data, 4, 0x5a8000c3);
    pc = page;
    set_x64_status(1);
    step_x64();
    CHECK(pc == page + 3 && load(data, 4) == 0x5a7fffc3 && carry && overflow && auxiliary &&
          !negative && !zero && parity);
    reg[0] = 0x1234fffffffffffful;
    carry = 0;
    step_x64();
    CHECK(pc == page + 6 && reg[0] == 0x1234ffffffff0000ul && zero && parity && !carry &&
          auxiliary && !negative && !overflow);
    step_x64();
    CHECK(pc == page + 10 && load(data, 4) == 0x5a8000c3 && !carry && overflow && negative &&
          !zero);
    step_x64();
    CHECK(pc == page + 14 && load(data, 4) == 0x5a7fffc3 && !carry && overflow && !negative &&
          !zero);
    reg[0] = 0xffff;
    step_x64();
    CHECK(pc == page + 18 && reg[0] == 0x10000 && !zero && !carry);
    CHECK(protect_pages(data, Page, 2, STACK));
    pc = page;
    handler_count = 1;
    set_x64_status(0x855);
    u32 before = x64_status();
    step_x64();
    CHECK(pending_trap == GuestAccess && access_parameters[0] == 1 &&
          access_parameters[1] == data + 1);
    CHECK(load(data, 4) == 0x5a7fffc3 && x64_status() == before);
    handler_count = 0;
    pending_trap = 0;
    CHECK(free_pages(data, 0, Release) && free_pages(page, 0, Release));
}
// A changed instruction must be seen immediately by both interpreters.
// Never jump to a host data buffer.
static void modify(unsigned a64) {
    u64 page = allocate_pages(0, Page, Commit, 4);
    CHECK(page && !virtual_access(page - VIRTUAL_BASE, 8, X));
    arm = a64;
    for (unsigned v = 15; v <= 16; v++) {
        if (arm)
            save(page, 4, 0x52800000u | (v << 5)); // mov w0,#v
        else
            save(page, 5, 0xb8 | (v << 8)); // mov eax,v
        CHECK(protect_pages(page, 5, 32, STACK) && load(STACK, 4) == 4);
        CHECK(VM(FlushInstructionCache, ~0ul, page, 5));
        CHECK(!VM(FlushInstructionCache, 0, page, 5) && last_error == InvalidHandle);
        pc = page;
        if (arm)
            step_arm();
        else
            step_x64();
        CHECK(reg[0] == v);
        CHECK(protect_pages(page, 5, 4, STACK) && load(STACK, 4) == 32);
    }
    CHECK(free_pages(page, 0, Release));
}
#define NT(api, ...) native_memory(Api##api, (u64[]){__VA_ARGS__})
static void native_pages(void) {
    u64 ptr = STACK, n = STACK + 8;
    save(ptr, 8, 0);
    save(n, 8, 1);
    CHECK(NT(NtAllocateVirtualMemory, 123, ptr, 0, n, Commit, 4) == NtBadHandle);
    CHECK(NT(NtAllocateVirtualMemory, ~0ul, 0, 0, n, Commit, 4) == NtFault);
    CHECK(NT(NtAllocateVirtualMemory, ~0ul, ptr, 1, n, Commit, 4) == NtUnsupported);
    CHECK(NT(NtAllocateVirtualMemory, ~0ul, ptr, 0, n, Commit, 64) == NtBadProtection);
    CHECK(!load(ptr, 8) && load(n, 8) == 1 && !virtual_pages[0].owner);
    save(n, 8, CommitLimit + 1);
    CHECK(NT(NtAllocateVirtualMemory, ~0ul, ptr, 0, n, Reserve | Commit, 4) == NtNoMemory);
    save(n, 8, VirtualBytes + 1);
    CHECK(!NT(NtAllocateVirtualMemory, ~0ul, ptr, 0, n, Reserve, 4));
    u64 large = load(ptr, 8);
    CHECK(large == SPARSE_BASE && load(n, 8) == VirtualBytes + Page && !sparse_count);
    CHECK(!NT(NtAllocateVirtualMemory, ~0ul, ptr, 0, n, Commit, 4));
    CHECK(!sparse_count && run_count == 1 && !load(large + VirtualBytes, 1));
    CHECK(sparse_count == 1);
    save(n, 8, 0);
    save(ptr, 8, large + Page);
    CHECK(NT(NtFreeVirtualMemory, ~0ul, ptr, n, Release) == NtNotBase);
    save(ptr, 8, large);
    CHECK(!NT(NtFreeVirtualMemory, ~0ul, ptr, n, Release));
    CHECK(load(n, 8) == VirtualBytes + Page && !sparse_range(large));
    save(n, 8, SPARSE_SPAN + 1);
    save(ptr, 8, 0);
    CHECK(NT(NtAllocateVirtualMemory, ~0ul, ptr, 0, n, Reserve, 4) == NtNoMemory);
    save(n, 8, Page + 2);
    CHECK(!NT(NtAllocateVirtualMemory, ~0ul, ptr, 0, n, Reserve | Commit, 4));
    CHECK(load(ptr, 8) == VIRTUAL_BASE && load(n, 8) == Page * 2);
    save(VIRTUAL_BASE, 4, 123);
    CHECK(!VM(VirtualFreeEx, 0, VIRTUAL_BASE, 0, Release) && last_error == 6);
    CHECK(!VM(VirtualProtectEx, 123, VIRTUAL_BASE, 1, 2, STACK + 32) && last_error == 6);
    CHECK(load(VIRTUAL_BASE, 4) == 123 && virtual_access(0, 1, W));
    CHECK(NT(NtQueryVirtualMemory, ~0ul, VIRTUAL_BASE, 17, 0, 48, 0) == NtUnsupported);
    CHECK(NT(NtQueryVirtualMemory, ~0ul, VIRTUAL_BASE, 0, 0, 48, 0) == NtFault);
    CHECK(NT(NtFreeVirtualMemory, ~0ul, ptr, n, Release) == NtBadParameter);
    save(n, 8, ~0ul);
    CHECK(NT(NtFreeVirtualMemory, ~0ul, ptr, n, Decommit) == NtFreeFailed);
    CHECK(load(VIRTUAL_BASE, 4) == 123);
    save(n, 8, 0);
    CHECK(!NT(NtFreeVirtualMemory, ~0ul, ptr, n, Release));
    CHECK(!virtual_pages[0].owner && !virtual_pages[1].owner);
    save(n, 8, 0);
    CHECK(NT(NtFreeVirtualMemory, ~0ul, ptr, n, Release) == NtNoAllocation);
}
static void private_heaps(void) {
    CHECK(!block_count);
    CHECK(!HEAP(HeapCreate, 0x40000, 0, 0) && last_error == 50);
    CHECK(!HEAP(HeapCreate, 0, 8192, 4096) && last_error == 87);
    CHECK(!HEAP(HeapCreate, 0, 0, ~0ul) && last_error == 8);
    CHECK(!HEAP(HeapDestroy, PROCESS_HEAP));
    CHECK(HEAP(RtlDestroyHeap, PROCESS_HEAP) == PROCESS_HEAP);
    CHECK(HEAP(GetProcessHeaps, 0, 0) == 1);
    u64 small = HEAP(HeapCreate, 0, 0, Page);
    u64 grow = HEAP(RtlCreateHeap, 2, 0, 0, 0, 0, 0);
    CHECK(small && grow && small != grow);
    CHECK(HEAP(RtlGetProcessHeaps, 3, STACK) == 3 && load(STACK, 8) == PROCESS_HEAP &&
          load(STACK + 8, 8) == small && load(STACK + 16, 8) == grow);
    u64 a = HEAP(HeapAlloc, small, 8, 1456);
    u64 b = HEAP(RtlAllocateHeap, grow, 8, 17);
    CHECK(a && b && HEAP(HeapValidate, small, 0, a) && HEAP(RtlValidateHeap, grow, 0, b));
    blocks[1].offset--;
    CHECK(!HEAP(RtlValidateHeap, grow, 0, 0));
    blocks[1].offset++;
    heap_lookup(small)->used--;
    CHECK(!HEAP(HeapValidate, small, 0, 0));
    heap_lookup(small)->used++;
    CHECK(HEAP(HeapValidate, small, 0, 0));
    CHECK(!HEAP(HeapValidate, grow, 0, a) && !HEAP(RtlValidateHeap, small, 0, b));
    CHECK(!HEAP(HeapFree, grow, 0, a) && !HEAP(RtlFreeHeap, small, 0, b));
    CHECK(HEAP(HeapSize, grow, 0, a) == ~0ul && HEAP(RtlSizeHeap, small, 0, b) == ~0ul);
    CHECK(!HEAP(RtlReAllocateHeap, grow, 0, a, 22));
    CHECK(!HEAP(HeapAlloc, small, 0, Page - 1455));
    save(a, 8, 1234);
    CHECK(!HEAP(HeapReAlloc, small, 16, a, Page) && load(a, 8) == 1234);
    u64 c = HEAP(RtlReAllocateHeap, small, 8, a, Page);
    CHECK(c && c != a && load(c, 8) == 1234 && !load(c + Page - 1, 1));
    CHECK(!HEAP(HeapAlloc, small, 8, 1));
    CHECK(!HEAP(RtlReAllocateHeap, small, 8, c, Page + 1) && HEAP(HeapSize, small, 0, c) == Page);
    CHECK(HEAP(HeapReAlloc, small, 8, c, 1) == c && HEAP(HeapAlloc, small, 8, Page - 16));
    CHECK(HEAP(HeapDestroy, small) && block_count == 1 && HEAP(HeapSize, grow, 0, b) == 17);
    CHECK(!HEAP(RtlValidateHeap, small, 0, 0));
    u64 fresh = HEAP(HeapCreate, 1, 0, 0);
    CHECK(fresh && fresh != small && !HEAP(HeapAlloc, small, 0, 1));
    CHECK(!HEAP(RtlDestroyHeap, grow) && !HEAP(RtlDestroyHeap, fresh) && !block_count);
    CHECK(!HEAP(HeapDestroy, small));
    u64 heap[32];
    unsigned n = 0;
    while (n < 32 && (heap[n] = HEAP(HeapCreate, 0, 0, 0)))
        n++;
    CHECK(n > 1 && n < 32 && last_error == 8 && HEAP(GetProcessHeaps, 0, 0) == n + 1);
    while (n)
        CHECK(HEAP(HeapDestroy, heap[--n]));
    CHECK(HEAP(HeapValidate, PROCESS_HEAP, 0, 0));
}
static void movable_storage(void) {
    u64 h = HEAP(GlobalAlloc, 66, 37);
    CHECK(h);
    u64 p = HEAP(GlobalLock, h);
    CHECK(p && HEAP(GlobalHandle, p) == h);
    save(p, 8, 34000);
    u64 fixed = HEAP(LocalAlloc, 64, 17);
    CHECK(fixed && HEAP(LocalHandle, fixed) == fixed && HEAP(LocalLock, fixed) == fixed);
    CHECK(!HEAP(GlobalReAlloc, h, 130, 64) && HEAP(GlobalFlags, h) == 1);
    CHECK(HEAP(GlobalSize, h) == 37 && load(p, 8) == 34000);
    CHECK(!HEAP(GlobalUnlock, h) && !last_error);
    CHECK(HEAP(GlobalReAlloc, h, 130, 64) == h);
    u64 moved = HEAP(GlobalLock, h);
    CHECK(moved && moved != p && load(moved, 8) == 34000 && load(moved + 37, 8) == 0);
    CHECK(!HEAP(GlobalUnlock, h));
    CHECK(!HEAP(GlobalReAlloc, h, ~0ul, 66));
    CHECK(!HEAP(GlobalReAlloc, h, 130, 0x10000) && last_error == 87);
    CHECK(!HEAP(LocalReAlloc, fixed, 300, 64) && HEAP(LocalSize, fixed) == 17);
    CHECK(!HEAP(LocalReAlloc, h, 1, 2) && !HEAP(GlobalReAlloc, fixed, 1, 2));
    by_handle(h)->owned = 1;
    CHECK(!HEAP(GlobalReAlloc, h, 100, 2) && last_error == AccessDenied);
    CHECK(HEAP(GlobalFree, h) == h && last_error == AccessDenied);
    by_handle(h)->owned = 0;
    CHECK(HEAP(GlobalReAlloc, h, 0, 2) == h && !HEAP(GlobalLock, h) && last_error == 157);
    CHECK(!HEAP(GlobalFree, h));
    CHECK(!HEAP(LocalFree, fixed));
    CHECK(!block_count && !heaps[0].used);
}
// Compare run splitting and joining with an independent per-page model.
static void sparse_changes(void) {
    enum { Count = 80, Tries = 640 };
    u64 p = allocate_pages(0, 32 << 20, Reserve, 4);
    u32 state[Count] = {0}, value[Count] = {0};
    u32 seed = 107;
    CHECK(p && sparse_address(p) && !sparse_count && !run_count);
    for (unsigned step = 0; step < Tries; step++) {
        seed = seed * 1664525u + 1013904223u;
        unsigned a = (seed >> 9) % Count;
        unsigned b = a + 1 + (seed >> 16) % (Count - a);
        u64 start = p + a * Page;
        unsigned bytes = (b - a) * Page;
        unsigned prot = seed & 4 ? 4 : 2;
        if ((seed & 3) == 0) {
            CHECK(free_pages(start, bytes, Decommit));
            for (unsigned i = a; i < b; i++)
                state[i] = value[i] = 0;
        } else if ((seed & 3) == 1) {
            int all = 1;
            for (unsigned i = a; i < b; i++)
                all &= !!state[i];
            CHECK(protect_pages(start, bytes, prot, STACK) == all);
            CHECK(load(STACK, 4) == (all ? state[a] : 1));
            if (all)
                for (unsigned i = a; i < b; i++)
                    state[i] = prot;
        } else {
            CHECK(allocate_pages(start, bytes, Commit, prot) == start);
            for (unsigned i = a; i < b; i++)
                if (!state[i])
                    state[i] = prot;
        }
        for (unsigned i = 0; i < Count; i++) {
            u64 addr = p + i * Page;
            CHECK(sparse_permissions(addr, 4, R, 0, 0) == !!state[i]);
            CHECK(sparse_permissions(addr, 4, W, 0, 0) == (state[i] == 4));
            if (state[i])
                CHECK(load(addr, 4) == value[i]);
            if (state[i] == 4) {
                value[i] = seed ^ i;
                save(addr, 4, value[i]);
            }
        }
        CHECK(sparse_count <= Count);
    }
    CHECK(free_pages(p, 0, Release) && !sparse_count && !run_count);
    p = allocate_pages(0, CommitLimit, Commit | Reserve, 4);
    CHECK(p && !sparse_count && run_count == 1);
    CHECK(!allocate_pages(0, 32 << 20, Commit | Reserve, 4) && last_error == 8);
    CHECK(!sparse_count && run_count == 1);
    for (unsigned i = 0; i < VirtualPages; ++i)
        save(p + (u64)i * Page, 4, i);
    CHECK(!dense_limit() && sparse_count == VirtualPages);
    CHECK(!resolve_address(p + VirtualBytes, 1, R, OptionalRead));
    CHECK(free_pages(p + 17 * Page, Page, Decommit));
    CHECK(!load(p + VirtualBytes, 1));
    CHECK(load(p + 18 * Page, 4) == 18 && load(p + 16 * Page, 4) == 16);
    CHECK(free_pages(p, 0, Release) && !sparse_count && !run_count);
}
static void sparse_allocations(void) {
    const u64 span = 16ul << 30;
    u64 a = allocate_pages(0, span, Reserve, 1);
    u64 b = allocate_pages(0, span, Reserve, 1);
    CHECK(a == SPARSE_BASE && b == a + span && dense_limit() == VirtualPages);
    CHECK(!allocate_pages(b - Page, 2 * Page, Commit, 4) && last_error == 487);
    CHECK(!allocate_pages(b + 1, 1, Reserve, 4) && last_error == 487);
    CHECK(!allocate_pages(a, 1, Commit, 64) && last_error == 87);
    CHECK(!free_pages(a, span + 1, Decommit) && last_error == 487);
    CHECK(!resolve_address(a, 1, R, OptionalRead));
    CHECK(!resolve_address(b, ~0ul, R, OptionalRead));
    CHECK(!resolve_address(b, 0, R, OptionalRead));
    CHECK(!sparse_count);
    const u64 p = b - 4 * Page;
    CHECK(allocate_pages(b, Page, Commit, 4) == b);
    save(b, 8, 0xfedcba9876543210ul);
    CHECK(allocate_pages(p + 3 * Page, Page, Commit, 4) == p + 3 * Page);
    CHECK(allocate_pages(p, Page, Commit, 4) == p);
    CHECK(allocate_pages(p + Page, 1, Commit, 4 | GuardPage) == p + Page);
    CHECK(!protect_pages(p, 4 * Page, 2, STACK) && load(STACK, 4) == 1);
    CHECK(!resolve_address(p + Page - 4, 8, R, OptionalRead));
    handler_count = 1;
    CHECK(!cpu_access(p + Page - 4, 8, W) && pending_trap == GuestGuard);
    CHECK(access_parameters[0] == 1 && access_parameters[1] == p + Page);
    pending_trap = 0;
    CHECK(!cpu_access(p + 2 * Page - 1, 8, R) && pending_trap == GuestAccess);
    CHECK(access_parameters[1] == p + 2 * Page);
    pending_trap = handler_count = 0;
    save(p + Page - 4, 8, 0x1122334455667788ul);
    CHECK(protect_pages(p, 2 * Page, 2, STACK) && load(STACK, 4) == 4);
    CHECK(allocate_pages(p, 4 * Page, Commit, 4) == p);
    CHECK(load(p + Page - 4, 8) == 0x1122334455667788ul && !load(p + 2 * Page, 8));
    CHECK(!sparse_backing(p, 1, W, 0, 0));
    CHECK(!protect_pages(b - Page, 2 * Page, 2, STACK));
    CHECK(protect_pages(p, Page, 32, STACK) && VM(FlushInstructionCache, ~0ul, p, Page));
    CHECK(!VM(FlushInstructionCache, ~0ul, p, Page + 1));
    CHECK(!resolve_address(VIRTUAL_BASE + dense_limit() * Page, 1, R, OptionalRead));
    CHECK(!allocate_pages(VIRTUAL_BASE + VirtualBytes - Page, Page, Commit | Reserve, 4));
    CHECK(!allocate_pages(0, VirtualBytes, Commit, 4));
    CHECK(!allocate_pages(b + Page, CommitLimit, Commit, 4));
    CHECK(!load(p + 3 * Page, 8));
    CHECK(sparse_count == 5 && load(b, 8) == 0xfedcba9876543210ul);
    CHECK(free_pages(a, 0, Release) && load(b, 8) == 0xfedcba9876543210ul);
    CHECK(free_pages(b, 0, Release) && !sparse_count);
    CHECK(allocate_pages(0, VirtualBytes, Commit, 4) == VIRTUAL_BASE);
    a = allocate_pages(0, SPARSE_SPAN, Reserve, 4);
    CHECK(a == SPARSE_BASE && !allocate_pages(0, span, Reserve, 4));
    CHECK(allocate_pages(a, Page, Commit, 4) == a);
    CHECK(!resolve_address(a, 1, R, OptionalRead) && !sparse_count);
    CHECK(free_pages(VIRTUAL_BASE, 0, Release));
    CHECK(allocate_pages(a + SPARSE_SPAN - 1, 1, Commit, 4) == a + SPARSE_SPAN - Page);
    CHECK(!allocate_pages(a + SPARSE_SPAN - 1, 2, Commit, 4));
    CHECK(free_pages(a, 0, Release) && !sparse_count);
    for (unsigned j = 0; j < SparseLimit; ++j)
        CHECK(allocate_pages(0, span, Reserve, 4) == SPARSE_BASE + span * j);
    CHECK(!allocate_pages(0, span, Reserve, 4) && last_error == 8);
    for (unsigned j = 0; j < SparseLimit; ++j)
        CHECK(free_pages(SPARSE_BASE + span * j, 0, Release));
}
static void compact(void) {
    // Put the sub-arenas next to each other and check both boundaries.
    unsigned size = Granularity * 4;
    CHECK(!block_count && !heaps[0].used);
    heap_capacity = heaps[0].limit = size;
    private_pages = size / Page;
    private_bytes = pool + size;
    memset(virtual_pages, 0, sizeof virtual_pages);
    u64 base = HEAP(HeapAlloc, PROCESS_HEAP, 0, size);
    CHECK(base == HEAP_BASE);
    CHECK(!HEAP(HeapAlloc, PROCESS_HEAP, 0, 1));
    CHECK(!HEAP(HeapReAlloc, PROCESS_HEAP, 0, base, size + 1));
    save(base + size - 1, 1, 0x53);
    CHECK(!resolve_address(base + size - 1, 2, R, OptionalRead));
    CHECK(!resolve_address(base + size, 1, R, OptionalRead));
    CHECK(query_pages(base, STACK, 48) == 48 && load(STACK + 24, 8) == size);
    private_bytes[size] = 0x65;
    u64 start = allocate_pages(0, size, Commit, 4);
    CHECK(start == VIRTUAL_BASE);
    CHECK(!allocate_pages(0, 1, Commit, 4) && last_error == 8);
    CHECK(!allocate_pages(start + size, Page, Reserve, 4) && last_error == 487);
    CHECK(!protect_pages(start + size - 1, 2, 1, STACK) && last_error == 487);
    CHECK(!free_pages(start + size, 0, Release) && last_error == 487);
    CHECK(query_pages(start, STACK, 48) == 48 && load(STACK + 24, 8) == size);
    CHECK(query_pages(start + size, STACK, 48) == 48 && load(STACK + 32, 4) == FreeState);
    save(start + size - 1, 1, 0x47);
    CHECK(!resolve_address(start + size - 1, 2, R, OptionalRead));
    CHECK(!resolve_address(start + size, 1, R, OptionalRead));
    handler_count = 1;
    CHECK(!resolve_address(start + size, 1, W, 1) && pending_trap == GuestAccess &&
          access_parameters[0] == 1 && access_parameters[1] == start + size);
    pending_trap = 0;
    CHECK(!resolve_address(base + size, 1, W, 1) && pending_trap == GuestAccess &&
          access_parameters[0] == 1 && access_parameters[1] == base + size);
    pending_trap = handler_count = 0;
    CHECK(free_pages(start, 0, Release));
    CHECK(allocate_pages(0, size, Commit, 4) == start && !load(start + size - 1, 1));
    CHECK(load(base + size - 1, 1) == 0x53 && private_bytes[size] == 0x65);
    CHECK(free_pages(start, 0, Release) && HEAP(HeapFree, PROCESS_HEAP, 0, base));
}
static void stack_areas(void) {
    u64 lo, hi;
    CHECK(guest_stack_room(stack_top(0), StackSize));
    CHECK(!guest_stack_room(stack_top(0), StackSize + 1));
    CHECK(!guest_stack_bounds(0, &lo, &hi));
    CHECK(!guest_stack_bounds(~0ul, &lo, &hi));
    CHECK(!guest_stack_bounds(TEB + 128, &lo, &hi));
    CHECK(!guest_stack_bounds(AUX_STACK + 128, &lo, &hi));
    CHECK(!guest_stack_bounds(HEAP_BASE + 128, &lo, &hi));
    for (unsigned j = 0; j < 2; ++j) {
        u64 bytes = j ? 4 * VirtualBytes : Granularity;
        u64 a = allocate_pages(0, bytes, Commit | Reserve, 4);
        u64 b = allocate_pages(0, bytes, Commit | Reserve, 4);
        CHECK(a && b == a + bytes && !!sparse_address(a) == j);
        CHECK(guest_stack_bounds(b, &lo, &hi) && lo == a && hi == b);
        CHECK(guest_stack_bounds(b + 1, &lo, &hi) && lo == b && hi == b + bytes);
        CHECK(guest_stack_room(b, bytes) && !guest_stack_room(b, bytes + 1));
        reg[arm ? 31 : 4] = a + 3 * Page;
        CHECK(same_active_stack(a + 32) && !same_active_stack(b + 32));
        CHECK(!same_active_stack(stack_top(0)));
        CHECK(protect_pages(a + Page, Page, 2, STACK));
        CHECK(!guest_stack_room(a + Page + 32, 16));
        CHECK(!same_active_stack(a + 32));
        CHECK(guest_stack_room(a + 3 * Page, Page));
        CHECK(!guest_stack_room(a + 3 * Page, Page + 1));
        CHECK(protect_pages(a + Page, Page, 4 | GuardPage, STACK));
        CHECK(!guest_stack_room(a + 2 * Page, 16));
        CHECK(free_pages(a + 2 * Page, Page, Decommit));
        CHECK(!guest_stack_room(a + 3 * Page, 16));
        CHECK(!same_active_stack(a + 16));
        CHECK(free_pages(b, 0, Release) && free_pages(a, 0, Release));
    }
    reg[arm ? 31 : 4] = stack_top(0);
}
static void check_image_tail(u8 *storage) {
    CHECK(private_pages == 4 * Granularity / Page && !sparse_count && !run_count);
    u8 *original = private_bytes;
    ZeroSection z = {.first = HeapBytes, .end = 4 * HeapBytes, .used = HeapBytes,
                     .limit = HeapBytes + VirtualBytes};
    exe = (Module){.extent = z.end, .bytes = storage, .zero = &z, .room = z.limit};
    u64 p = allocate_pages(0, Page, Commit, 4);
    CHECK(p == VIRTUAL_BASE);
    partition_image_tail(0);
    CHECK(private_bytes == original && z.limit == exe.room);
    CHECK(free_pages(p, 0, Release));
    z.used = z.limit - 2 * ZeroBlock;
    partition_image_tail(0);
    CHECK(private_bytes == original && z.limit == exe.room);
    z.used = z.first;
    memset(storage + 2 * HeapBytes, 0x49, HeapBytes);
    partition_image_tail(0);
    CHECK(z.limit == 2 * HeapBytes && private_bytes == storage + z.limit);
    CHECK(private_pages * Page == HeapBytes);
    u8 *zero = zero_span(&exe, z.first, HeapBytes, 0);
    CHECK(z.used == z.limit && zero == storage + z.first);
    zero[HeapBytes - 1] = 0xc7;
    p = allocate_pages(0, HeapBytes, Commit, 4);
    CHECK(p == VIRTUAL_BASE && !load(p, 8) && !load(p + HeapBytes - 1, 1));
    save(p, 1, 0x28);
    CHECK(zero[HeapBytes - 1] == 0xc7 && private_bytes[0] == 0x28);
    CHECK(!zero_span(&exe, z.first + HeapBytes, 1, 1));
    CHECK(free_pages(p, 0, Release));
}
static void startup_storage(void) {
    static u8 storage[HeapBytes + VirtualBytes + BackingPages * Page];
    CHECK(!run_count && !sparse_count && !spare_pages);
    private_pages = 4 * Granularity / Page;
    ZeroSection z = {.first = HeapBytes, .end = 9 * HeapBytes, .used = HeapBytes,
                     .limit = sizeof storage};
    exe = (Module){.extent = z.end, .bytes = storage, .zero = &z, .room = sizeof storage};
    memset(storage, 0x53, sizeof storage);
    partition_image_tail(1);
    CHECK(private_pages == VirtualPages && backing_limit() == BackingPages);
    CHECK(z.limit == HeapBytes + VirtualBytes && private_bytes == storage + z.limit);
    u8 *zero = zero_span(&exe, z.first, VirtualBytes, 0);
    CHECK(zero && z.used == z.limit && !zero_span(&exe, z.first + VirtualBytes, 1, 1));
    zero[VirtualBytes - 1] = 0x21;
    u64 a = allocate_pages(0, 8 * VirtualBytes, Reserve | Commit, 4);
    CHECK(a == SPARSE_BASE);
    // Filling the upper two MiB cannot shrink or enlarge the dense interval.
    u8 *block = resident_data(a, VirtualBytes);
    CHECK(block == private_bytes + HeapBytes + VirtualBytes && dense_limit() == VirtualPages);
    CHECK(!block[0] && !block[VirtualBytes - 1]);
    block[VirtualBytes - 1] = 0x62;
    u64 b = allocate_pages(0, VirtualBytes, Reserve | Commit, 4);
    CHECK(b == VIRTUAL_BASE && !load(b, 8) && !load(b + VirtualBytes - 1, 1));
    save(b, 1, 0x79);
    CHECK(!resident_data(a + VirtualBytes, VirtualBytes));
    CHECK(free_pages(b, 0, Release));
    CHECK(resident_data(a + VirtualBytes, VirtualBytes) == private_bytes + HeapBytes);
    CHECK(sparse_count == 2 * VirtualPages && dense_limit() == HeapBytes / Page);
    CHECK(!resident_data(a + VirtualBytes - 1, 2));
    CHECK(resident_fits(a + VirtualBytes - 1, 2));
    u64 crossing = a + VirtualBytes - 1;
    CHECK(!resolve_address(crossing, 2, R, OptionalRead));
    u8 *source = cpu_access(crossing, 2, R);
    u8 *target = cpu_access(crossing, 2, R | W);
    CHECK(source && target && source != target && source[0] == 0x62 && !source[1]);
    target[0] = 7;
    target[1] = 8;
    CHECK(source[0] == 0x62 && !source[1] && split_count == 2);
    retire_operands(0);
    CHECK(!split_count && load(crossing, 1) == 0x62 && !load(crossing + 1, 1));
    CHECK(protect_pages(crossing + 1, Page, 2, STACK));
    handler_count = 1;
    CHECK(!cpu_access(crossing, 2, W) && pending_trap == GuestAccess && !split_count);
    CHECK(access_parameters[1] == crossing + 1 && load(crossing, 1) == 0x62);
    handler_count = pending_trap = 0;
    CHECK(protect_pages(crossing + 1, Page, 4, STACK));
    target = cpu_access(crossing, 2, W);
    CHECK(target && split_count == 1);
    target[1] = 9;
    retire_operands(1);
    CHECK(!split_count && load(crossing, 1) == 0x62 && load(crossing + 1, 1) == 9);
    // The two consecutive virtual pages are backed in reverse order.
    // A split FXSAVE is written only when the instruction retires.
    u64 fp = crossing + 1 - 256;
    fpu = (FloatState)INITIAL_FLOAT_STATE;
    fpu.control = 0x67f;
    vectors[5][15] = 0x62;
    vectors[15][15] = 0xa7;
    save(fp + 464, 1, 0x59);
    CHECK(!split_operand(fp, 511, W) && !split_operand(fp + 1, 512, W) && !split_count);
    fx_image(fp, 0, 1);
    CHECK(split_count == 1 && !load(fp, 2));
    retire_operands(0);
    CHECK(!load(fp, 2) && !load(fp + 415, 1));
    fx_image(fp, 0, 1);
    retire_operands(1);
    CHECK(load(fp, 2) == 0x67f && load(fp + 415, 1) == 0xa7 && load(fp + 464, 1) == 0x59);
    fpu.control = 0x37f;
    vectors[15][15] = 0;
    fx_image(fp, 1, 1);
    CHECK(split_count == 1 && fpu.control == 0x67f && vectors[15][15] == 0xa7);
    retire_operands(1);
    CHECK(!split_count && load(fp + 464, 1) == 0x59);
    save(crossing + 1, 1, 0);
    CHECK(resident_data(a + 2 * VirtualBytes, HeapBytes));
    CHECK(sparse_count == BackingPages && !dense_limit());
    CHECK(!resident_data(a + BackingPages * Page, 1));
    CHECK(!resident_fits(a + BackingPages * Page, 1));
    CHECK(!load(a + VirtualBytes, 1) && load(a + VirtualBytes - 1, 1) == 0x62);
    CHECK(free_pages(a, VirtualBytes, Decommit));
    CHECK(allocate_pages(a, VirtualBytes, Commit, 4) == a);
    CHECK(!load(a + VirtualBytes - 1, 1));
    CHECK(free_pages(a, 0, Release) && dense_limit() == VirtualPages);
    CHECK(!sparse_count && !run_count && zero[VirtualBytes - 1] == 0x21);
}
void boot(long *a) {
    static u8 store[HeapBytes + VirtualBytes];
    pool = store;
    private_bytes = pool + HeapBytes;
    if (a[0] == 2)
        denied(*(char *)a[2]);
    Block *hidden = allocate(16, WinRtValues);
    CHECK(hidden);
    u64 boxed = address_of(hidden);
    CHECK(!resolve_address(boxed, 1, R, OptionalRead));
    handler_count = 1;
    CHECK(!cpu_access(boxed, 1, R) && pending_trap == GuestAccess);
    CHECK(!access_parameters[0] && access_parameters[1] == boxed);
    pending_trap = 0;
    CHECK(!cpu_access(boxed + 15, 1, W) && pending_trap == GuestAccess);
    CHECK(access_parameters[0] == 1 && access_parameters[1] == boxed + 15);
    pending_trap = handler_count = 0;
    discard(hidden);
    string_storage();
    replacement_test();
    private_heaps();
    movable_storage();
    u64 h = PROCESS_HEAP;
    u64 first = HEAP(HeapAlloc, h, 0, 64), second = HEAP(HeapAlloc, h, 0, 17),
        third = HEAP(HeapAlloc, h, 0, 19);
    CHECK(first && second && third);
    CHECK(resolve_address(first, 64, R, OptionalRead));
    CHECK(!resolve_address(first, 66, R, OptionalRead));
    save(second, 8, 0xdeadbeef);
    CHECK(!HEAP(HeapReAlloc, h, 16, second, 63));
    CHECK(HEAP(HeapSize, h, 0, second) == 17);
    CHECK(HEAP(HeapFree, h, 0, first));
    u64 moved = HEAP(HeapReAlloc, h, 8, second, 63);
    CHECK(moved == first && load(moved, 8) == 0xdeadbeef && !load(moved + 17, 8));
    CHECK(!HEAP(HeapFree, h, 0, second));
    CHECK(HEAP(HeapFree, h, 0, third) && HEAP(HeapFree, h, 0, moved));
    CHECK(!HEAP(HeapAlloc, h, 0, ~0ul));
    first = HEAP(HeapAlloc, h, 0, HeapBytes);
    CHECK(first && !HEAP(HeapAlloc, h, 0, 1) && HEAP(HeapFree, h, 0, first));
    for (unsigned n = 0; n < MaxBlocks; n++)
        CHECK(HEAP(HeapAlloc, h, 0, 0));
    CHECK(!HEAP(HeapAlloc, h, 0, 0));
    while (block_count)
        discard(blocks);
    u64 m = HEAP(GlobalAlloc, 2, 0);
    CHECK(m && !HEAP(GlobalLock, m) && HEAP(GlobalFlags, m) == 0x4000);
    CHECK(!HEAP(GlobalFree, m));
    m = HEAP(GlobalAlloc, 0, 4);
    CHECK(m && HEAP(GlobalLock, m) == m && HEAP(GlobalUnlock, m) && !HEAP(GlobalFree, m));
    u64 p = allocate_pages(0, Granularity * 2, Reserve, 4);
    CHECK(p == VIRTUAL_BASE && !virtual_access(0, 1, R));
    CHECK(!allocate_pages(p + 1, 1, Reserve, 4) && last_error == 487);
    CHECK(!allocate_pages(p, ~0ul, Commit, 4));
    CHECK(allocate_pages(p, Page, Commit, 4) == p);
    save(STACK, 4, 4);
    CHECK(!protect_pages(p, Page * 2, 2, STACK) && virtual_access(0, 1, W));
    CHECK(load(STACK, 4) == 1);
    CHECK(!protect_pages(p, 1, 64, STACK) && last_error == 87);
    CHECK(!free_pages(p + Page, 0, Release));
    CHECK(!free_pages(p, Page, Release));
    CHECK(!free_pages(p, ~0ul, Decommit));
    CHECK(free_pages(p, 0, Release) && !virtual_access(0, 1, R));
    CHECK(!allocate_pages(p + 1, 1, Commit, 4) && last_error == 487);
    CHECK(allocate_pages(p, VirtualBytes, Reserve, 1) == p);
    CHECK(!allocate_pages(0, Page, Commit, 4));
    CHECK(free_pages(p, 0, Release));
    native_pages();
    regions();
    byte_order();
    guard();
    word_inc_dec();
    modify(0);
    modify(1);
    sparse_allocations();
    sparse_changes();
    stack_areas();
    compact();
    check_image_tail(store);
    startup_storage();
    quit(0);
}
