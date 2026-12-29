// Process-local CNG handles. No keys, native handles or host trust decisions.
// Input work is cumulative across all providers and duplicated hash objects.
#include "sha256.h"
enum {
    CngShort = 0xc0000023u,
    CngQuota = 0xc0000044u,
    CngReusable = 0x20,
    CngSha256 = 0x41,
    CngAllowance = 64u * 1024 * 1024
};
typedef struct {
    u64 handle;
    unsigned reusable;
} CngProvider;
typedef struct {
    u64 handle, storage;
    unsigned reusable, finished;
    Sha256 state;
} CngHash;
static CngProvider cng_providers[8], cng_builtin = {CngSha256, 0};
static CngHash cng_hashes[16];
static u32 cng_spent, cng_serial;
static int cng_name(u64 text, const char *s) {
    if (!text)
        return 0;
    for (;; text += 2, s++) {
        if (load(text, 2) != (u8)*s)
            return 0;
        if (!*s)
            return 1;
    }
}
static CngProvider *cng_provider(u64 value) {
    if (value == CngSha256)
        return &cng_builtin;
    for (unsigned i = 0; i < 8; ++i)
        if (value && value == cng_providers[i].handle)
            return &cng_providers[i];
    return 0;
}
static CngHash *cng_hash(u64 value) {
    for (unsigned i = 0; i < 16; ++i)
        if (value && value == cng_hashes[i].handle)
            return &cng_hashes[i];
    return 0;
}
static u64 cng_handle(void) {
    return 0x7f4300000000ul | ++cng_serial;
}
static u32 cng_open(const u64 *a) {
    if (!a[0] || !a[1])
        return NtBadParameter;
    if (!cng_name(a[1], "SHA256") || (a[2] && !cng_name(a[2], "Microsoft Primitive Provider")) ||
        ((u32)a[3] & ~CngReusable))
        return NtUnsupported;
    for (unsigned i = 0; i < 8 && cng_serial != 0xffffffffu; ++i)
        if (!cng_providers[i].handle) {
            u8 *dest = access_at(a[0], 8, W);
            cng_providers[i] = (CngProvider){cng_handle(), (u32)a[3]};
            encode(dest, 8, cng_providers[i].handle);
            return 0;
        }
    return NtNoMemory;
}
static u32 cng_property(const u64 *a, CngProvider *p, CngHash *h) {
    if (!p && !h)
        return NtBadHandle;
    if (!a[1] || !a[4] || (u32)a[5])
        return NtBadParameter;
    u32 length = 4, value = 0;
    if (cng_name(a[1], "AlgorithmName"))
        length = 14;
    else if (cng_name(a[1], "HashDigestLength"))
        value = 32;
    else if (cng_name(a[1], "HashBlockLength"))
        value = 64;
    else if (p && cng_name(a[1], "ObjectLength"))
        value = sizeof(Sha256);
    else
        return NtUnsupported;
    u8 *result = access_at(a[4], 4, W);
    if (a[2] && (u32)a[3] < length) {
        encode(result, 4, length);
        return CngShort;
    }
    if (a[2]) {
        u8 *dst = access_at(a[2], length, W);
        if (length == 4)
            encode(dst, 4, value);
        else
            for (unsigned i = 0; i < 7; ++i)
                encode(dst + i * 2, 2, "SHA256"[i]);
    }
    encode(result, 4, length);
    return 0;
}
// The caller may supply opaque storage. Publish a fixed-width snapshot,
// never pointers or stale bytes from a completed block. Its contents cannot
// modify internal memory, the work allowance, or another object's state.
static void cng_publish(const CngHash *h, u8 *out) {
    if (!out)
        return;
    encode(out, 8, h->state.count);
    for (unsigned i = 0; i < 8; ++i)
        encode(out + 8 + i * 4, 4, h->state.state[i]);
    unsigned used = h->state.count % 64;
    memcpy(out + 40, h->state.pending, used);
    memset(out + 40 + used, 0, 64 - used);
}
static int cng_overlap(u64 a, u64 na, u64 b, u64 nb) {
    return a && b && (a < b ? b - a < na : a - b < nb);
}
static u32 cng_create(const u64 *a, const CngProvider *p, const CngHash *source) {
    if (!p && (!source || source->finished))
        return NtBadHandle;
    if (!a[1] || (!a[2] && (u32)a[3]))
        return NtBadParameter;
    if ((p && (a[4] || (u32)a[5] || ((u32)a[6] & ~CngReusable))) || (!p && (u32)a[4]))
        return NtUnsupported;
    if (a[2] && (u32)a[3] < sizeof(Sha256))
        return CngShort;
    if (cng_overlap(a[1], 8, a[2], sizeof(Sha256)))
        return NtBadParameter;
    CngHash *slot = 0;
    for (unsigned i = 0; i < 16; ++i) {
        if (cng_overlap(a[2], sizeof(Sha256), cng_hashes[i].storage, sizeof(Sha256)))
            return NtBadParameter;
        if (!slot && !cng_hashes[i].handle)
            slot = &cng_hashes[i];
    }
    if (!slot || cng_serial == 0xffffffffu)
        return NtNoMemory;
    u8 *dest = access_at(a[1], 8, W);
    u8 *out = a[2] ? access_at(a[2], sizeof(Sha256), W) : 0;
    if (source)
        *slot = *source;
    else {
        slot->reusable = p->reusable | (u32)a[6];
        sha256_begin(&slot->state);
    }
    slot->storage = a[2];
    slot->handle = cng_handle();
    cng_publish(slot, out);
    encode(dest, 8, slot->handle);
    return 0;
}
static u32 cng_update(Sha256 *s, u64 ptr, u32 length) {
    if (length && !ptr)
        return NtBadParameter;
    if (length > CngAllowance - cng_spent)
        return CngQuota;
    if (length) {
        sha256_feed(s, access_at(ptr, length, R), length);
        cng_spent += length;
    }
    return 0;
}
static u32 cng_api(unsigned id, const u64 *a) {
    if (id == ApiProcessPrng) {
        // The documented ABI has no failure status. Never report
        // success with missing, repeated or partially filled bytes.
        if (!give_entropy(a[0], a[1]))
            fail("ProcessPrng random byte quota", a[1]);
        return 1;
    }
    if (id == ApiBCryptGenRandom) {
        // BCRYPT_USE_SYSTEM_PREFERRED_RNG requires a null provider.
        // BCRYPT_RNG_USE_ENTROPY_IN_BUFFER is ignored on Windows 11.
        u32 flags = a[3], bytes = a[2];
        if ((flags & ~3u) || ((flags & 2) && a[0]) || (bytes && !a[1]))
            return NtBadParameter;
        if (!(flags & 2))
            return !a[0] ? NtBadHandle : NtUnsupported;
        return give_entropy(a[1], bytes) ? 0 : CngQuota;
    }
    if (id == ApiBCryptOpenAlgorithmProvider)
        return cng_open(a);
    CngProvider *p = cng_provider(a[0]);
    CngHash *h = cng_hash(a[0]);
    switch (id) {
    case ApiBCryptCloseAlgorithmProvider:
        if (!p || p == &cng_builtin)
            return NtBadHandle;
        if ((u32)a[1])
            return NtBadParameter;
        *p = (CngProvider){0};
        return 0;
    case ApiBCryptGetProperty:
        return cng_property(a, p, h);
    case ApiBCryptCreateHash:
        return cng_create(a, p, 0);
    case ApiBCryptDuplicateHash:
        return cng_create(a, 0, h);
    case ApiBCryptHash: {
        if (!p)
            return NtBadHandle;
        if (a[1] || (u32)a[2])
            return NtUnsupported;
        if (!a[5] || (u32)a[6] != 32)
            return NtBadParameter;
        u8 *out = access_at(a[5], 32, W);
        Sha256 once;
        sha256_begin(&once);
        u32 error = cng_update(&once, a[3], a[4]);
        if (!error)
            sha256_end(&once, out);
        return error;
    }
    case ApiBCryptDestroyHash:
        if (!h)
            return NtBadHandle;
        if (h->storage)
            memset(access_at(h->storage, sizeof(Sha256), W), 0, sizeof(Sha256));
        *h = (CngHash){0};
        return 0;
    case ApiBCryptHashData:
    case ApiBCryptFinishHash: {
        if (!h || h->finished)
            return NtBadHandle;
        if ((u32)a[3])
            return NtBadParameter;
        u8 *storage = h->storage ? access_at(h->storage, sizeof(Sha256), W) : 0;
        if (id == ApiBCryptHashData) {
            u32 error = cng_update(&h->state, a[1], a[2]);
            if (error)
                return error;
        } else {
            if (!a[1] || (u32)a[2] != 32 || cng_overlap(a[1], 32, h->storage, sizeof(Sha256)))
                return NtBadParameter;
            sha256_end(&h->state, access_at(a[1], 32, W));
            if (h->reusable)
                sha256_begin(&h->state);
            else
                h->finished = 1;
        }
        cng_publish(h, storage);
        return 0;
    }
    default:
        return NtUnsupported;
    }
}
