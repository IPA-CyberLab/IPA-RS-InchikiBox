// Worker randomness is collected after fork, before syscall filtering.
// Keep the Win32 pointer mask and every module's cookie independent.
enum { InitialCookies = 1 + LibraryLimit, ReloadCookies = 24 };
static unsigned used_reloads;
static struct {
    u64 pointer;
    u64 cookie[InitialCookies + ReloadCookies];
} process_random;
static const u64 cookie_default = 0x00002b992ddfa232ull;
static u64 guest_cookie(u64 value, int aarch64) {
    // The guest ABI governs the representation, independent of the Linux host.
    return aarch64 ? value : value & 0x0000ffffffffffffull;
}
static int valid_cookie_batch(unsigned words) {
    // The machine is only known after reading the PE in the sandbox.
    // Require usable, distinct words in either representation beforehand.
    for (unsigned i = 0; i < words; ++i) {
        u64 word = guest_cookie(process_random.cookie[i], 0);
        if (!word || word == cookie_default)
            return 0;
        for (unsigned j = 0; j < i; ++j)
            if (word == guest_cookie(process_random.cookie[j], 0))
                return 0;
    }
    return 1;
}

static void config_disjoint(Module *m, u64 offset, unsigned n, unsigned except) {
    for (unsigned i = 0; i < 16; i++) {
        if (i == except || !m->size[i])
            continue;
        if (offset < m->dir[i] + m->size[i] && m->dir[i] < offset + n)
            fail("load configuration overlap", i);
    }
}
// VolatileMetadataPointer is an optimization hint for x64 emulation.
// Our interpreter always completes memory operations in program order.
// Keep the relocated guest VA and all original bytes without walking
// undocumented subrecords or authorizing any out-of-order access.
enum { VolatileVA = 256, HintAlignment = 4 };
static void volatile_hint(Module *m, const u8 *config, u64 sections, unsigned count) {
    u64 address = decode(config + VolatileVA, 8);
    if (!address)
        return;
    u64 offset = address - m->va;
    if (arm || offset % HintAlignment || offset >= m->extent ||
        HintAlignment > m->extent - offset)
        fail("volatile metadata address", address);
    immutable_payload(sections, count, offset, HintAlignment, 1);
    config_disjoint(m, offset, HintAlignment, 16);
}
#include "guard.h"
static void seed_image_cookie(Module *m, unsigned index, u64 address) {
    u64 offset = address - m->va;
    if (offset >= m->extent || m->extent - offset < 8 || address % 8 ||
        image_mode(m, offset / Page) != (R | W))
        fail("security cookie placement", offset);
    config_disjoint(m, offset, 8, 16);
    u8 *target = image_table(m, offset, 8);
    // The PE32+ loader replaces the default guard. The image can own
    // a previously initialized value or a zero slot for later CRT
    // startup. Validate placement in every case before inspecting it.
    if (decode(target, 8) != cookie_default)
        return;
    u64 seed = guest_cookie(process_random.cookie[index], arm);
    if (!seed || seed == cookie_default)
        fail("missing worker entropy", index);
    process_random.cookie[index] = 0;
    encode(target, 8, seed);
    m->loader_cookie = offset;
}
// A deferred DLL first uses its original loader seed. A later attach,
// including a retry after a failed DllMain, must consume a new word
// before running TLS callbacks or DLL code. Never overwrite an image's
// own initialized guard or give the worker a new syscall at runtime.
static void activate_cookie(Module *m) {
    if (!m->loader_cookie)
        return;
    if (!m->activated) {
        m->activated = 1;
        return;
    }
    if (used_reloads >= ReloadCookies)
        fail("guarded DLL reload limit", ReloadCookies);
    unsigned i = InitialCookies + used_reloads++;
    u64 seed = guest_cookie(process_random.cookie[i], arm);
    if (!seed || seed == cookie_default)
        fail("missing reload entropy", used_reloads);
    process_random.cookie[i] = 0;
    encode(image_table(m, m->loader_cookie, 8), 8, seed);
}
static void load_config(Module *m, unsigned index, unsigned characteristics, u64 sections,
                        unsigned count) {
    u64 offset = m->dir[10], n = m->size[10];
    int guarded = !!(characteristics & 0x4000);
    if (!n) {
        if (guarded)
            fail("missing Guard CF policy", offset);
        return;
    }
    // PE32+ only. Never infer the layout of an unknown version.
    if (n != 320 || offset % 8)
        fail("load configuration layout", n);
    immutable_payload(sections, count, offset, n, 1);
    config_disjoint(m, offset, n, 10);
    const u8 *config = image_table(m, offset, n);
    if (decode(config, 4) != n)
        fail("load configuration size", n);
    // TimeDateStamp and the two version numbers do not change policy.
    // Guarded images also have compiler-generated checker metadata.
    for (unsigned i = 12; i < n; i++)
        if (config[i] && !(i >= 88 && i < 96) && !(i >= (guarded ? 112u : 144u) && i < 148) &&
            !(!arm && i >= VolatileVA && i < VolatileVA + 8) &&
            !(guarded && i >= 160 && i < 176) && !(guarded && i >= 280 && i < 320))
            fail("unsupported load configuration field", i);
    volatile_hint(m, config, sections, count);
    u64 cookie = decode(config + 88, 8);
    u32 flags = decode(config + 144, 4);
    if (guarded) {
        prepare_guard(m, config, flags, sections, count);
        flags &= 0x800;
    }
    if (flags == 0x800 && !cookie)
        return;
    if (flags || !cookie)
        fail("unsupported load configuration flags", flags);
    seed_image_cookie(m, index, cookie);
}
