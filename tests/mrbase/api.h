// All resource strings, templates and commands belong to this program.
#include "../msbase/api.h"
typedef unsigned char Byte;
typedef struct {
    Byte flags;
    W key, command;
} Accel;
_Static_assert(sizeof(Accel) == 6 && sizeof(Message) == 48, "Windows 64-bit keyboard ABI");
API H LoadMenuW(H, const W *);
API H LoadMenuA(H, const char *);
API H LoadMenuIndirectW(const void *);
API H LoadMenuIndirectA(const void *);
API U GetMenuContextHelpId(H);
API int SetMenuContextHelpId(H, U);
API H LoadAcceleratorsW(H, const W *);
API H LoadAcceleratorsA(H, const char *);
API int CopyAcceleratorTableW(H, Accel *, int);
API int CopyAcceleratorTableA(H, Accel *, int);
API H CreateAcceleratorTableW(Accel *, int);
API H CreateAcceleratorTableA(Accel *, int);
API int DestroyAcceleratorTable(H);
API int TranslateAcceleratorW(H, H, Message *);
API int TranslateAcceleratorA(H, H, Message *);
API int GetKeyboardState(Byte *);
API int SetKeyboardState(Byte *);
API H SetCapture(H);
API H GetCapture(void);
API int ReleaseCapture(void);
enum { Virt = 1, Shift = 4, Ctrl = 8, Alt = 16 };
static const W standard[] = {0, 0, 16, 'A', 0, 0, 85, 'Q', 0, 0x80, 86, 'R', 0, 0x80, 110, 'B', 0};
// Extended items begin on DWORD boundaries. Popup 401 carries its
// own context id and two commands. Command 402 follows the popup.
static const U extended[] = {
    0x40001,   567, 0, 0, 401, ('X' << 16) | 1,   0, 890, 0, 8,   210,
    'C' << 16, 0,   0, 0, 211, ('D' << 16) | 128, 0, 0,   3, 402, ('Y' << 16) | 128,
    0};
static H template_menu(U how) {
    switch (how) {
    case 0:
        return LoadMenuW(owner(), ATOM(123));
    case 1:
        return LoadMenuW(owner(), L"PANEL");
    case 2:
        return LoadMenuA(owner(), "panel");
    case 3:
        return LoadMenuW(owner(), L"#123");
    case 4:
        return LoadMenuW(0, ATOM(123));
    case 5:
        return LoadMenuW(owner(), ATOM(999));
    case 6:
        return LoadMenuA(owner(), "missing");
    case 7:
        return LoadMenuIndirectW(standard);
    case 8:
        return LoadMenuIndirectA(standard);
    case 9:
        return LoadMenuIndirectW(extended);
    case 10:
        return LoadMenuIndirectA(extended);
    default:
        return LoadMenuA(owner(), (const char *)123);
    }
}
static inline void menu_from(U how, U which) {
    SetLastError(MARK);
    H m = template_menu(how);
    note(m != 0);
    note(GetLastError());
    if (!m)
        done();
    H sub = GetSubMenu(m, 0);
    H nested = sub ? GetSubMenu(sub, 4) : 0;
    note(sub != 0);
    note(nested != 0);
    H target = which == 1 ? sub : which == 2 ? nested : m;
    CHECK(target, 65);
    OBS(IsMenu(target));
    menu_entries(target);
    menu_details(target, 0, 1, 80, BasicMask, 9);
    menu_details(target, 1, 1, 80, BasicMask, 9);
    OBS(GetMenuContextHelpId(target));
    OBS(SetMenuContextHelpId(target, 903));
    OBS(GetMenuContextHelpId(target));
    menu_snapshot(target, 40);
    OBS(DestroyMenu(m));
    if (sub)
        OBS(IsMenu(sub));
    done();
}
static inline void repeated_menu(U how) {
    H a = template_menu(how), b = template_menu(how);
    CHECK(a && b, 66);
    note(a == b);
    OBS(GetMenuItemCount(a));
    OBS(RemoveMenu(a, 1, ByPos));
    OBS(GetMenuItemCount(b));
    OBS(DestroyMenu(a));
    OBS(IsMenu(b));
    if (IsMenu(b))
        DestroyMenu(b);
    done();
}
static inline void class_bar(U how) {
    const W *which = how == 1 ? L"PANEL" : ATOM(how == 2 ? 999 : 123);
    ClassEx cls = {sizeof cls, 0, basic, 0, 0, owner(), 0, 0, 0, which, parent_name, 0}, out;
    CHECK(RegisterClassExW(&cls), 61);
    out.size = sizeof out;
    out.menu = 0;
    OBS(GetClassInfoExW(owner(), parent_name, &out));
    note(out.menu != 0);
    note(how == 1 && (Word)out.menu > 65535 && equal(out.menu, which));
    note(how != 1 && out.menu == which);
    H extra = how == 3 ? template_menu(1) : 0;
    for (U pass = 0; pass < 2; ++pass) {
        SetLastError(MARK);
        H h = CreateWindowExW(0, parent_name, L"メニュー付きクラス", MainStyle, 64, 48, 420, 260, 0,
                              pass ? 0 : extra, owner(), 0);
        note(h != 0);
        note(GetLastError());
        if (h) {
            Word index = GetClassLongPtrW(h, -8);
            note(index != 0);
            note(how == 1 ? index > 65535 : index == (Word)which);
            H bar = GetMenu(h);
            note(bar != 0);
            note(extra && bar == extra);
            if (bar) {
                OBS(GetMenuItemCount(bar));
                OBS(GetMenuItemID(bar, 1));
            }
            Rect rect;
            CHECK(GetClientRect(h, &rect), 62);
            add_rect(&rect);
            OBS(DestroyWindow(h));
            if (bar)
                OBS(IsMenu(bar));
        }
    }
    OBS(UnregisterClassW(parent_name, owner()));
    done();
}
static Accel sample[] = {{Virt | Ctrl, 'N', 343}, {Virt | Shift, 'N', 344}, {0, 'q', 345},
                         {Virt | Alt, 'D', 346},  {Virt, 'N', 347},         {Virt, 'N', 348}};
static H accel_source(U how) {
    switch (how) {
    case 0:
        return LoadAcceleratorsW(owner(), ATOM(124));
    case 1:
        return LoadAcceleratorsW(owner(), L"panel");
    case 2:
        return LoadAcceleratorsA(owner(), "PANEL");
    case 3:
        return LoadAcceleratorsW(owner(), L"#124");
    case 4:
        return LoadAcceleratorsW(0, ATOM(124));
    case 5:
        return LoadAcceleratorsW(owner(), ATOM(999));
    case 6:
        return CreateAcceleratorTableW(sample, COUNT(sample));
    case 7:
        return CreateAcceleratorTableA(sample, COUNT(sample));
    case 8:
        return CreateAcceleratorTableW(sample, 0);
    default:
        return LoadAcceleratorsA(owner(), (const char *)124);
    }
}
static void copy_keys(H h, int narrow, int n) {
    Accel dest[8];
    for (U i = 0; i < COUNT(dest); ++i)
        dest[i] = (Accel){0xef, 0xcdef, 0x6789};
    OBS(narrow ? CopyAcceleratorTableA(h, dest, n) : CopyAcceleratorTableW(h, dest, n));
    for (U i = 0; i < COUNT(dest); i++) {
        note(dest[i].flags | ((U)dest[i].key << 16));
        note(dest[i].command);
    }
}
static inline void accelerators(U how, int count) {
    SetLastError(MARK);
    H first = accel_source(how);
    note(first != 0);
    note(GetLastError());
    if (first) {
        H second = accel_source(how);
        note(first == second);
        OBS(CopyAcceleratorTableW(first, 0, 0));
        OBS(CopyAcceleratorTableA(first, 0, 1));
        copy_keys(first, 0, count);
        copy_keys(first, 1, count);
        OBS(DestroyAcceleratorTable(first));
        OBS(CopyAcceleratorTableW(first, 0, 0));
        OBS(CopyAcceleratorTableW(second, 0, 0));
        OBS(DestroyAcceleratorTable(second));
        OBS(CopyAcceleratorTableW(second, 0, 0));
        OBS(DestroyAcceleratorTable(second));
    }
    done();
}
static H assigned;
static U tracing, change_item;
static Word key_events(H h, U msg, Word w, Word l) {
    if (tracing) {
        if (msg == 0x116 || msg == 0x117 || msg == 0x125) {
            note(msg);
            note((H)w == assigned ? 1 : (H)w == GetSubMenu(assigned, 0) ? 2 : 3);
            note(l);
            if (msg == 0x117 && change_item)
                CHECK(EnableMenuItem((H)w, 101, Gray) != -1, 64);
        }
        if (msg == 0x111 || msg == 0x112) {
            note(msg);
            note(w);
            note(l);
            return 19;
        }
    }
    return DefWindowProcW(h, msg, w, l);
}
static void translate(H h, H table, U msg, U key, U modifiers, U options) {
    Byte state[256];
    for (U i = 0; i < 256; i++)
        state[i] = 0;
    if (modifiers & Shift)
        state[16] = state[160] = 0x80;
    if (modifiers & Ctrl)
        state[17] = state[162] = 0x80;
    if (modifiers & Alt)
        state[18] = state[164] = 0x80;
    CHECK(SetKeyboardState(state), 62);
    Message message = {options & 2 ? 0 : h, msg, key, options & 4 ? 0x20000001 : 1, 0, 0, 0, 0};
    tracing = 1;
    OBS(options & 1 ? TranslateAcceleratorA(h, table, &message)
                    : TranslateAcceleratorW(h, table, &message));
    tracing = 0;
    note(message.msg);
    note(message.wp);
    note(message.lp);
}
static inline void key_command(U mode, U msg, U key, U mods, U flags) {
    setup(parent_name, key_events, 0, 0);
    H table = accel_source(mode == 7 ? 6 : mode == 8 ? 1 : 0);
    CHECK(table, 67);
    assigned = mode && mode < 7 ? template_menu(0) : 0;
    H h = CreateWindowExW(0, parent_name, L"キーの試験", MainStyle, 64, 48, 420, 260, 0, assigned,
                          owner(), 0);
    CHECK(h, 68);
    ShowWindow(h, mode == 3 ? 2 : 8);
    if (mode == 2)
        EnableWindow(h, 0);
    if (mode == 4 || mode == 9)
        SetCapture(h);
    change_item = mode == 5;
    Byte old[256];
    CHECK(GetKeyboardState(old), 69);
    translate(h, table, msg, key, mods, flags);
    CHECK(SetKeyboardState(old), 70);
    if (GetCapture() == h)
        ReleaseCapture();
    CHECK(DestroyAcceleratorTable(table), 71);
    finish_frame(h);
}
