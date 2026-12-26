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
    u16 buf[KanaLimit];
    unsigned length = kana_variant(buf, kana_reading(s, n, buf, final), choice);
    for (unsigned i = 0; i < length; i++)
        if (buf[i] != word[i])
            return 0;
    return !word[length];
}
void boot(void) {
    CHECK(matches("nihongo", 0, 0, u"にほんご"));
    CHECK(matches("nihongo", 1, 1, u"日本語"));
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
    quit(0);
}
