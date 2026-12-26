#include "../src/linux.h"
#include "../src/bytes.h"
#include "../src/session.h"
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            quit(__LINE__);                                                                        \
    } while (0)
void boot(void) {
    static const u8 known[] = {1, 2, 3};
    approved.name.ch[0] = 'a';
    approved.owner = 2;
    approved.reference = known;
    approved.bytes = sizeof known;
    CHECK(pin_image(0) == 5 && pin_image(1) == 2);
    file_count = 2;
    files[0].name.ch[0] = 'z';
    files[1] = (MemoryFile){.name = approved.name};
    CHECK(resize_contents(files + 1, 3));
    encode(files[1].bytes, 3, 0x040201);
    CHECK(pin_image(1) == 193);
    files[1].bytes[2] = 3;
    Message open = {.op = OpenDisk, .n = 2, .data = {'a'}, .a = 2, .b = 7, .c = 3};
    object_request(0, &open);
    CHECK(lookup(0, open.value) && pin_image(1) == 32);
    release(lookup(0, open.value));
    CHECK(!pin_image(1));
    remove_disk(&files[0]);
    CHECK(file_count == 1 && files[0].image_owner == 2);
    Message remove = {.op = DeleteDisk, .n = 2, .data = {'a'}};
    CHECK(disk_path_operation(&remove) == 32);
    Message write = {.op = OpenDisk, .n = 2, .data = {'a'}, .a = 2, .c = 2};
    object_request(0, &write);
    CHECK(write.error == 32 && files[0].length == 3);
    Message copy = {.op = CopyDisk, .n = 4, .a = 2, .data = {'a', 0, 'b', 0}};
    CHECK(!disk_path_operation(&copy) && file_count == 2 && !files[1].image_owner);
    Message load = {.op = ReadImage, .n = FileBytes};
    read_image(0, &load);
    CHECK(load.error == 5 && !load.n);
    load = (Message){.op = ReadImage, .n = FileBytes};
    read_image(1, &load);
    CHECK(load.value && load.n == 3 && load.data[2] == 3);
    read_image(1, &load);
    CHECK(load.error == 5 && !load.n);
    release_all(1);
    CHECK(!disk_path_operation(&remove));
    quit(0);
}
