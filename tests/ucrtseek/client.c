// A five-byte file with a large cursor. No data is written beyond byte 4.
#include "../ucrtdll/api.h"
API int _open(const char *, int, ...);
API int _write(int, const void *, D);
API int _lseek(int, int, int);
API Q _lseeki64(int, Q, int);
API int _tell(int);
API Q _telli64(int);
API int _filelength(int);
API Q _filelengthi64(int);
API int _eof(int);
API H _fdopen(int, const char *);
API int ftell(H);
API Q _ftelli64(H);
API int fclose(H);
API int remove(const char *);
API int *_errno(void);
API D *__doserrno(void);
static int fd;
static H stream;
static void reset(Q offset) {
    CHECK(_lseeki64(fd, offset, 0) == offset, 20);
    *_errno() = 0;
    *__doserrno() = 0;
}
static void observe(int result) {
    note(result);
    note(*_errno());
    note(*__doserrno());
    Q position = _telli64(fd);
    note((D)position);
    note(position >> 32);
}
static void check_position(Q offset) {
    reset(offset);
    observe(_filelength(fd));
    reset(offset);
    observe(_tell(fd));
    reset(offset);
    observe(ftell(stream));
    reset(offset);
    observe(_lseek(fd, 1, 1));
    reset(offset);
    observe(_eof(fd));
    reset(offset);
    note(_filelengthi64(fd) == 5);
    note(_ftelli64(stream) == offset);
    note(_telli64(fd) == offset);
}
void start(void) {
    const char *name = "cursor.dat";
    fd = _open(name, 0x8502, 0x180);
    CHECK(fd >= 0 && _write(fd, "12345", 5) == 5, 10);
    stream = _fdopen(fd, "r+b");
    CHECK(stream, 11);
    check_position(0x7fffffffull);
    check_position(0x80000000ull);
    check_position(0x100000013ull);
    reset(0x80000000ull);
    observe(_lseek(fd, -1, 1));
    CHECK(!_lseeki64(fd, 0, 0) && _filelengthi64(fd) == 5, 12);
    CHECK(!fclose(stream) && !remove(name), 13);
    finish();
}
