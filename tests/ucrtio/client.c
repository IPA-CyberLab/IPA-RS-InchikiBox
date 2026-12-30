// Built without a CRT startup object. All formatting, input, buffering
// and handle operations go through the two declared import libraries.
#include "../ucrtdll/api.h"
typedef __builtin_va_list Args;
API H __acrt_iob_func(D);
API int _fileno(H);
API H _get_osfhandle(int);
API int _setmode(int, int);
API int _read(int, void *, D);
API int _write(int, const void *, D);
API int __stdio_common_vfprintf(Q, H, const char *, H, Args);
API int __stdio_common_vsprintf(Q, char *, Q, const char *, H, Args);
API int feof(H);
API int ferror(H);
API void clearerr(H);
API int fflush(H);
API Q fread(void *, Q, Q, H);
API Q fwrite(const void *, Q, Q, H);
API int fgetc(H);
API int getc(H);
API int getchar(void);
API int ungetc(int, H);
API char *fgets(char *, int, H);
API int fputc(int, H);
API int putc(int, H);
API int putchar(int);
API int fputs(const char *, H);
API int puts(const char *);
API void _lock_file(H);
API void _unlock_file(H);
API const W *GetCommandLineW(void);
enum { Binary = 0x8000, Text = 0x4000 };
static int render(Q flags, char *buffer, Q n, const char *format, ...) {
    Args ap;
    __builtin_va_start(ap, format);
    int count = __stdio_common_vsprintf(flags, buffer, n, format, 0, ap);
    __builtin_va_end(ap);
    return count;
}
static int print(H stream, const char *format, ...) {
    Args ap;
    __builtin_va_start(ap, format);
    int count = __stdio_common_vfprintf(0, stream, format, 0, ap);
    __builtin_va_end(ap);
    return count;
}
static void input(H in) {
    Byte b[8];
    note(_setmode(0, Binary));
    for (int used = 0; used < 5;) {
        int n = _read(0, b + used, 5 - used);
        CHECK(n > 0 && n <= 5 - used, 11);
        used += n;
    }
    for (D i = 0; i < 5; i++)
        note(b[i]);
    note(_setmode(0, Text));
    note(fgetc(in));
    note(ungetc('B', in));
    note(getchar());
    note(getc(in));
    for (D i = 0; i < 2; i++) {
        for (D k = 0; k < 8; k++)
            b[k] = 0x55;
        note(fgets((char *)b, 8, in) == (char *)b);
        for (D k = 0; k < 5; k++)
            note(b[k]);
    }
    for (D k = 0; k < 8; k++)
        b[k] = 0x55;
    note(fread(b, 2, 3, in));
    for (D k = 0; k < 4; k++)
        note(b[k]);
    note(feof(in) != 0);
    note(ferror(in) != 0);
    note(fgetc(in));
    clearerr(in);
    note(feof(in) != 0);
    note(ferror(in) != 0);
    note(ungetc(0xfe, in));
    note(getc(in));
}
static void output(H out) {
    _lock_file(out);
    _lock_file(out);
    note(fputs("hello", out) >= 0);
    note(fputc(':', out));
    _unlock_file(out);
    note(putc(' ', out));
    note(puts("world") >= 0);
    note(putchar('['));
    note(print(out, "%+05d/%#x/%I64u/%.*s/%c/%%", -9, 26, 4294967298ull, 3, "bytes", 'Z'));
    note(fwrite("]\n6\n", 2, 2, out));
    _unlock_file(out);
    note(fflush(out));
    note(_setmode(1, Binary));
    note(_write(1, "\x00\n\x1a\xff", 4));
    note(_setmode(1, Text));
    note(_write(1, "!\n", 2));
    note(ferror(out) != 0);
}
static void memory(void) {
    char buf[6];
    note(render(2, 0, 0, "%02X-%d", 47, -5));
    for (D flags = 0; flags <= 2; flags++) {
        for (D n = 4; n <= 5; n++) {
            for (D i = 0; i < 6; i++)
                buf[i] = '!';
            note(render(flags, buf, n, "%02X-%d", 47, -5));
            for (D i = 0; i < 6; i++)
                note((Byte)buf[i]);
        }
    }
}
void start(void) {
    const W *cmd = GetCommandLineW();
    D len = 0;
    while (cmd[len])
        len++;
    W mode = len && cmd[len - 1] != '\"' ? cmd[len - 1] : 0;
    H in = __acrt_iob_func(0), out = __acrt_iob_func(1);
    if (mode == '!') {
        print(out, "reject before output %n", &len);
        ExitProcess(99);
    }
    if (mode == '+') {
        CHECK(_setmode(0, Binary) == Text && _setmode(1, Binary) == Text, 40);
        Byte bytes[19];
        int n;
        while ((n = _read(0, bytes, sizeof bytes)) > 0) {
            for (int i = 0; i < n; i++)
                bytes[i] ^= 0x55;
            CHECK(_write(1, bytes, n) == n, 41);
        }
        ExitProcess(n != 0);
    }
    CHECK(_fileno(in) == 0 && _fileno(out) == 1 && _fileno(__acrt_iob_func(2)) == 2, 12);
    CHECK(_get_osfhandle(1) == GetStdHandle(-11), 13);
    CHECK(in != out && in == __acrt_iob_func(0), 14);
    input(in);
    output(out);
    memory();
    finish();
}
