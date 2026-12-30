// The default visit records only outcomes and file bytes. Additional
// visits exercise two processes and independently reopened state images.
#include "../ucrtdll/api.h"
API const W *GetCommandLineW(void);
API H CreateEventW(H, int, int, const W *);
API int SetEvent(H);
API D WaitForSingleObject(H, D);
API int CloseHandle(H);
API H fopen(const char *, const char *);
API H _wfopen(const W *, const W *);
API int fopen_s(H *, const char *, const char *);
API int _wfopen_s(H *, const W *, const W *);
API H _fsopen(const char *, const char *, int);
API H _wfsopen(const W *, const W *, int);
API int _open(const char *, int, ...);
API int _wopen(const W *, int, ...);
API int _sopen(const char *, int, int, ...);
API int _wsopen(const W *, int, int, ...);
API int _sopen_s(int *, const char *, int, int, int);
API int _wsopen_s(int *, const W *, int, int, int);
API H _fdopen(int, const char *);
API H _wfdopen(int, const W *);
API int _close(int);
API int fclose(H);
API int _commit(int);
API int _lseek(int, int, int);
API Q _lseeki64(int, Q, int);
API int _tell(int);
API Q _telli64(int);
API int _filelength(int);
API Q _filelengthi64(int);
API int _eof(int);
API int fseek(H, int, int);
API int _fseeki64(H, Q, int);
API int ftell(H);
API Q _ftelli64(H);
API int fgetpos(H, Q *);
API int fsetpos(H, const Q *);
API void rewind(H);
API int remove(const char *);
API int _wremove(const W *);
API int rename(const char *, const char *);
API int _wrename(const W *, const W *);
API int _set_fmode(int);
API int _get_fmode(int *);
API int _fileno(H);
API int _write(int, const void *, D);
API int _read(int, void *, D);
API Q fwrite(const void *, Q, Q, H);
API Q fread(void *, Q, Q, H);
API int fgetc(H);
API int feof(H);
API int fflush(H);
API int fputs(const char *, H);
API int *_errno(void);
API D *__doserrno(void);
static const W name[] = L"文書.dat", temp[] = L"文書.tmp";
static const Byte data[] = {'A', 'B', 'C', '\r', '\n', 'Q', 26, 'r'};
enum {
    Binary = 0x8000,
    Text = 0x4000,
    Deny = 0x10,
    Share = 0x40,
    Write = 1,
    ReadWrite = 2,
    Create = 0x100,
    Truncate = 0x200,
    Exclusive = 0x400
};
static int same(const void *p, const void *q, D n) {
    const Byte *s = p, *t = q;
    for (D i = 0; i < n; i++)
        if (s[i] != t[i])
            return 0;
    return 1;
}
static void write_doc(void) {
    H f = 0;
    CHECK(!_wfopen_s(&f, temp, L"wxb") && f, 50);
    CHECK(fwrite(data, 2, 4, f) == 4, 51);
    CHECK(!fflush(f) && !_commit(_fileno(f)) && !fclose(f), 52);
    CHECK(!_wrename(temp, name), 53);
}
static void read_doc(void) {
    H f = 0;
    Byte b[9];
    CHECK(!_wfopen_s(&f, name, L"rb") && f, 54);
    CHECK(fread(b, 1, sizeof b, f) == 8 && same(b, data, 8) && feof(f), 55);
    CHECK(!fclose(f), 56);
}
static void missing(void) {
    H f = (H)1;
    CHECK(_wfopen_s(&f, name, L"rb") == 2 && !f && *_errno() == 2 && *__doserrno() == 2, 57);
}
static void pair(int writer) {
    H opened = CreateEventW(0, 1, 0, L"document-open");
    H tried = CreateEventW(0, 1, 0, L"document-share");
    H closed = CreateEventW(0, 1, 0, L"document-ready");
    CHECK(opened && tried && closed, 60);
    if (writer) {
        H f = _wfsopen(name, L"wb", Deny);
        CHECK(f && fwrite(data, 1, 8, f) == 8 && !fflush(f) && SetEvent(opened), 61);
        CHECK(WaitForSingleObject(tried, 5000) == 0, 62);
        CHECK(!fclose(f) && SetEvent(closed), 63);
    } else {
        CHECK(WaitForSingleObject(opened, 5000) == 0, 64);
        CHECK(!_wfopen(name, L"rb") && *_errno() == 13 && *__doserrno() == 32, 65);
        CHECK(SetEvent(tried) && WaitForSingleObject(closed, 5000) == 0, 66);
        read_doc();
    }
    CHECK(CloseHandle(opened) && CloseHandle(tried) && CloseHandle(closed), 67);
}
static void positions(void) {
    H f = _wfopen(name, L"w+b");
    CHECK(f, 1);
    note(fwrite(data, 2, 4, f));
    note(fflush(f));
    note(ftell(f));
    note(_filelength(_fileno(f)));
    note(fseek(f, 0, 0));
    note(fgetc(f));
    note(ftell(f));
    Q pos = 0;
    note(fgetpos(f, &pos));
    note((D)pos);
    note(fseek(f, 1, 1));
    note(fgetc(f));
    note((D)_ftelli64(f));
    note(fsetpos(f, &pos));
    note(fgetc(f));
    note(_fseeki64(f, (Q)-2, 2));
    note(fgetc(f));
    note(fgetc(f));
    note(fgetc(f));
    note(feof(f) != 0);
    rewind(f);
    note(feof(f) != 0);
    note(ftell(f));
    Byte got[16];
    note(fread(got, 2, 5, f));
    note(same(got, data, 8));
    note(feof(f) != 0);
    note(fseek(f, 3, 0));
    note(fseek(f, -9, 1) < 0);
    note(ftell(f));
    note(fclose(f));
    H a = _wfopen(name, L"ab");
    CHECK(a, 2);
    note(fseek(a, 0, 0));
    note(fwrite("XY", 1, 2, a));
    note(fclose(a));
    int fd = _wopen(name, Binary);
    CHECK(fd >= 0, 3);
    note((D)_filelengthi64(fd));
    note(_lseek(fd, -2, 2));
    note(_tell(fd));
    note(_eof(fd));
    note(_read(fd, got, 2));
    note(got[0]);
    note(got[1]);
    note(_eof(fd));
    Q big = 4294967315ull;
    note(_lseeki64(fd, big, 0) == big);
    note(_telli64(fd) == big);
    note(_filelength(fd));
    note(_close(fd));
    note(_wremove(name));
}
static void changes(void) {
    const char path[] = "a.dat", dest[] = "b.dat";
    int mode = 0, fd = -1;
    H file = 0;
    note(_set_fmode(Text));
    note(_get_fmode(&mode));
    note(mode);
    CHECK(!fopen_s(&file, path, "w") && file, 10);
    note(fputs("1\n2", file) >= 0);
    note(fflush(file));
    note(_commit(_fileno(file)));
    note(_filelength(_fileno(file)));
    note(fclose(file));
    H denied = _fsopen(path, "rb", Deny);
    CHECK(denied, 11);
    note(!fopen(path, "wb"));
    note(*_errno());
    note(*__doserrno());
    note(fclose(denied));
    H r = fopen(path, "rb");
    CHECK(r, 12);
    Byte got[8];
    note(fread(got, 1, 8, r));
    note(same(got, "1\r\n2", 4));
    note(fclose(r));
    note(rename(path, dest));
    note(_open(dest, Write | Binary | Create | Exclusive, 0x180) == -1);
    note(*_errno());
    note(_sopen_s(&fd, dest, Binary, Share, 0));
    CHECK(fd >= 0, 13);
    H t = _fdopen(fd, "rb");
    CHECK(t, 14);
    note(fgetc(t));
    note(fclose(t));
    int other = _sopen(dest, Binary | ReadWrite, Share);
    CHECK(other >= 0, 15);
    note(_write(other, "ABC", 3));
    note(_close(other));
    note(remove(dest));
    int w = _wsopen(temp, Write | Create | Truncate | Binary, Share, 0x180);
    CHECK(w >= 0, 16);
    note(_write(w, "123", 3));
    note(_close(w));
    note(_wsopen_s(&fd, temp, Binary, Share, 0));
    CHECK(fd >= 0, 17);
    t = _wfdopen(fd, L"rb");
    CHECK(t, 18);
    note(fgetc(t));
    note(fclose(t));
    note(_wrename(temp, name));
    note(_wremove(name));
    file = (H)1;
    note(_wfopen_s(&file, name, L"rb"));
    note(file == 0);
    note(*_errno());
    note(*__doserrno());
}
static void table(void) {
    H all[32];
    for (int i = 0; i < 29; i++) {
        all[i] = _wfopen(name, L"ab");
        CHECK(all[i] && _fileno(all[i]) == i + 3, 70);
    }
    CHECK(!_wfopen(name, L"wb") && *_errno() == 24, 71);
    CHECK(!fclose(all[8]), 72);
    all[8] = _wfopen(name, L"rb");
    CHECK(all[8] && _fileno(all[8]) == 11, 73);
    for (int i = 0; i < 29; i++)
        CHECK(!fclose(all[i]), 74);
    CHECK(!_wremove(name), 75);
}
void start(void) {
    const W *s = GetCommandLineW();
    D n = 0;
    while (s[n])
        n++;
    W mode = n >= 2 && s[n - 2] == ' ' ? s[n - 1] : 0;
    switch (mode) {
    case 'W':
        write_doc();
        break;
    case 'R':
        read_doc();
        break;
    case 'E':
        missing();
        break;
    case 'X':
        table();
        break;
    case '1':
    case '2':
        pair(mode == '1');
        break;
    default:
        positions();
        changes();
        finish();
    }
    ExitProcess(0);
}
