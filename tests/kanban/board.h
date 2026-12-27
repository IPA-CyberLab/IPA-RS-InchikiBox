#define HIVE ((H)0xffffffff80000001ull)
#define SECTION L"Software\\InchikiBox\\仕事の流れ"
#define WORK L"カード一覧"

static U position(const Column *column, U id) {
    for (U i = 0; i < column->count; i++)
        if (column->cards[i].id == id)
            return i;
    return Slots;
}
static void refresh(void) {
    U type, n = sizeof board;
    U status = RegGetValueW(key, 0, WORK, 8, &type, &board, &n);
    if (status == 2) {
        board.format = BoardSignature;
        board.next = 1;
        for (U i = 0; i < Columns; i++)
            board.column[i].count = 0;
    } else {
        CHECK(!status && type == 3 && n == sizeof board && board.format == BoardSignature &&
                  board.next,
              41);
        for (U i = 0; i < Columns; i++) {
            const Column *column = &board.column[i];
            CHECK(column->count <= Slots, 42);
            for (U j = 0; j < column->count; j++) {
                const Card *c = column->cards + j;
                CHECK(c->id && c->id < board.next && c->priority <= 1 && valid_label(c->text), 43);
                CHECK(position(column, c->id) == j, 44);
                for (U k = 0; k < i; k++)
                    CHECK(position(&board.column[k], c->id) == Slots, 45);
            }
        }
    }
    if (position(&board.column[lane], chosen) == Slots) {
        confirmation = 0;
        chosen = board.column[lane].count ? board.column[lane].cards[0].id : 0;
    }
}
static void listen(void) {
    CHECK(!RegNotifyChangeKeyValue(key, 0, 4, changes, 1), 46);
}
static void open_board(void) {
    gate = CreateMutexW(0, 0, L"仕事一覧の更新");
    changes = CreateEventW(0, 0, 0, 0);
    closing = CreateEventW(0, 1, 0, L"仕事一覧の終了");
    CHECK(gate && changes && closing, 47);
    U made;
    CHECK(!RegCreateKeyExW(HIVE, SECTION, 0, 0, 0, 0x13, 0, &key, &made) && key, 48);
    listen();
    refresh();
}
static void close_board(void) {
    CHECK(!RegCloseKey(key) && CloseHandle(gate) && CloseHandle(changes) && CloseHandle(closing),
          49);
}
// Return 1 only after actually changing this copy. Preserve the existing
// order in each column and reject stale selections and full destinations.
static int edit_board(U op, U id, Card *draft) {
    Column *here = &board.column[lane];
    if (op == Add) {
        if (here->count == Slots || board.next == ~0u) {
            tip = L"空きがありません";
            return 0;
        }
        draft->id = chosen = board.next++;
        here->cards[here->count++] = *draft;
        tip = L"追加しました";
        return 1;
    }
    U row = position(here, id);
    if (row == Slots) {
        tip = L"項目を選択";
        return 0;
    }
    Card *card = &here->cards[row];
    if (op == Prioritize) {
        card->priority ^= 1;
        tip = card->priority ? L"急ぎに変更" : L"通常に変更";
        return 1;
    }
    if (op == Advance || op == Back) {
        U to = op == Advance ? lane + 1 : lane - 1;
        if (to >= Columns)
            return 0;
        Column *next = &board.column[to];
        if (next->count == Slots) {
            tip = L"移動先が満杯です";
            return 0;
        }
        next->cards[next->count++] = *card;
        tip = op == Advance ? L"次に送りました" : L"前に戻しました";
    } else {
        CHECK(op == Remove, 50);
        tip = L"削除しました";
    }
    here->count--;
    for (U j = row; j < here->count; j++)
        here->cards[j] = here->cards[j + 1];
    // A removed card must not remain in padding or a vacated record.
    Card *tail = here->cards + here->count;
    tail->id = tail->priority = 0;
    for (U i = 0; i < Letters + 2; i++)
        tail->text[i] = 0;
    chosen = here->count ? here->cards[row < here->count ? row : here->count - 1].id : 0;
    return 1;
}
static int change(U op, Card *draft) {
    U wanted = chosen;
    CHECK(!WaitForSingleObject(gate, 3000), 51);
    refresh();
    int changed = edit_board(op, wanted, draft);
    if (changed) {
        CHECK(!RegSetValueExW(key, WORK, 0, 3, &board, sizeof board), 52);
        CHECK(!RegFlushKey(key), 53);
    }
    CHECK(ReleaseMutex(gate), 54);
    return changed;
}
