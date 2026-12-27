// Keep the same data, drawing and transport as the hand-built form.
// All 15 controls originate in the PE's RT_DIALOG resource.
#define DIALOG_KEYS
#define FORM_DIALOG
#include "../form/order.h"
API H CreateDialogParamW(H, const W *, H, Proc, Word);
API Word SetWindowLongPtrW(H, int, Word);
API int MoveWindow(H, int, int, int, int, int);
#ifdef MODAL_FORM
#include "../formmodal/keys.h"
#endif
#ifdef REVIEW_FORM
#include "../formreview/review.h"
#endif
static void align_item(U id, int x, int y, int w, int h) {
    CHECK(MoveWindow(GetDlgItem(window, id), x, y, w, h, 0), 40 + id);
}
static void prepare(H h) {
    window = h;
    CHECK(SetWindowTextW(window, LOCAL), 2);
    CHECK(MoveWindow(h, Origin, 28, 464, 328, 0), 3);
    // Align odd pixel edges with the custom painted header and rules.
    align_item(NameLabel, 20, 60, 133, 18);
    align_item(Product, 20, 81, 330, 32);
    align_item(Quantity, 366, 81, 78, 32);
    align_item(Collect, 20, 121, 80, 30);
    align_item(Deliver, 108, 121, 80, 30);
    align_item(Urgent, 208, 121, 80, 30);
    align_item(Kana, 342, 121, 102, 30);
    align_item(Status, 20, 201, 424, 30);
    product = GetDlgItem(h, Product);
    quantity = GetDlgItem(h, Quantity);
    CHECK(product && quantity && SendMessageW(h, 0x400, 0, 0) == (0x534b0000 | Send), 15);
    SendMessageW(product, SetMargins, 3, 0x80008);
    SendMessageW(product, LimitText, Limit, 0);
    SendMessageW(quantity, LimitText, 2, 0);
    open_order();
#ifdef REVIEW_FORM
    resume_order();
#endif
}
static Word dialog(H h, U m, Word w, Word l) {
    switch (m) {
    case 0x110:
        CHECK(l == (Word)instance, 16);
        prepare(h);
#ifdef MODAL_FORM
        keyboard_targets();
        ShowWindow(h, 8);
        CHECK(UpdateWindow(h), 6);
#ifndef _M_ARM64
        CHECK(SetForegroundWindow(h), 7);
        SetFocus(product);
#endif
#endif
        return 0;
    case 0x111:
#ifdef MODAL_FORM
#ifdef REVIEW_FORM
        if (live && w == Save && l && (H)l == GetDlgItem(h, Save)) {
            propose(h);
            return 1;
        }
#endif
        if (w == 2) { // IDCANCEL from Escape.
            H peer = other_branch();
            if (peer)
                CHECK(PostMessageW(peer, 16, 0, 0), 17);
            live = 0;
            CHECK(EndDialog(h, CLOSED), 18);
            return 1;
        }
#endif
        command((W)w, (W)(w >> 16), (H)l);
        return 1;
    case 0x4a: {
        Word bytes = live ? receive((H)w, (const Envelope *)l) : 0;
        SetWindowLongPtrW(h, 0, bytes);
        return 1;
    }
    case 20:
        SetWindowLongPtrW(h, 0, 1);
        return 1;
    case 15:
        paint(h);
        return 1;
    case 16:
        live = 0;
#ifdef MODAL_FORM
        CHECK(EndDialog(h, CLOSED), 9);
#else
        CHECK(DestroyWindow(h), 9);
        return 1;
    case 2:
        PostQuitMessage(0);
#endif
        return 1;
    }
    return 0;
}
void start(void) {
    instance = GetModuleHandleW(0);
#ifdef MODAL_FORM
#ifdef REVIEW_FORM
    review_orders(dialog);
#else
    Word result = DialogBoxParamW(instance, (const W *)101, 0, dialog, (Word)instance);
    ExitProcess(result == CLOSED ? 0 : 8);
#endif
#else
    H h = CreateDialogParamW(instance, (const W *)101, 0, dialog, (Word)instance);
    CHECK(h && h == window, 1);
    ShowWindow(window, 8);
    CHECK(UpdateWindow(window), 6);
#ifndef _M_ARM64
    CHECK(SetForegroundWindow(window), 7);
    SetFocus(product);
#endif
    int ok;
    Message m;
    while ((ok = GetMessageW(&m, 0, 0, 0)) > 0) {
        if (m.msg == 256 && m.wp == 27) {
            H peer = other_branch();
            if (peer)
                CHECK(PostMessageW(peer, 16, 0, 0), 17);
            SendMessageW(h, 16, 0, 0);
        } else if (m.msg == 256 && m.wp == 'S' && GetKeyState(17) < 0)
            SendMessageW(GetDlgItem(h, Save), Click, 0, 0);
        else if (!IsDialogMessageW(h, &m)) {
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
    }
    ExitProcess(ok == 0 ? 0 : 8);
#endif
}
