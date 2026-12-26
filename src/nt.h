// Three standard stream objects. Slots outlive CloseHandle and
// are never recycled. Last error belongs to the single guest thread.
enum { InvalidHandle = 6, AccessDenied = 5, BrokenPipe = 109 };
typedef struct {
    int open, readable;
} Stream;
static Stream streams[] = {{1, 1}, {1, 0}, {1, 0}};
static u64 standard[3] = {4, 8, 12};
static u32 last_error;
static int error(u32 code) {
    last_error = code;
    return 0;
}
static int slot(u64 h) {
    if (h < 4 || h > 12 || h % 4 || !streams[h / 4 - 1].open)
        return -1;
    return h / 4 - 1;
}
static int close_handle(u64 h) {
    int i = slot(h);
    if (i < 0)
        return error(InvalidHandle);
    streams[i].open = 0;
    return 1;
}
static int check_stream(u64 h, int read) {
    int i = slot(h);
    if (i < 0)
        return error(InvalidHandle);
    if (streams[i].readable != read)
        return error(AccessDenied);
    return 1;
}
