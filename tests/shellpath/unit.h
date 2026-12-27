#include "../../src/shell.h"
#define TASK(id, ...) task_api(ApiCoTaskMem##id, (u64[]){__VA_ARGS__})
#define PATH_API(id, ...) shell_api(ApiSH##id, (u64[]){__VA_ARGS__})
#define PATH_TEXT(str) memcpy(access_at(NAME, sizeof(str), W), str, sizeof(str))
static void test_shell(void) {
    // Exhaust only the guest budget. A failed resize must retain the old
    // contents, and HeapFree cannot dispose of a COM allocation.
    unsigned blocks_before = block_count, used = heaps[0].used;
    u64 original = TASK(Alloc, 32), guard = TASK(Alloc, 16);
    CHECK(original && guard && original != guard);
    save(original, 8, 0x11aa22bb);
    CHECK(!TASK(Realloc, original, HeapBytes));
    CHECK(load(original, 8) == 0x11aa22bb);
    CHECK(!heap_api(ApiHeapFree, (u64[]){PROCESS_HEAP, 0, original}));
    CHECK(by_handle(original)->kind == TaskAllocation);
    u64 resized = TASK(Realloc, original, 4096);
    CHECK(resized && resized != original && load(resized, 8) == 0x11aa22bb);
    TASK(Free, resized);
    TASK(Free, guard);
    CHECK(!TASK(Alloc, ~0ul));
    CHECK(block_count == blocks_before && heaps[0].used == used);
    const u8 get_documents[] = {0xd0, 0x9a, 0xd3, 0xfd, 0x8f, 0x23, 0xaf, 0x46,
                                0xad, 0xb4, 0x6c, 0x85, 0x48, 0x03, 0x69, 0xc7};
    memcpy(access_at(NAME, 16, W), get_documents, 16);
    save(OUTPUT, 8, ~0ul);
    CHECK(PATH_API(GetKnownFolderPath, NAME, 0, 0, OUTPUT) == 0x80070002u);
    CHECK(!load(OUTPUT, 8) && !file_count);
    CHECK(PATH_API(GetKnownFolderPath, NAME, 0x20000, 0, OUTPUT) == 0x80070057u);
    CHECK(!load(OUTPUT, 8) && !file_count);
    u64 fill = TASK(Alloc, HeapBytes - used);
    CHECK(fill);
    CHECK(PATH_API(GetKnownFolderPath, NAME, 0x4000, 0, OUTPUT) == 0x8007000eu);
    CHECK(!load(OUTPUT, 8) && !file_count);
    TASK(Free, fill);
    CHECK(!PATH_API(GetKnownFolderPath, NAME, 0x4000, 0, OUTPUT));
    u64 path = load(OUTPUT, 8);
    const u16 expected[] = u"C:\\Inchiki\\Documents";
    CHECK(path && by_handle(path)->size == sizeof expected);
    for (unsigned i = 0; i < sizeof expected; i += 2)
        CHECK(load(path + i, 2) == expected[i / 2]);
    CHECK(!file_count);
    TASK(Free, path);
    // Reject the entire string before creating even a valid leading component.
    PATH_TEXT(u"C:\\Inchiki\\safe\\..\\..\\other");
    CHECK(PATH_API(CreateDirectoryExW, 0, NAME, 0) == 5);
    PATH_TEXT(u"C:\\Inchiki\\safe\\bad*leaf");
    CHECK(PATH_API(CreateDirectoryExW, 0, NAME, 0) == 123);
    PATH_TEXT(u"D:\\safe");
    CHECK(PATH_API(CreateDirectoryExW, 0, NAME, 0) == 15);
    PATH_TEXT(u"C:\\Inchiki\\safe");
    save(VALUE, 4, 24);
    save(VALUE + 8, 8, OUTPUT);
    CHECK(PATH_API(CreateDirectoryExW, 0, NAME, VALUE) == 50);
    CHECK(!file_count && block_count == blocks_before && heaps[0].used == used);
}
#undef TASK
#undef PATH_API
#undef PATH_TEXT
