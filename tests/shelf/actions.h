static U discard;
static void redraw(void) {
    if (live)
        CHECK(InvalidateRect(window, 0, 0) && UpdateWindow(window), 20);
}
static Word list(U code, Word a, Word b) {
    return SendMessageW(rows, code, a, b);
}
static void display(const Document *doc) {
    if (doc) {
        copy(opened.title.name, doc->title.name);
        copy(opened.text, doc->text);
        opened.high = doc->high;
        opened.low = doc->low;
        opened.serial = doc->serial;
    } else {
        opened.title.name[0] = 0;
        opened.text[0] = 0;
    }
    loading = 1;
    CHECK(SetWindowTextW(caption, opened.title.name) && SetWindowTextW(line, opened.text), 21);
    dirty = stale = loading = 0;
}
// A notice can represent any number of changes. The rows are only a
// display cache. Mutations re-check the object under the shared mutex.
static void refresh(void) {
    enter();
    int ok = inventory(archived);
    stale = opened.title.name[0] && !unchanged();
    leave();
    if (!ok)
        feedback = L"一覧を読み込めません";
    else if (full)
        feedback = L"先頭の６件を表示します";
    CHECK(!list(ResetRows, 0, 0), 22);
    for (U i = 0; i < count; i++) {
        CHECK(list(AddRow, 0, (Word)items[i].name) == i, 23);
        if (!compare(opened.title.name, items[i].name))
            CHECK(list(SelectRow, i, 0) == i, 24);
    }
    redraw();
}
static void load(const W *s) {
    Document fresh;
    if (s[0] && fetch(s, &fresh)) {
        display(&fresh);
        feedback = L"文書を開きました";
    } else
        feedback = L"文書を開けません";
}
static void modify(U op, const W *name, const W *text) {
    int existing = opened.title.name[0] != 0;
    int create = op == Duplicate || (op == Keep && !existing);
    if (!allowed(name, 1) || !allowed(text, 0)) {
        feedback = L"有効な名前と本文を入力してください";
        return;
    }
    if (!create) {
        if (!existing) {
            feedback = L"対象の文書を開いてください";
            return;
        }
        if (!unchanged()) {
            feedback = L"更新あり　別名保存か再読込を選択";
            return;
        }
        if (op != Rename && compare(name, opened.title.name)) {
            feedback = L"改名または別名保存を選んでください";
            return;
        }
        if (op != Keep && compare(text, opened.text)) {
            feedback = L"本文の変更を先に保存してください";
            return;
        }
    }
    W source[32], dest[32];
    filename(source, archived, opened.title.name);
    filename(dest, archived ^ (op == Transfer), name);
    if ((create && !space_for_one(archived)) || (op == Transfer && !space_for_one(!archived))) {
        feedback = L"保存先に空きがありません";
        return;
    }
    if (op == Transfer || op == Rename) {
        if (op == Rename && !compare(name, opened.title.name)) {
            feedback = L"新しい名前を入力してください";
            return;
        }
        if (!MoveFileExW(source, dest, 0)) {
            feedback = L"同名の文書があるか移動できません";
            return;
        }
        if (op == Transfer) {
            display(0);
            feedback = archived ? L"書庫に戻しました" : L"保管しました";
            return;
        }
    } else if (!publish(dest, text, !create)) {
        feedback = L"同名の文書があるか保存できません";
        return;
    }
    Document check;
    if (!fetch(name, &check) || compare(check.text, text)) {
        feedback = L"ファイルを再確認してください";
        return;
    }
    display(&check);
    feedback = op == Rename      ? L"名前を変更しました"
               : op == Duplicate ? L"別名で保存しました"
                                 : L"保存しました";
}
static void perform(U op) {
    U index = (U)list(CurrentRow, 0, 0);
    if (dirty && (op == Blank || op == Reload) && discard != op) {
        discard = op;
        feedback = L"編集を破棄する場合はもう一度押す";
        redraw();
        return;
    }
    discard = 0;
    if (op == Blank) {
        display(0);
        feedback = L"新しい文書を作成します";
        SetFocus(caption);
    } else if ((op == Switch || op == ReadRow) && dirty) {
        feedback = L"編集中です　先に保存してください";
    } else if (op == Switch) {
        archived = !archived;
        display(0);
        feedback = archived ? L"保管した文書を表示中" : L"書庫を表示中";
    } else if (op == ReadRow || op == Reload) {
        enter();
        if (op == Reload)
            load(opened.title.name);
        else if (index < count)
            load(items[index].name);
        leave();
    } else {
        W name[MaxTitle + 1], text[MaxLine + 1];
        U n = GetDlgItemTextW(window, Caption, name, MaxTitle + 1);
        U m = GetDlgItemTextW(window, Line, text, MaxLine + 1);
        CHECK(n <= MaxTitle && m <= MaxLine, 25);
        name[n] = text[m] = 0;
        enter();
        modify(op, name, text);
        leave();
    }
    refresh();
}
