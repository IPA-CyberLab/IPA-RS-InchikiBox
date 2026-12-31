// Private SYS. Exercise bounded tagged storage across AddDevice, START,
// file I/O and REMOVE. All memory in this test belongs to this session.
#define DriverEntry pad_init
#include "../pnp/pad.c"
#undef DriverEntry
API B *ExAllocatePool2(Q, Q, U);
API void ExFreePoolWithTag(void *, U);
API void ExFreePool(void *);
enum { NonPaged = 64, Paged = 256, Tag = 0x62616c49, Slots = 8 };
static B *data;
static U length(U i) {
    return i ? 1 + i * 35 : 256;
}
static U init_pool(Driver *driver, Device *pdo) {
    B *blocks[Slots];
    if (ExAllocatePool2(NonPaged, 8, 0) || ExAllocatePool2(Paged, 0, Tag) ||
        ExAllocatePool2(NonPaged | Paged, 4, Tag) ||
        ExAllocatePool2(NonPaged, (1ull << 32) + 1, Tag) || ExAllocatePool2(Paged, 257, Tag))
        return 0xc2000001;
    for (U i = 0; i < Slots; ++i) {
        B *b = ExAllocatePool2(i & 1 ? Paged : NonPaged, length(i), Tag + i);
        if (!b || ((Q)b & 15))
            return 0xc2000002;
        blocks[i] = b;
        for (U j = 0; j < length(i); ++j) {
            if (b[j])
                return 0xc2000003;
            b[j] = (B)(i + j + 1);
        }
    }
    if (ExAllocatePool2(NonPaged, 1, Tag))
        return 0xc2000004;
    for (U i = 0; i < Slots; ++i)
        for (U j = 0; j < length(i); ++j)
            if (blocks[i][j] != (B)(i + j + 1))
                return 0xc2000005;
    ExFreePoolWithTag(blocks[0], Tag);
    data = ExAllocatePool2(NonPaged, 256, Tag);
    if (!data)
        return 0xc2000006;
    for (U j = 0; j < 256; ++j) {
        if (data[j])
            return 0xc2000007;
        data[j] = (B)(255 - j);
    }
    for (U i = Slots - 1; i; --i) {
        if (i & 1)
            ExFreePool(blocks[i]);
        else
            ExFreePoolWithTag(blocks[i], Tag + i);
    }
    return add(driver, pdo);
}
static U check_pool(Device *d, Irp *r) {
    for (U j = 0; j < 256; ++j)
        if (!data || data[j] != (B)(255 - j))
            return finish(r, 0xc2000008, 0);
    return plug(d, r);
}
static void cleanup_pool(Driver *driver) {
    ExFreePoolWithTag(data, Tag);
    data = 0;
    unload(driver);
}
U DriverEntry(Driver *driver, Unicode *path) {
    U status = pad_init(driver, path);
    if (!status) {
        driver->extension->add = init_pool;
        driver->dispatch[27] = check_pool;
        driver->unload = cleanup_pool;
    }
    return status;
}
