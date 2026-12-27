// Mix a classic file opener with calls imported via API sets.
#include "../classes/api.h"
API int SetFilePointerEx(H, Word, Word *, U);
API int GetFileSizeEx(H, Word *);
API int DeleteFileW(const W *);
static const W name[] = L"委託.txt", text[] = L"予定表\r\n午後";
void start(void) {
    H doc = CreateFileW(name, 0xc0000000u, 0, 0, 1, 128, 0);
    CHECK(doc != (H)~0ull, 11);
    U count;
    Word size, position;
    CHECK(WriteFile(doc, text, sizeof text, &count, 0), 12);
    note(count);
    CHECK(GetFileSizeEx(doc, &size), 13);
    both(size);
    CHECK(SetFilePointerEx(doc, 2, &position, 0), 14);
    both(position);
    W copy[COUNT(text)];
    CHECK(ReadFile(doc, copy, sizeof copy, &count, 0), 15);
    note(count);
    CHECK(count + 2 == sizeof text, 16);
    for (U i = 0; i < count / 2; ++i)
        note(copy[i]);
    note(CloseHandle(doc));
    note(DeleteFileW(name));
    done();
}
