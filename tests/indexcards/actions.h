#ifdef CARD_RESOURCES
#include "../cardkeys/resources.h"
#else
static void make_menus(void) {
    bar = CreateMenu();
    file_menu = CreatePopupMenu();
    edit_menu = CreatePopupMenu();
    view_menu = CreatePopupMenu();
    CHECK(bar && file_menu && edit_menu && view_menu, 52);
    CHECK(AppendMenuW(file_menu, 0, StoreCard, L"保存(&S)") &&
              AppendMenuW(file_menu, 0, ReadCard, L"読み直す(&R)") &&
              AppendMenuW(file_menu, 0x800, 0, 0) &&
              AppendMenuW(file_menu, 0, EndSession, L"終了(&X)") &&
              SetMenuDefaultItem(file_menu, StoreCard, 0),
          53);
    CHECK(AppendMenuW(edit_menu, 0, SelectAll, L"すべて選択(&A)") &&
              AppendMenuW(edit_menu, 0, CopyLine, L"コピー(&C)") &&
              AppendMenuW(edit_menu, 0, PasteLine, L"貼り付け(&P)") &&
              AppendMenuW(edit_menu, 0, UndoEdit, L"元に戻す(&U)") &&
              AppendMenuW(edit_menu, 0, ClearLine, L"消去(&L)"),
          54);
    CHECK(AppendMenuW(view_menu, 0, Teal, L"青緑(&B)") &&
              AppendMenuW(view_menu, 0, Plum, L"小豆(&A)") && AppendMenuW(view_menu, 0x800, 0, 0) &&
              AppendMenuW(view_menu, 0, Starred, L"重要(&I)"),
          55);
    CHECK(AppendMenuW(bar, 16, (Word)file_menu, L"文書(&F)") &&
              AppendMenuW(bar, 16, (Word)edit_menu, L"編集(&E)") &&
              AppendMenuW(bar, 16, (Word)view_menu, L"表示(&V)") &&
              AppendMenuW(bar, 0, DeliverCard, L"送る(&D)") &&
              AppendMenuW(bar, 1, TakeCard, L"取り込む(&T)"),
          56);
    // Ask for position-based dispatch only on the editing submenu.
    static MenuInfo info;
    info.size = sizeof info;
    info.mask = 16;
    info.style = 0x08000000;
    CHECK(SetMenuInfo(edit_menu, &info), 57);
}
#endif
static void init_popup(H m) {
    if (m == file_menu) {
        CHECK(EnableMenuItem(m, ReadCard, exists ? 0 : 1) != -1, 58);
    } else if (m == edit_menu) {
        W s[Letters + 1];
        int n = GetWindowTextW(edit, s, Letters + 1);
        CHECK(EnableMenuItem(m, CopyLine, n ? 0 : 1) != -1 &&
                  EnableMenuItem(m, ClearLine, n ? 0 : 1) != -1,
              59);
    } else if (m == view_menu) {
        CHECK(CheckMenuRadioItem(m, Teal, Plum, Teal + palette, 0), 60);
        CHECK(CheckMenuItem(m, Starred, star ? 8 : 0) != ~0u, 61);
        CHECK((GetMenuState(m, Starred, 0) & 8) == star * 8, 62);
    }
}
static void action(U code) {
    // WM_COMMAND/WM_MENUCOMMAND must be delivered after menu tracking.
    CHECK(!inside, 63);
    switch (code) {
    case StoreCard:
        save_card();
        break;
    case ReadCard:
        CHECK(exists, 64);
        load_card();
        break;
    case EndSession:
        SendMessageW(main_window, 16, 0, 0);
        return;
    case SelectAll:
        SendMessageW(edit, Select, 0, ~(Word)0);
        break;
    case CopyLine:
        SendMessageW(edit, 0x301, 0, 0);
        status = L"コピー済み";
        refresh();
        break;
    case PasteLine:
        SendMessageW(edit, 0x302, 0, 0);
        break;
    case UndoEdit:
        SendMessageW(edit, 0x304, 0, 0);
        break;
    case ClearLine:
        replace_line(L"");
        status = L"未保存";
        refresh();
        break;
    case Teal:
    case Plum:
        palette = code - Teal;
        status = L"未保存";
        refresh();
        break;
    case Starred:
        star ^= 1;
        status = L"未保存";
        refresh();
        break;
    case DeliverCard:
        deliver();
        break;
    case TakeCard:
        CHECK(received, 65);
        replace_line(letter.text);
        star = letter.star;
        palette = letter.palette;
        status = L"取込済み";
        refresh();
        break;
    default:
        ExitProcess(66);
    }
    SetFocus(edit);
}
