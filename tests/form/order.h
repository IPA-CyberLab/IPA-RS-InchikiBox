// Shared by the window and resource-based versions of the order form.
#include "api.h"
static H instance, window, product, quantity;
static int live;
#ifdef DIALOG_KEYS
API int IsDialogMessageW(H, Message *);
#endif
#include "paint.h"
#include "record.h"
static void status(const W *s) {
    if (live)
        CHECK(SetDlgItemTextW(window, Status, s), 10);
}
static void set_mode(void) {
    H im = ImmGetContext(product);
    int use = !!IsDlgButtonChecked(window, Kana);
    CHECK(im && ImmSetOpenStatus(im, use), 11);
    CHECK(!!ImmGetOpenStatus(im) == use && ImmReleaseContext(product, im), 12);
}
static void command(U id, U code, H source) {
    if (!live || !source || GetDlgItem(window, id) != source)
        return;
    if (id == Product || id == Quantity) {
        if (code == 0x300)
            status(L"編集中");
        return;
    }
    if (code)
        return;
    if (id == Kana) {
        set_mode();
        SetFocus(product);
    } else if (id == Collect || id == Deliver || id == Urgent) {
        status(L"編集中");
    } else if (id == Copy || id == Paste || id == Undo) {
        SetFocus(product);
        if (id == Copy) {
            U range = SendMessageW(product, 0xb0, 0, 0);
            if ((W)range == (range >> 16))
                SendMessageW(product, Select, 0, -1);
            Word bytes = SendMessageW(product, 0x301, 0, 0);
            status(bytes ? L"品名をコピーしました" : L"コピーできません");
        } else if (id == Paste) {
            SendMessageW(product, 0x302, 0, 0);
        } else {
            if (SendMessageW(product, 0xc6, 0, 0))
                SendMessageW(product, 0xc7, 0, 0);
            else
                status(L"取り消す入力がありません");
        }
    } else if (id == Send || id == Save) {
        Ticket t;
        U bytes = capture(&t);
        if (!bytes)
            status(L"品名と個数（1～99）を確認してください");
        else if (id == Save)
            status(save(&t, bytes) ? L"注文票を保存しました" : L"保存に失敗しました");
        else
            status(transmit(&t, bytes) ? OTHER L"に送信しました" : L"送信先が見つかりません");
    }
}
static void open_order(void) {
    CHECK(SetDlgItemInt(window, Quantity, 1, 0) &&
              CheckRadioButton(window, Collect, Deliver, Collect),
          4);
    CHECK(CheckDlgButton(window, Kana, 1), 5);
    set_mode();
    const W *result = restore();
    live = 1;
    status(result);
}
