// The source and its copy together fill the largest ordinary volume.
// Read the union on each delivered phase, independently of the final contents.
#include "../copyphases/layout.h"
API int SetFilePointerEx(Q, Q, Q *, D);
enum { Length = 524288 };
static D trace, starts, finishes, first, initial, last, chunk, chunk_size, length, total, copied;
static D progress(const Notice *event, void *context) {
    CHECK(event && context == &trace, 1);
    if (event->type >= 1 && event->type <= 4) {
        trace = trace * 10 + event->type;
        const Q *p = event->progress.values;
        if (event->type == 3) {
            Q n;
            initial = GetFileSizeEx(event->progress.to, &n) ? (D)n : ~0u;
        } else if (event->type == 1) {
            if (!starts++)
                first = p[1];
        } else if (event->type == 2) {
            finishes++;
            chunk = p[0];
            chunk_size = p[1];
            length = p[2];
            last = p[3];
            total = p[4];
            copied = p[5];
        }
    }
    return 0;
}
void start(void) {
    const W *in = L"元.bin", *out_file = L"先.bin";
    Q file = CreateFileW(in, 0x40000000, 7, 0, 1, 128, 0);
    D n;
    CHECK(file != ~0ull && SetFilePointerEx(file, Length - 1, 0, 0) &&
              WriteFile(file, "*", 1, &n, 0) && n == 1 && CloseHandle(file),
          2);
    Params p = {sizeof p, 1, 0, progress, &trace};
    field(CopyFile2(in, out_file, &p));
    field(trace);
    field(initial);
    field(starts);
    field(first);
    field(finishes);
    field(chunk);
    field(chunk_size);
    field(length);
    field(last);
    field(total);
    field(copied);
    file = CreateFileW(out_file, 0x80000000, 7, 0, 3, 128, 0);
    unsigned char end[2];
    Q size;
    CHECK(file != ~0ull && GetFileSizeEx(file, &size) && size == Length &&
              SetFilePointerEx(file, Length - 2, 0, 0) && ReadFile(file, end, 2, &n, 0) && n == 2 &&
              !end[0] && end[1] == '*' && CloseHandle(file),
          3);
    CHECK(DeleteFileW(in) && DeleteFileW(out_file), 4);
    finish(0);
}
