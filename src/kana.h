// Original, deliberately small romaji input method. Rules are matched by
// spelling, longest first. Unresolved input stays visible during composition.
enum { KanaLimit = 64 };
typedef struct {
    const char *key;
    const u16 *text;
} KanaRule;
static const KanaRule kana_rules[] = {
    {"kya", u"きゃ"}, {"kyu", u"きゅ"}, {"kyo", u"きょ"}, {"sya", u"しゃ"}, {"syu", u"しゅ"},
    {"syo", u"しょ"}, {"sha", u"しゃ"}, {"shu", u"しゅ"}, {"sho", u"しょ"}, {"cha", u"ちゃ"},
    {"chu", u"ちゅ"}, {"cho", u"ちょ"}, {"tya", u"ちゃ"}, {"tyu", u"ちゅ"}, {"tyo", u"ちょ"},
    {"nya", u"にゃ"}, {"nyu", u"にゅ"}, {"nyo", u"にょ"}, {"hya", u"ひゃ"}, {"hyu", u"ひゅ"},
    {"hyo", u"ひょ"}, {"mya", u"みゃ"}, {"myu", u"みゅ"}, {"myo", u"みょ"}, {"rya", u"りゃ"},
    {"ryu", u"りゅ"}, {"ryo", u"りょ"}, {"gya", u"ぎゃ"}, {"gyu", u"ぎゅ"}, {"gyo", u"ぎょ"},
    {"jya", u"じゃ"}, {"jyu", u"じゅ"}, {"jyo", u"じょ"}, {"bya", u"びゃ"}, {"byu", u"びゅ"},
    {"byo", u"びょ"}, {"pya", u"ぴゃ"}, {"pyu", u"ぴゅ"}, {"pyo", u"ぴょ"}, {"shi", u"し"},
    {"chi", u"ち"},   {"tsu", u"つ"},   {"xtu", u"っ"},   {"ltu", u"っ"},   {"ka", u"か"},
    {"ki", u"き"},    {"ku", u"く"},    {"ke", u"け"},    {"ko", u"こ"},    {"sa", u"さ"},
    {"si", u"し"},    {"su", u"す"},    {"se", u"せ"},    {"so", u"そ"},    {"ta", u"た"},
    {"ti", u"ち"},    {"tu", u"つ"},    {"te", u"て"},    {"to", u"と"},    {"na", u"な"},
    {"ni", u"に"},    {"nu", u"ぬ"},    {"ne", u"ね"},    {"no", u"の"},    {"ha", u"は"},
    {"hi", u"ひ"},    {"hu", u"ふ"},    {"fu", u"ふ"},    {"he", u"へ"},    {"ho", u"ほ"},
    {"ma", u"ま"},    {"mi", u"み"},    {"mu", u"む"},    {"me", u"め"},    {"mo", u"も"},
    {"ya", u"や"},    {"yu", u"ゆ"},    {"yo", u"よ"},    {"ra", u"ら"},    {"ri", u"り"},
    {"ru", u"る"},    {"re", u"れ"},    {"ro", u"ろ"},    {"wa", u"わ"},    {"wo", u"を"},
    {"wi", u"うぃ"},  {"we", u"うぇ"},  {"ga", u"が"},    {"gi", u"ぎ"},    {"gu", u"ぐ"},
    {"ge", u"げ"},    {"go", u"ご"},    {"za", u"ざ"},    {"zi", u"じ"},    {"ji", u"じ"},
    {"zu", u"ず"},    {"ze", u"ぜ"},    {"zo", u"ぞ"},    {"ja", u"じゃ"},  {"ju", u"じゅ"},
    {"jo", u"じょ"},  {"da", u"だ"},    {"di", u"ぢ"},    {"du", u"づ"},    {"de", u"で"},
    {"do", u"ど"},    {"ba", u"ば"},    {"bi", u"び"},    {"bu", u"ぶ"},    {"be", u"べ"},
    {"bo", u"ぼ"},    {"pa", u"ぱ"},    {"pi", u"ぴ"},    {"pu", u"ぷ"},    {"pe", u"ぺ"},
    {"po", u"ぽ"},    {"fa", u"ふぁ"},  {"fi", u"ふぃ"},  {"fe", u"ふぇ"},  {"fo", u"ふぉ"},
    {"xa", u"ぁ"},    {"xi", u"ぃ"},    {"xu", u"ぅ"},    {"xe", u"ぇ"},    {"xo", u"ぉ"},
    {"a", u"あ"},     {"i", u"い"},     {"u", u"う"},     {"e", u"え"},     {"o", u"お"},
    {"-", u"ー"},     {",", u"、"},     {".", u"。"}};
static int vowel(char c) {
    return c == 'a' || c == 'i' || c == 'u' || c == 'e' || c == 'o';
}
static unsigned kana_reading(const char *s, unsigned n, u16 *out, int finalize) {
    unsigned i = 0, used = 0;
    while (i < n) {
        char c = s[i], next = i + 1 < n ? s[i + 1] : 0;
        if (c == 'n' && ((next && next != 'y' && !vowel(next)) || (!next && finalize))) {
            out[used++] = u'ん';
            i++;
            if (next == 'n' && (i + 1 == n || (!vowel(s[i + 1]) && s[i + 1] != 'y')))
                i++;
            continue;
        }
        if (c == next && c >= 'a' && c <= 'z' && !vowel(c) && c != 'n') {
            out[used++] = u'っ';
            i++;
            continue;
        }
        unsigned old = i;
        for (unsigned k = 0; k < sizeof kana_rules / sizeof kana_rules[0]; k++) {
            const KanaRule *r = &kana_rules[k];
            unsigned j = 0;
            while (r->key[j] && j < n - i && s[i + j] == r->key[j])
                j++;
            if (r->key[j])
                continue;
            for (unsigned l = 0; r->text[l]; l++)
                out[used++] = r->text[l];
            i += j;
            break;
        }
        if (old == i)
            out[used++] = s[i++];
    }
    return used;
}

// All internal offsets are UTF-16 units. Input is limited to the BMP rules
// above. Dictionary output never exceeds the length of its reading.
typedef struct {
    u16 reading[KanaLimit], text[KanaLimit];
    u8 from[KanaLimit + 1], to[KanaLimit + 1], choice[KanaLimit];
    unsigned count, target, input_target;
    int converted;
} KanaPhrase;
static const u16 *kana_match(const u16 *s, unsigned n, unsigned *span) {
    static const struct {
        const u16 *reading, *word;
    } words[] = {{u"にほん", u"日本"},     {u"にっぽん", u"日本"}, {u"にほんご", u"日本語"},
                 {u"とうきょう", u"東京"}, {u"おおさか", u"大阪"}, {u"きょうと", u"京都"},
                 {u"かんじ", u"漢字"},     {u"もじ", u"文字"},     {u"にゅうりょく", u"入力"},
                 {u"へんかん", u"変換"},   {u"ほぞん", u"保存"},   {u"ふぁいる", u"ファイル"},
                 {u"がっこう", u"学校"},   {u"きょう", u"今日"},   {u"てんき", u"天気"},
                 {u"しけん", u"試験"},     {u"でんわ", u"電話"},   {u"ねこ", u"猫"},
                 {u"あした", u"明日"},     {u"せかい", u"世界"},   {u"めも", u"メモ"}};
    const u16 *best = 0;
    *span = 0;
    for (unsigned j = 0; j < sizeof words / sizeof words[0]; j++) {
        unsigned k = 0;
        while (k < n && words[j].reading[k] && s[k] == words[j].reading[k])
            k++;
        if (k > *span && !words[j].reading[k]) {
            unsigned len = 0;
            while (words[j].word[len])
                len++;
            if (len && len <= k) {
                *span = k;
                best = words[j].word;
            }
        }
    }
    return best;
}
static unsigned kana_variant(u16 *out, const u16 *s, unsigned n, unsigned choice) {
    if (choice == 1) {
        unsigned span;
        const u16 *word = kana_match(s, n, &span);
        if (word && span == n) {
            unsigned i = 0;
            while (word[i]) {
                out[i] = word[i];
                i++;
            }
            return i;
        }
    }
    for (unsigned i = 0; i < n; i++)
        out[i] = s[i] + (choice == 2 && s[i] >= 0x3041 && s[i] <= 0x3096 ? 0x60 : 0);
    return n;
}
static unsigned kana_piece(const KanaPhrase *p, unsigned index, unsigned choice, u16 *out) {
    unsigned a = p->from[index];
    return kana_variant(out, p->reading + a, p->from[index + 1] - a, choice);
}
static void kana_render(KanaPhrase *p) {
    p->to[0] = 0;
    for (unsigned j = 0; j < p->count; j++)
        p->to[j + 1] = p->to[j] + kana_piece(p, j, p->choice[j], p->text + p->to[j]);
}
// Longest match, keeping a consecutive unrecognized run as one clause.
// No external IME dictionary or locale state participates in conversion.
static void kana_clauses(KanaPhrase *p, unsigned n, unsigned variant) {
    p->count = p->target = p->input_target = p->from[0] = 0;
    p->converted = variant == 1;
    for (unsigned i = 0; i < n;) {
        unsigned span = n;
        if (p->converted) {
            if (!kana_match(p->reading + i, n - i, &span)) {
                unsigned next;
                span = 1;
                while (i + span < n && !kana_match(p->reading + i + span, n - i - span, &next))
                    span++;
            }
        }
        i += span;
        p->choice[p->count] = variant;
        p->from[++p->count] = i;
    }
    kana_render(p);
}
static void kana_phrase(KanaPhrase *p, const char *raw, unsigned length, int final,
                        unsigned variant) {
    kana_clauses(p, kana_reading(raw, length, p->reading, final), variant);
}
enum { KanaAlternatives = 3 };
typedef struct {
    u16 text[KanaAlternatives][KanaLimit];
    u8 length[KanaAlternatives], choice[KanaAlternatives];
    unsigned count, selected;
} KanaCandidates;
static void kana_candidates(const KanaPhrase *p, KanaCandidates *list) {
    list->count = list->selected = 0;
    if (!p->converted || p->target >= p->count)
        return;
    // Dictionary, katakana and reading, removing identical spellings.
    for (unsigned i = 0; i < KanaAlternatives; i++) {
        unsigned choice = (i + 1) % KanaAlternatives;
        u16 *text = list->text[list->count];
        unsigned n = kana_piece(p, p->target, choice, text);
        unsigned j;
        for (j = 0; j < list->count; j++) {
            if (list->length[j] != n)
                continue;
            unsigned k = 0;
            while (k < n && text[k] == list->text[j][k])
                k++;
            if (k == n)
                break;
        }
        if (j == list->count) {
            list->length[j] = n;
            list->choice[j] = choice;
            list->count++;
        }
        if (choice == p->choice[p->target])
            list->selected = j;
    }
}
