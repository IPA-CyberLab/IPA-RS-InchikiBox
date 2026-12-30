// Win64 programs can use the common-dialog API without linking any
// Windows startup code. The timer drives only this process's own UI.
#include "../ucrtdll/api.h"
typedef struct {
    D size;
    H owner, instance;
    const void *filter;
    H custom;
    D max_custom, index;
    H name;
    D capacity;
    H leaf;
    D maximum;
    const void *initial, *caption;
    D flags;
    W offset, extension;
    const void *defext;
    Q data;
    H hook, resource, reserved;
    D zero, extra;
} FileArgs;
_Static_assert(sizeof(FileArgs) == 152 && __builtin_offsetof(FileArgs, offset) == 100 &&
                   __builtin_offsetof(FileArgs, defext) == 104,
               "Win64 OPENFILENAME");
API int GetOpenFileNameW(FileArgs *);
API int GetOpenFileNameA(FileArgs *);
API int GetSaveFileNameW(FileArgs *);
API int GetSaveFileNameA(FileArgs *);
API D CommDlgExtendedError(void);
API H GetActiveWindow(void);
API H GetFocus(void);
API H GetDlgItem(H, int);
API int GetDlgCtrlID(H);
API int GetWindowTextW(H, W *, int);
API int IsWindow(H);
API int IsWindowVisible(H);
API int SetWindowTextW(H, const W *);
API int PostMessageW(H, D, Q, Q);
API Q SendMessageW(H, D, Q, Q);
API int KillTimer(H, Q);
API Q SetTimer(H, Q, D, void (*)(H, D, Q, D));
API int MessageBoxW(H, const W *, const W *, D);
API const W *GetCommandLineW(void);
API int CreateDirectoryW(const W *, void *);
API int RemoveDirectoryW(const W *);
API D GetCurrentDirectoryW(D, W *);
API int SetCurrentDirectoryW(const W *);
API H _wfopen(const W *, const W *);
API Q fread(H, Q, Q, H);
API Q fwrite(const void *, Q, Q, H);
API int fclose(H);
API int _wremove(const W *);
static FileArgs args;
static W path[152], leaf[64], buf[152], current[128];
static const W filter[] = L"文書 (*.txt;*.ibq)\0*.txt;*.ibq\0データ (*.dat)\0*.dat\0";
static const W root[] = L"C:\\Inchiki";
static const W message[] = L"午後三時に会議";
static const W default_name[] = L"日記";
static const W title[] = L"文書の保存と読込";
static const W document[] = L"C:\\Inchiki\\日記.txt";
static const W other[] = L"C:\\Inchiki\\資料\\会議.txt";
static const char ansi_name[] = "C:\\Inchiki\\\x93\xfa\x96\x7b.dat";
enum {
    IdEdit = 0x480,
    IdList = 0x460,
    IdType = 0x470,
    Status = 0x441,
    Overwrite = 2,
    Keep = 8,
    MustExist = 0x1000,
    Basic = 0x90804,
    Save = 1,
    Open,
    Folder,
    Cancel,
    Small,
    Replace,
    Ansi,
    Missing,
    AnsiOpen,
    Initial
};
static H modal;
static D action, visits;
static Q alarm;
static D length(const W *p) {
    D n = 0;
    while (p[n])
        n++;
    return n;
}
static int same(const W *a, const W *b) {
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}
static int equal_bytes(const void *p, const void *q, D n) {
    const Byte *a = p, *b = q;
    for (D i = 0; i < n; i++)
        if (a[i] != b[i])
            return 0;
    return 1;
}
static void copy(W *dest, const W *text) {
    while ((*dest++ = *text++)) {
    }
}
static void setup(void) {
    for (D i = 0; i < sizeof args; i++)
        ((volatile Byte *)&args)[i] = 0;
    path[0] = leaf[0] = 0;
    args.size = sizeof args;
    args.filter = filter;
    args.index = 1;
    args.name = path;
    args.capacity = COUNT(path);
    args.leaf = leaf;
    args.maximum = COUNT(leaf);
    args.flags = Basic | Keep;
    args.defext = L"txt";
    args.caption = title;
}
static void save(const W *name, const W *text, const W *mode) {
    H file = _wfopen(name, mode);
    CHECK(file, 10);
    D n = length(text);
    CHECK(fwrite(text, 2, n, file) == n && !fclose(file), 11);
}
static void open_note(const W *name) {
    H file = _wfopen(name, L"rb");
    CHECK(file, 12);
    Q size = fread(buf, 2, COUNT(buf) - 1, file);
    CHECK(!fclose(file) && size < COUNT(buf), 13);
    buf[size] = 0;
}
static void take(H h, H list, const W *name, D code) {
    int at = (int)SendMessageW(list, 0x1a2, ~0ull, (Q)name);
    CHECK(at >= 0, 26);
    CHECK(SendMessageW(list, 0x186, at, 0) == (Q)at, 27);
    SendMessageW(h, 273, IdList | (code << 16), (Q)list);
}
static void submit(H h) {
    H ok = GetDlgItem(h, 1);
    CHECK(ok, 28);
    SendMessageW(ok, 0xf5, 0, 0);
}
static void drive(H origin, D m, Q id, D tick) {
    (void)tick;
    CHECK(!origin && m == 275 && id == alarm, 20);
    H h = GetActiveWindow();
    if (!h || !IsWindowVisible(h))
        return;
    CHECK(++visits == 1, 21);
    modal = h;
    H edit = GetDlgItem(h, IdEdit), list = GetDlgItem(h, IdList), filterbox = GetDlgItem(h, IdType);
    CHECK(edit && list && filterbox, 22);
    CHECK(GetWindowTextW(h, buf, COUNT(buf)) && same(buf, title), 23);
    note(GetDlgCtrlID(GetFocus()));
    note((D)SendMessageW(list, 0x18b, 0, 0));
    if (action == Cancel) {
        CHECK(PostMessageW(edit, 256, 27, 1), 24);
        return;
    }
    if (action == Open) {
        CHECK((int)SendMessageW(list, 0x1a2, ~0ull, (Q)L"日記.txt") == -1, 29);
        CHECK(!SendMessageW(filterbox, 0x14e, 0, 0), 30);
        SendMessageW(h, 273, IdType | 0x10000, (Q)filterbox);
        take(h, list, L"日記.txt", 1);
        CHECK(GetWindowTextW(edit, buf, COUNT(buf)) && same(buf, L"日記.txt"), 31);
        CHECK(PostMessageW(edit, 256, 13, 1), 32);
        return;
    }
    if (action == Folder) {
        take(h, list, L"資料\\", 2);
        take(h, list, L"会議.txt", 2);
        return;
    }
    if (action == Initial) {
        take(h, list, L"会議.txt", 2);
        return;
    }
    if (action == Missing) {
        CHECK(SetWindowTextW(edit, L"なし.txt"), 33);
        submit(h);
        CHECK(GetWindowTextW(GetDlgItem(h, Status), buf, COUNT(buf)) > 0, 34);
        CHECK(SetWindowTextW(edit, L"..\\外.txt"), 35);
        submit(h);
        CHECK(GetWindowTextW(GetDlgItem(h, Status), buf, COUNT(buf)) > 0, 36);
    }
    CHECK(SetWindowTextW(edit, (action == Ansi || action == AnsiOpen) ? L"日本.dat" : default_name),
          37);
    if (action == Replace) {
        submit(h);
        CHECK(IsWindow(h) && GetWindowTextW(GetDlgItem(h, Status), buf, COUNT(buf)) > 0, 38);
    }
    submit(h);
}
static void visit(int test) {
    setup();
    action = test;
    visits = 0;
    modal = 0;
    int opening =
        test == Open || test == Folder || test == Initial || test == Missing || test == AnsiOpen;
    if (opening)
        args.flags |= MustExist;
    if (test == Small)
        args.capacity = 4;
    if (test == Open)
        args.index = 2;
    if (test == Folder)
        args.flags &= ~Keep;
    if (test == Initial)
        args.initial = L"資料";
    if (test == Replace)
        args.flags |= Overwrite;
    if (test == Cancel) {
        copy(path, L"そのまま.txt");
        args.offset = 1234;
    }
    if (test == Ansi || test == AnsiOpen) {
        args.filter = "Data\0*.dat\0";
        args.caption = "\x95\xb6\x8f\x91\x82\xcc\x95\xdb\x91\xb6\x82\xc6\x93\xc7\x8d\x9e";
        args.defext = "dat";
    }
    alarm = SetTimer(0, 0, 40, drive);
    CHECK(alarm, 40);
    int ok = test == Ansi       ? GetSaveFileNameA(&args)
             : test == AnsiOpen ? GetOpenFileNameA(&args)
             : opening          ? GetOpenFileNameW(&args)
                                : GetSaveFileNameW(&args);
    D error = CommDlgExtendedError();
    CHECK(KillTimer(0, alarm), 41);
    CHECK(visits == 1 && modal && !IsWindow(modal), 42);
    note(ok);
    note(error);
    note(args.index);
    note(args.offset);
    note(args.extension);
    if (test == Cancel) {
        CHECK(!ok && !error && same(path, L"そのまま.txt") && args.offset == 1234, 43);
    } else if (test == Small) {
        CHECK(!ok && error == 0x3003 && path[0] == length(document) + 1, 44);
        note(path[0]);
    } else {
        CHECK(ok && !error, 45);
        if (test == Ansi || test == AnsiOpen) {
            CHECK(equal_bytes(path, ansi_name, sizeof ansi_name), 46);
            CHECK(equal_bytes(leaf, ansi_name + 11, sizeof ansi_name - 11), 47);
            CHECK(args.offset == 11 && args.extension == 16, 48);
        } else {
            int folder = test == Folder || test == Initial;
            CHECK(same(path, folder ? other : document), 49);
            CHECK(same(leaf, folder ? L"会議.txt" : L"日記.txt"), 50);
            CHECK(args.offset == (folder ? 14 : 11) && args.extension == args.offset + 3, 51);
        }
    }
}
static void exercise(void) {
    setup();
    args.flags |= 0x20;
    CHECK(!GetOpenFileNameW(&args) && CommDlgExtendedError() == 11, 52);
    args.flags = 0x200;
    CHECK(!GetOpenFileNameW(&args) && CommDlgExtendedError() == 2, 53);
    visit(Save);
    save(path, message, L"wxb");
    save(L"一覧.dat", L"一覧", L"wxb");
    CHECK(CreateDirectoryW(L"資料", 0), 54);
    save(other, L"資料から", L"wxb");
    visit(Open);
    open_note(path);
    CHECK(same(buf, message), 55);
    visit(Cancel);
    visit(Small);
    visit(Replace);
    visit(Missing);
    visit(Folder);
    CHECK(GetCurrentDirectoryW(COUNT(current), current) && same(current, L"C:\\Inchiki\\資料"), 56);
    open_note(path);
    CHECK(same(buf, L"資料から"), 57);
    CHECK(SetCurrentDirectoryW(root), 58);
    visit(Initial);
    CHECK(GetCurrentDirectoryW(COUNT(current), current) && same(current, root), 59);
    visit(Ansi);
    save(L"日本.dat", L"日本", L"wxb");
    visit(AnsiOpen);
    CHECK(!_wremove(L"日本.dat") && !_wremove(L"一覧.dat") && !_wremove(document), 60);
    CHECK(!_wremove(other) && RemoveDirectoryW(L"資料"), 61);
    note(1);
    finish();
}
// With --args S or O this is an interactive desktop application. The
// optional text following "S " becomes the UTF-16 body of the note.
void start(void) {
    const W *cmd = GetCommandLineW();
    if (*cmd == '"') {
        cmd++;
        while (*cmd && *cmd != '"')
            cmd++;
        if (*cmd)
            cmd++;
    } else
        while (*cmd && *cmd != ' ')
            cmd++;
    while (*cmd == ' ')
        cmd++;
    if (!*cmd)
        exercise();
    W op = *cmd++;
    while (*cmd == ' ')
        cmd++;
    setup();
    if (op == 'S') {
        args.flags |= Overwrite;
        copy(path, default_name);
        if (GetSaveFileNameW(&args)) {
            save(path, *cmd ? cmd : message, L"wb");
            CHECK(MessageBoxW(0, L"保存しました", leaf, 0), 71);
        } else
            CHECK(!CommDlgExtendedError(), 72);
    } else if (op == 'O') {
        args.flags |= MustExist;
        if (GetOpenFileNameW(&args)) {
            open_note(path);
            CHECK(MessageBoxW(0, buf, leaf, 0), 73);
        } else
            CHECK(!CommDlgExtendedError(), 74);
    } else if (op == 'R') {
        open_note(document);
        CHECK(same(buf, *cmd ? cmd : message), 75);
    } else
        ExitProcess(76);
    ExitProcess(0);
}
