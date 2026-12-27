// Two processes work in the same volume. Each loads a private instance
// of the DLL with the correct PE Machine. IPC carries refresh hints only.
#include "../form/api.h"
#include "catalog.h"
API const W *GetCommandLineW(void);
#ifdef _M_ARM64
enum { Folder = 1, X = 528, Dark = 0x39375c, Tint = 0xbfb6fa };
#define TRAY L"保管済み"
#define DEST L"受信"
#define MOVE L"受信に戻す"
#else
enum { Folder = 0, X = 24, Dark = 0x12483f, Tint = 0x94e1ba };
#define TRAY L"受信"
#define DEST L"保管済み"
#define MOVE L"保管する"
#endif
#define TITLE L"仕分け箱 " TRAY
#define PARTNER L"仕分け箱 " DEST
enum {
    Rows = 50,
    Name,
    Owner,
    Detail,
    Count,
    MarkAll,
    ClearAll,
    Reload,
    FileMove,
    Hint,
    Refresh = 0x8001,
    Add = 0x180,
    ResetList = 0x184,
    SetSel = 0x185,
    GetCount = 0x18b,
    SelCount = 0x190,
    SelItems = 0x191,
    GetData = 0x199,
    SetData = 0x19a,
    SetHeight = 0x1a0
};
static H app, root, rows;
static Ticket items[Total];
static int live, compact;
#include "paint.h"
static Word list(U m, Word w, Word l) {
    return SendMessageW(rows, m, w, l);
}
static void title(U id, const W *s) {
    if (!compact)
        CHECK(SetDlgItemTextW(root, id, s), 35);
}
static void details(void) {
    if (compact)
        return;
    U indices[Total];
    U count = (U)list(SelItems, Total, (Word)indices);
    CHECK(count <= Total && count == list(SelCount, 0, 0), 36);
    W text[] = L"全0件　選択0件";
    text[1] += (U)list(GetCount, 0, 0);
    text[6] += count;
    title(Count, text);
    if (count == 1) {
        U index = (U)list(GetData, indices[0], 0);
        CHECK(index < Total, 37);
        title(Name, items[index].name);
        title(Owner, items[index].owner);
        title(Detail, items[index].detail);
    } else {
        title(Name, count ? L"複数の文書" : L"選択なし");
        title(Owner, L"");
        title(Detail, count ? L"まとめて移動" : L"");
    }
}
static U refresh(U folder) {
    int mask = ListFiles(folder, items);
    CHECK(mask >= 0, 38);
    CHECK(!list(ResetList, 0, 0), 39);
    U count = 0;
    for (U i = 0; i < Total; i++) {
        if (!((U)mask & (1u << i)))
            continue;
        U row = (U)list(Add, 0, (Word)items[i].name);
        CHECK(row == count++ && list(SetData, row, i) != ~0ull, 40);
    }
    CHECK(list(GetCount, 0, 0) == count, 41);
    details();
    return mask;
}
static U move_selection(U folder) {
    U indices[Total], moved = 0;
    U n = (U)list(SelItems, Total, (Word)indices);
    CHECK(n <= Total, 42);
    if (!n) {
        title(Hint, L"文書を選択してください");
        return 0;
    }
    for (U i = 0; i < n; i++) {
        U id = (U)list(GetData, indices[i], 0);
        CHECK(id < Total, 43);
        if (MoveTicket(folder, id))
            moved |= 1u << id;
    }
    refresh(folder);
    if (!compact) {
        H peer = FindWindowW(PARTNER, 0);
        if (peer && moved)
            CHECK(PostMessageW(peer, Refresh, moved, 0), 44);
        U done = 0;
        for (U bits = moved; bits; bits &= bits - 1)
            ++done;
        W msg[] = L"0件を移動しました";
        msg[0] += done;
        title(Hint, done == n ? msg : L"移動できない文書があります");
    }
    return moved;
}
static void command(U id, U code, H source) {
    if (!live || !source || GetDlgItem(root, id) != source)
        return;
    if (id == Rows) {
        if (code == 1) {
            details();
            title(Hint, L"");
        }
        return;
    }
    if (code)
        return;
    if (id == Reload) {
        refresh(Folder);
        title(Hint, L"一覧を読み込みました");
    } else if (id == MarkAll || id == ClearAll) {
        if (list(GetCount, 0, 0))
            CHECK(!list(SetSel, id == MarkAll, -1), 45);
        details();
        title(Hint, L"");
    } else if (id == FileMove)
        move_selection(Folder);
}
static Word window_proc(H h, U m, Word w, Word l) {
    switch (m) {
    case 0x111:
        command((W)w, (W)(w >> 16), (H)l);
        return 0;
    case Refresh:
        if (live) {
            refresh(Folder);
            title(Hint, L"一覧を更新しました");
        }
        return 0;
    case 20:
        return 1;
    case 15:
        if (!compact) {
            paint(h);
            return 0;
        }
        break;
    case 16:
        live = 0;
        CHECK(DestroyWindow(h), 46);
        return 0;
    case 2:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
static H child(U id, const W *cls, const W *s, U style, int x, int y, int width, int height) {
    H c = CreateWindowExW(0, cls, s, 0x50000000 | style, x, y, width, height, root, (H)(Word)id,
                          app, 0);
    CHECK(c && GetDlgItem(root, id) == c, 50 + id);
    return c;
}
static void controls(void) {
    rows = child(Rows, L"LISTBOX", L"", Tab | 0x901, compact ? 0 : 20, compact ? 0 : 94,
                 compact ? 128 : 236, compact ? 84 : 168);
    CHECK(!list(SetHeight, 0, 28), 5);
    if (compact)
        return;
    child(Count, L"STATIC", L"", 0x200, 20, 65, 236, 24);
    child(Name, L"STATIC", L"", 0x200, 278, 106, 174, 31);
    child(Owner, L"STATIC", L"", 0x200, 278, 182, 174, 24);
    child(Detail, L"STATIC", L"", 0x200, 278, 238, 174, 24);
    child(MarkAll, L"BUTTON", L"全選択", Tab, 20, 285, 80, 30);
    child(ClearAll, L"BUTTON", L"解除", Tab, 108, 285, 68, 30);
    child(Reload, L"BUTTON", L"再読込", Tab, 184, 285, 72, 30);
    child(FileMove, L"BUTTON", MOVE, Tab | 1, 278, 285, 174, 30);
    child(Hint, L"STATIC", L"", 0, 20, 321, 432, 20);
    refresh(Folder);
    live = 1;
}
static int ends(const W *s, const W *tail) {
    U n = 0, k = 0;
    while (s[n])
        n++;
    while (tail[k])
        k++;
    if (k >= n || s[n - k - 1] != ' ')
        return 0;
    for (U i = 0; i < k; i++)
        if (s[n - k + i] != tail[i])
            return 0;
    return 1;
}
static void check_files(int back) {
    U pair = (1u << 2) | (1u << 6);
    CHECK(refresh(back) == (back ? pair : 255u), 7);
    CHECK(!list(SetSel, 1, back ? 0 : 2) && !list(SetSel, 1, back ? 1 : 6), 8);
    CHECK(move_selection(back) == pair, 9);
    CHECK(refresh(0) == (back ? 255u : 255u - pair) && refresh(1) == (back ? 0 : pair), 10);
    CHECK(DestroyWindow(root), 11);
    ExitProcess(0);
}
void start(void) {
    app = GetModuleHandleW(0);
    CHECK(CatalogModule() && CatalogModule() == GetModuleHandleW(L"IBCatalog.dll"), 1);
    const W *line = GetCommandLineW();
    if (ends(line, L"--prepare"))
        ExitProcess(PrepareFiles() ? 0 : 6);
    int back = ends(line, L"--return");
    compact = back || ends(line, L"--check");
    static Class c;
    c.proc = window_proc;
    c.instance = app;
    c.name = TITLE;
    CHECK(RegisterClassW(&c), 2);
    root = CreateWindowExW(0, TITLE, TITLE, 0x80000000, compact ? 0 : X, compact ? 0 : 20,
                           compact ? 128 : 472, compact ? 90 : 344, 0, 0, app, 0);
    CHECK(root, 3);
    controls();
    if (compact)
        check_files(back);
    ShowWindow(root, 8);
    CHECK(UpdateWindow(root), 12);
#ifndef _M_ARM64
    CHECK(SetForegroundWindow(root), 13);
    SetFocus(rows);
#endif
    Message m;
    int ok;
    while ((ok = GetMessageW(&m, 0, 0, 0)) > 0) {
        if (m.msg == 256 && m.wp == 27) {
            H peer = FindWindowW(PARTNER, 0);
            if (peer)
                CHECK(PostMessageW(peer, 16, 0, 0), 14);
            live = 0;
            CHECK(DestroyWindow(root), 15);
            continue;
        }
        if (m.msg == 256 && m.wp == 9) {
            H next = GetNextDlgTabItem(root, GetFocus(), GetKeyState(16) < 0);
            if (next)
                SetFocus(next);
            continue;
        }
        if (m.msg == 256 && m.wp == 13) {
            move_selection(Folder);
            continue;
        }
        if (m.msg == 256 && m.wp == 116) {
            command(Reload, 0, GetDlgItem(root, Reload));
            continue;
        }
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    ExitProcess(ok ? 16 : 0);
}
