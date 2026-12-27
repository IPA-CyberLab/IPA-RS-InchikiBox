#include "../imgpath/api.h"
API H CreateEventW(H, int, int, const W *);
API int DuplicateHandle(H, H, H, H *, U, int, U);
API int CreatePipe(H *, H *, H, U);
void start(void) {
    H me = GetCurrentProcess(), copy, read, write;
    H warm = CreateEventW(0, 0, 0, 0);
    CHECK(warm && CloseHandle(warm), 1);
    U value = 0x51515151;
    OBS(!!GetProcessHandleCount(me, &value));
    note(value > 0 && value != 0x51515151);
    U base = handles();
    H first = CreateEventW(0, 0, 0, 0);
    CHECK(first, 2);
    note(handles() == base + 1);
    CHECK(DuplicateHandle(me, first, me, &copy, 0, 0, 2), 3);
    note(copy != first);
    note(handles() == base + 2);
    CHECK(CloseHandle(first), 4);
    note(handles() == base + 1);
    CHECK(CreatePipe(&read, &write, 0, 0), 5);
    note(handles() == base + 3);
    CHECK(CloseHandle(read) && CloseHandle(copy), 6);
    note(handles() == base + 1);
    value = 0x51515151;
    OBS(!!GetProcessHandleCount(write, &value));
    note(value == 0x51515151);
    OBS(!!GetProcessHandleCount(0, &value));
    note(value == 0x51515151);
    CHECK(CloseHandle(write), 7);
    note(handles() == base);
    done();
}
