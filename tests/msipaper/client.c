// A product card, driven by the installer catalog and an actual shell link.
// The peer is the original notes PE read from the session's private archive.
#define HOME_TITLE L"アプリ"
#include "../appdesk/api.h"
#include "../appdesk/linkapi.h"
API U MsiEnumProductsW(U, W *);
API U MsiGetProductInfoW(const W *, const W *, W *, U *);
API int MsiQueryProductStateW(const W *);

enum { App = Home, Y = 16, Width = 228, Height = 352 };
#define X (tall ? 330 : 14)
static const W entry[] = LINK_ROOT L"Programs\\メモ帳.lnk";
static H process, wake;
static W title[20], version[18], caption[24], file[24], size_text[9];
static const W *arch;
static int valid, visible, problem;
static const U navy = 0x18344a, ink = 0x162f40, green = 0x105e52, paper = 0xfffdf8;

static U word(const unsigned char *p) {
    return p[0] | ((U)p[1] << 8);
}
static int inspect(const W *name) {
    H h = CreateFileW(name, 0x80000000, 1, 0, 3, 0, 0);
    if (h == (H) ~(Word)0)
        return 0;
    Word bytes;
    unsigned char header[512];
    U got;
    int ok = GetFileSizeEx(h, &bytes) && ReadFile(h, header, sizeof header, &got, 0);
    if (!CloseHandle(h) || !ok || bytes > 999999 || got != sizeof header || word(header) != 0x5a4d)
        return 0;
    U offset = word(header + 60);
    if (word(header + 62) || offset > sizeof(header) - 6 || word(header + offset) != 0x4550 ||
        word(header + offset + 2))
        return 0;
    U machine = word(header + offset + 4);
    if (machine != 0x8664 && machine != 0xaa64)
        return 0;
    arch = machine == 0x8664 ? L"x64" : L"ARM64";
    U places = 1;
    for (Word v = bytes; v >= 10; v /= 10)
        places++;
    digits(size_text, (U)bytes, places);
    size_text[places] = ' ';
    size_text[places + 1] = 'B';
    size_text[places + 2] = 0;
    return 1;
}
#ifdef LINK_PICTURE
API U ExtractIconExW(const W *, int, H *, H *, U);
API int DestroyIcon(H);
API int DrawIconEx(H, int, int, H, int, int, U, H, U);
static H image;
static void clear_picture(void) {
    if (image)
        CHECK(DestroyIcon(image), 30);
    image = 0;
}
static int read_picture(DeskLink *link) {
    W location[260];
    int index;
    return !link->v->icon(link, location, COUNT(location), &index) && location[0] &&
           ExtractIconExW(location, index, &image, 0, 1) == 1 && image;
}
#endif
static int read_entry(void) {
    static const DeskId cls = {0x21401, 0x46000000000000c0ull},
                        wide_id = {0x214f9, 0x46000000000000c0ull},
                        file_id = {0x10b, 0x46000000000000c0ull};
    DeskLink *link;
    DeskFile *f;
    if (CoCreateInstance(&cls, 0, 1, &wide_id, &link))
        return 0;
    int ok = 0;
    if (!link->v->query(link, &file_id, &f)) {
        W path[260];
        if (!f->v->load(f, entry, 0) && !link->v->path(link, path, COUNT(path), 0, 0) &&
            !link->v->description(link, caption, COUNT(caption)) && *caption &&
            length(caption) <= 11 && inspect(path)) {
            const W *leaf = path;
            for (const W *p = path; *p; p++)
                if (*p == '\\')
                    leaf = p + 1;
            if (*leaf && length(leaf) <= 11) {
                U i = 0;
                do {
                    file[i] = leaf[i];
                } while (leaf[i++]);
#ifdef LINK_PICTURE
                ok = read_picture(link);
#else
                ok = 1;
#endif
            }
        }
        f->v->release(f);
    }
    CHECK(!link->v->release(link), 28);
    return ok;
}
static int load(void) {
#ifdef LINK_PICTURE
    clear_picture();
#endif
    W key[39];
    U n = COUNT(title), v = COUNT(version);
    if (MsiEnumProductsW(0, key) || MsiQueryProductStateW(key) != 5 ||
        MsiGetProductInfoW(key, L"ProductName", title, &n) || !n || n > 8 ||
        MsiGetProductInfoW(key, L"VersionString", version, &v) || !v || v > 12)
        return 0;
    return read_entry();
}

static void notebook(H dc, int x, int y) {
#ifdef LINK_PICTURE
    CHECK(DrawIconEx(dc, x + 3, y + 5, image, 32, 32, 0, 0, 3), 31);
#else
    block(dc, x + 5, y + 4, 38, 42, 0x9dd3c4);
    block(dc, x, y, 39, 42, green);
    block(dc, x + 6, y + 4, 29, 34, paper);
    for (int j = 0; j < 3; j++) {
        block(dc, x - 2, y + 9 + j * 11, 7, 3, 0xf6b55e);
        block(dc, x + 11, y + 10 + j * 7, j == 2 ? 11 : 19, 2, 0x44877c);
    }
    block(dc, x + 27, y + 29, 5, 9, 0xf6b55e);
#endif
}
static void paint(H dc, Rect r) {
    int x = (r.right - 212) / 2, y = (r.bottom - 313) / 2;
    block(dc, 0, 0, r.right, r.bottom, navy);
    text(dc, x + 14, y + 13, L"InchikiBox", paper);
    text(dc, x + 150, y + 13, ARCH, 0x99e7d4);
    block(dc, x + 8, y + 42, 196, 184, paper);
    block(dc, x + 8, y + 42, 196, 4, 0xf6ba69);
    if (valid) {
        notebook(dc, x + 24, y + 61);
        text(dc, x + 78, y + 63, title, ink);
        text(dc, x + 78, y + 87, version, 0x516876);
        text(dc, x + 21, y + 124, caption, green);
        block(dc, x + 20, y + 153, 172, 1, 0xcddeda);
        text(dc, x + 21, y + 166, file, ink);
        text(dc, x + 21, y + 192, arch, green);
        text(dc, x + 107, y + 192, size_text, 0x516876);
    } else {
        text(dc, x + 26, y + 88, L"アプリが見つかりません", 0x9b3f32);
        text(dc, x + 26, y + 130, L"F5 で再読込", ink);
    }
    block(dc, x + 8, y + 236, 196, 40, pressed ? 0xf6ba69 : valid ? 0x98e1cc : 0xb9c3c7);
    text(dc, x + 24, y + 248,
         problem   ? L"起動できません"
         : !valid  ? L"再読込"
         : visible ? L"前面に表示"
                   : L"開く",
         ink);
    if (valid && !problem)
        text(dc, x + 143, y + 248, L"Enter", ink);
    text(dc, x + 11, y + 289, L"F5 更新", 0xc9e7ed);
    text(dc, x + 126, y + 289, L"Esc 終了", 0xc9e7ed);
}
static int hit(int x, int y) {
    Rect r = area();
    return contains(x, y, (r.right - 212) / 2 + 8, (r.bottom - 313) / 2 + 236, 196, 40);
}
static void choose(int action) {
    if (!action)
        return;
    problem = 0;
    if (!valid) {
        valid = load();
        return;
    }
    if (process) {
        CHECK(SetEvent(wake), 21);
        return;
    }
    DeskOpen request = {.size = sizeof request, .mask = 0x540, .file = entry, .show = 1};
    if (!ShellExecuteExW(&request) || !request.process)
        problem = 1;
    else
        process = request.process;
}
static int shortcut(Word key, int ctrl) {
    if (ctrl)
        return 0;
    if (key == 116) {
        valid = load();
        problem = 0;
    } else if (key == 13 || key == 32)
        choose(1);
    else
        return 0;
    return 1;
}
static int custom(U event, Word w, Word l) {
    if ((event != Arrived && event != Departed) || w != Paper || !process)
        return 0;
    H peer = FindWindowW(classes[Paper], 0);
    if (event == Arrived && peer && peer == (H)l) {
        visible = 1;
        SetForegroundWindow(peer);
    } else if (event == Departed && !peer) {
        visible = 0;
        if (!IsIconic(window))
            SetForegroundWindow(window);
    }
    refresh();
    return 1;
}
static void setup(void) {
    CHECK(!CoInitializeEx(0, 2), 22);
    valid = load();
    wake = CreateEventW(0, 0, 0, events[Paper]);
    CHECK(wake, 23);
}
static void finish(void) {
#ifdef LINK_PICTURE
    clear_picture();
#endif
    if (process) {
        U code;
        CHECK(!WaitForSingleObject(process, 4000) && GetExitCodeProcess(process, &code) &&
                  CloseHandle(process),
              24);
        if (code)
            ExitProcess(code);
    }
    CHECK(CloseHandle(wake), 25);
    CoUninitialize();
}
#include "../appdesk/loop.h"
