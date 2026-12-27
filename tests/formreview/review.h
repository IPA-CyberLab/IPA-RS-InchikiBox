API int MessageBoxW(H, const W *, const W *, U);
#define REVIEW 0x50726F706F736501ull
static Ticket proposal;
static U amount;
static int decision;

static void propose(H h) {
    amount = capture(&proposal);
    if (!amount) {
        status(L"品名と個数（1～99）を確認してください");
        return;
    }
    live = 0;
    CHECK(EndDialog(h, REVIEW), 73);
}
static void confirm_order(void) {
    static const W lead[] = L"この注文票を保存しますか？\r\n";
    W prompt[sizeof(lead) / sizeof(W) + Header + Limit];
    U n = 0;
    for (U i = 0; lead[i]; i++)
        prompt[n++] = lead[i];
    for (U i = 1; i < amount / 2; i++)
        prompt[n++] = proposal.units[i];
    prompt[n] = 0;
    // MB_YESNOCANCEL, MB_ICONQUESTION, MB_DEFBUTTON3
    decision = MessageBoxW(0, prompt, HERE L"　保存の確認", 0x223);
    CHECK(decision == 6 || decision == 7 || decision == 2, 74);
    if (decision == 6 && !save(&proposal, amount))
        decision = -1;
}
static void resume_order(void) {
    if (!decision)
        return;
    if (decision == 6) {
        status(L"注文票を保存しました");
    } else if (decision == 7) {
        status(L"今回の変更を破棄しました");
    } else {
        // Cancel and I/O errors both retain the complete pending order.
        W *s = proposal.units;
        live = 0;
        s[amount / 2] = 0;
        CHECK(SetDlgItemTextW(window, Product, s + Header), 75);
        CHECK(SetDlgItemInt(window, Quantity, 10 * (s[7] - '0') + s[8] - '0', 0), 76);
        CHECK(CheckRadioButton(window, Collect, Deliver, s[1] == L'店' ? Collect : Deliver), 77);
        CHECK(CheckDlgButton(window, Urgent, s[4] == L'至'), 78);
        live = 1;
        status(decision == 2 ? L"保存を中止しました。編集中です"
                             : L"保存に失敗しました。編集中です");
    }
    decision = 0;
}
static void review_orders(Proc proc) {
    for (;;) {
        Word result = DialogBoxParamW(instance, (const W *)101, 0, proc, (Word)instance);
        if (result != REVIEW)
            ExitProcess(result == CLOSED ? 0 : 8);
        confirm_order();
    }
}
