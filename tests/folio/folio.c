// Two separate Windows builds of a small, interactive Japanese notebook.
// The guest owns navigation, document state, layout, painting and all I/O.
#include "api.h"
#include "document.h"
#include "files.h"
#include "layout.h"
#include "draw.h"
#ifdef PANELS
#include "../panels/drag.h"
#endif
static U confirm, old_point, old_anchor;
static void redraw(int whole) {
    static const Rect paper = {146, 48, 512, WindowHeight};
    CHECK(InvalidateRect(window, whole ? 0 : &paper, 0), 20);
}
static void action(U command) {
#ifdef CHOICES
    if (menu.count) {
        if (command >= ChoiceFirst && command < ChoiceFirst + menu.count)
            choose(command - ChoiceFirst);
        return;
    }
#endif
    if (!command)
        return;
    if (command == Reload && !opened)
        command = Rescan;
    if (command == Reload)
        command = Item + opened;
    if (command == Exit || command == New || command >= Item) {
        if (modified && confirm != command) {
            confirm = command;
            status = L"破棄するにはもう一度";
            redraw(1);
            return;
        }
        if (command == Exit) {
            CHECK(DestroyWindow(window), 21);
            return;
        }
        if (command == New) {
            book.count = book.point = book.anchor = opened = scroll = 0;
            modified = can_undo = 0;
            status = 0;
        } else
            load(command - Item);
    } else if (command == Save)
        save();
    else if (command == Rescan) {
        status = L"更新しました";
        scan();
    } else if (command == Prev && page)
        page -= Page;
    else if (command == Next && page + Page < files)
        page += Page;
    else if (command == Copy || command == Paste)
        clipboard(command == Copy);
    else if (command == Undo && can_undo) {
        remember(&book, &undo);
        can_undo = 0;
        modified = was_modified;
        status = L"元に戻しました";
    }
    confirm = 0;
    redraw(1);
}
static void pointer(U msg, Word detail) {
    int x = (short)detail, y = (short)(detail >> 16);
    if (msg == 0x215) {
        if (pressed == Edit) {
            book.point = old_point;
            book.anchor = old_anchor;
        }
        if (pressed) {
            active = pressed = 0;
            redraw(1);
        }
        return;
    }
    if (!pressed && msg != 0x201)
        return;
    U target = hit(x, y);
    if (msg == 0x201) {
        if (!target || pressed)
            return;
        SetCapture(window);
        CHECK(GetCapture() == window, 22);
        pressed = active = target;
        if (pressed == Edit) {
            CHECK(UpdateWindow(window), 23);
            old_point = book.point;
            old_anchor = book.anchor;
            confirm = 0;
            status = 0;
        }
    }
    if (pressed == Edit) {
        U row = y < Top ? 0 : minimum((U)(y - Top) / Pitch, Rows - 1);
        book.point = position(scroll + row, x - Margin);
        if (msg == 0x201)
            book.anchor = book.point;
        redraw(0);
    } else if (msg != 0x200 || active != (target == pressed ? target : 0)) {
        active = target == pressed ? target : 0;
        redraw(1);
    }
    if (msg == 0x202) {
        U invoke = active;
        pressed = active = 0;
        CHECK(ReleaseCapture(), 24);
        if (invoke != Edit)
            action(invoke);
    }
}
#ifdef SHORTCUTS
#include "../shortcuts/keys.h"
#endif
static void keyboard(U key) {
#ifdef CHOICES
    if (menu.count) {
        if (key == 0x26 || key == 0x28)
            choose((menu.selected + (key == 0x26 ? menu.count - 1 : 1)) % menu.count);
        return;
    }
#endif
#ifdef SHORTCUTS
    if (key == 16 || key == 17)
        return;
    free_scroll = 0;
    if (key >= 0x21 && key <= 0x28) {
        navigate(key);
        return;
    }
    if (GetKeyState(17) < 0) {
        shortcut(key);
        return;
    }
#endif
    if (key == 0x71)
        action(Save);
    else if (key == 0x72)
        action(Reload);
    else if (key == 0x73)
        action(Copy);
    else if (key == 0x74)
        action(Paste);
    else if (key == 0x77)
        action(New);
    else if (key == 0x78)
        action(Undo);
    else if (key >= 0x21 && key <= 0x28) {
        CHECK(UpdateWindow(window), 25);
        confirm = 0;
        move(key);
        redraw(0);
    } else if (key == 0x2e && (first() != last() || book.point < book.count)) {
        confirm = 0;
        edit(first(), first() != last() ? last() : book.point + 1, 0, 0);
        redraw(0);
    }
}
static void character(U key) {
#ifdef CHOICES
    if (menu.count) {
        if (key >= '1' && key < '1' + menu.count)
            choose(key - '1');
        return;
    }
#endif
#ifdef SHORTCUTS
    if (key < 32 && GetKeyState(17) < 0)
        return;
    free_scroll = 0;
#endif
    if (key == 27) {
        action(Exit);
        return;
    }
    confirm = 0;
    if (key == 8 && (book.point || first() != last()))
        edit(first() != last() ? first() : book.point - 1, last(), 0, 0);
    else if (key == 13 || (key >= 32 && key < 0xfffe && !(key >= 0xd800 && key < 0xe000))) {
        W c = key == 13 ? 10 : key;
        edit(first(), last(), &c, 1);
    }
    redraw(0);
}
static void ime(Word fields) {
#ifdef SHORTCUTS
    free_scroll = 0;
#endif
    composing = confirm = 0;
#ifdef CHOICES
    menu.count = 0;
#endif
    if (fields & (0x800 | 8)) {
        H im = ImmGetContext(window);
        U field = (fields & 0x800) ? 0x800 : 8;
        int n = ImmGetCompositionStringW(im, field, composition, sizeof composition);
#ifdef CHOICES
        if (field == 8 && n > 0 && !(n & 1) && n <= (int)sizeof composition)
            menu_read(im, (U)n / 2);
#endif
        CHECK(ImmReleaseContext(window, im), 26);
        if (n >= 0 && !(n & 1) && n <= (int)sizeof composition) {
            if (field == 0x800) {
                U size = decode(composition, (U)n / 2);
                if (size <= MaxChars)
                    edit(first(), last(), normalized, size);
            } else
                composing = (U)n / 2;
        }
    }
    redraw(0);
}
static Word procedure(H w, U msg, Word wp, Word lp) {
#ifdef PANELS
    if (drag(msg, lp))
        return 0;
#endif
    switch (msg) {
    case 2:
        PostQuitMessage(0);
        break;
    case 15:
        paint(w);
        break;
    case 16:
        action(Exit);
        break;
    case 0x100:
        keyboard((U)wp);
        break;
    case 0x102:
        character((U)wp);
        break;
    case 0x10d:
    case 0x307:
        break;
    case 0x10e:
        if (composing)
            ime(0);
        break;
    case 0x10f:
        ime(lp);
        break;
#ifdef SHORTCUTS
    case 0x20a:
        wheel((short)(wp >> 16));
        break;
#endif
    case 0x200:
    case 0x201:
    case 0x202:
    case 0x215:
#ifdef SHORTCUTS
        if (msg == 0x201)
            free_scroll = 0;
#endif
        pointer(msg, lp);
        break;
    case Refresh:
        scan();
        redraw(1);
        break;
    default:
        return DefWindowProcW(w, msg, wp, lp);
    }
    return 0;
}
static Class wc;
void start(void) {
    CHECK(CreateDirectoryW(L"文机", 0) || GetLastError() == 183, 1);
    CHECK(SetCurrentDirectoryW(L"文机"), 2);
    scan();
    wc.name = SELF;
    wc.proc = procedure;
    wc.instance = GetModuleHandleW(0);
    CHECK(RegisterClassW(&wc), 3);
#ifdef PANELS
    open_panel(wc.instance);
#else
    window = CreateWindowExW(0, wc.name, wc.name, 0x80000000, 0, 0, 512, WindowHeight, 0, 0,
                             wc.instance, 0);
#endif
    CHECK(window, 4);
    Rect r;
    CHECK(GetClientRect(window, &r) && r.right == 512 && r.bottom == WindowHeight, 5);
    H im = ImmGetContext(window);
    if (im) {
        ImmSetOpenStatus(im, 1);
        CHECK(ImmReleaseContext(window, im), 6);
    }
#ifndef PANELS
    ShowWindow(window, 5);
#endif
    CHECK(UpdateWindow(window), 7);
    Message message;
    for (;;) {
        int more = GetMessageW(&message, 0, 0, 0);
        CHECK(more != -1, 8);
        if (!more)
            ExitProcess((U)message.wp);
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
}
