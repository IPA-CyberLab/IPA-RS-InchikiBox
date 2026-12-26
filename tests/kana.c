#include "../src/linux.h"
#include "../src/kana.h"
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            quit(__LINE__);                                                                        \
    } while (0)
static int matches(const char *s, int final, unsigned choice, const u16 *word) {
    unsigned n = 0;
    while (s[n])
        n++;
    KanaPhrase phrase;
    kana_phrase(&phrase, s, n, final, choice);
    const u16 *buf = phrase.text;
    unsigned length = phrase.to[phrase.count];
    for (unsigned i = 0; i < length; i++)
        if (buf[i] != word[i])
            return 0;
    return !word[length];
}
void boot(void) {
    // Both the composition and offsets are bounded by the raw key count.
    for (unsigned j = 0; j < sizeof kana_rules / sizeof kana_rules[0]; j++) {
        unsigned a = 0, b = 0;
        while (kana_rules[j].key[a])
            a++;
        while (kana_rules[j].text[b])
            b++;
        CHECK(b && b <= a);
    }
    CHECK(matches("nihongo", 0, 0, u"にほんご"));
    CHECK(matches("nihongo", 1, 1, u"日本語"));
    CHECK(matches("kyouhatenki", 1, 1, u"今日は天気"));
    CHECK(matches("nihongonyuuryoku", 1, 1, u"日本語入力"));
    CHECK(matches("nihongo", 1, 2, u"ニホンゴ"));
    CHECK(matches("nihon", 0, 0, u"にほn"));
    CHECK(matches("nihon", 1, 0, u"にほん"));
    CHECK(matches("nippon", 1, 1, u"日本"));
    CHECK(matches("tokyou", 1, 0, u"ときょう"));
    CHECK(matches("toukyou", 1, 1, u"東京"));
    CHECK(matches("gakkou", 1, 0, u"がっこう"));
    CHECK(matches("konnichiha", 1, 0, u"こんにちは"));
    CHECK(matches("hennkan", 1, 1, u"変換"));
    CHECK(matches("dennwa", 1, 1, u"電話"));
    CHECK(matches("kyou", 1, 1, u"今日"));
    CHECK(matches("nyuuryoku", 1, 1, u"入力"));
    CHECK(matches("nyuuryoku", 1, 2, u"ニュウリョク"));
    CHECK(matches("katakana", 1, 2, u"カタカナ"));
    CHECK(matches("ko-hi-.", 1, 2, u"コーヒー。"));
    CHECK(matches("konn", 1, 0, u"こん"));
    CHECK(matches("sushi", 1, 0, u"すし"));
    CHECK(matches("a,a.", 1, 0, u"あ、あ。"));
    char full[KanaLimit];
    u16 output[KanaLimit];
    for (unsigned i = 0; i < KanaLimit; i++)
        full[i] = 'a';
    CHECK(kana_reading(full, KanaLimit, output, 0) == KanaLimit);
    for (unsigned i = 0; i < KanaLimit; i++)
        CHECK(output[i] == u'あ');
    KanaPhrase phrase;
    KanaCandidates choices;
    kana_phrase(&phrase, "kyouhatenki", 11, 1, 1);
    CHECK(phrase.count == 3 && phrase.to[1] == 2 && phrase.to[2] == 3 && phrase.to[3] == 5);
    CHECK(phrase.from[1] == 3 && phrase.from[2] == 4 && phrase.from[3] == 7);
    kana_candidates(&phrase, &choices);
    CHECK(choices.count == 3 && !choices.selected && choices.text[0][0] == u'今');
    phrase.target = 1;
    kana_candidates(&phrase, &choices);
    CHECK(choices.count == 2 && choices.length[1] == 1 && choices.text[1][0] == u'ハ');
    phrase.target = 2;
    phrase.choice[2] = 2;
    kana_render(&phrase);
    kana_candidates(&phrase, &choices);
    CHECK(choices.count == 3 && choices.selected == 1 && phrase.text[3] == u'テ' &&
          phrase.to[3] == 6);
    kana_phrase(&phrase, full, KanaLimit, 1, 1);
    kana_candidates(&phrase, &choices);
    CHECK(phrase.count == 1 && phrase.to[1] == KanaLimit && choices.count == 2);
    for (unsigned i = 0; i < KanaLimit; i++)
        full[i] = "neko"[i % 4];
    kana_phrase(&phrase, full, KanaLimit, 1, 1);
    CHECK(phrase.count == KanaLimit / 4 && phrase.to[phrase.count] == phrase.count);
    for (unsigned i = 0; i < phrase.count; i++)
        CHECK(phrase.text[i] == u'猫');
    quit(0);
}
