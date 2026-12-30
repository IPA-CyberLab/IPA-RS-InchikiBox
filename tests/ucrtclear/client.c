// Observe the buffer at the invalid parameter callback and again on
// return. All destinations have guard elements outside the advertised size.
#include "../ucrtcopy/functions.h"
typedef void (*Handler)(const W *, const W *, const W *, D, Q);
API Handler _set_invalid_parameter_handler(Handler);
static char bytes[9];
static W units[9];
static D calls, code, middle;
static D fingerprint(void) {
    D h = 17;
    for (D i = 0; i < 9; i++)
        h = h * 131 + (Byte)bytes[i] + 257 * units[i];
    return h;
}
static void observer(const W *expr, const W *fn, const W *file, D line, Q extra) {
    CHECK(!expr && !fn && !file && !line && !extra, 6);
    calls++;
    middle = fingerprint();
    code = *_errno();
}
static void prepare(void) {
    for (D i = 0; i < 9; i++) {
        bytes[i] = (char)('A' + i);
        units[i] = (W)(0x3060 + i);
    }
    bytes[4] = units[4] = 0;
    calls = code = middle = 0;
    *_errno() = 58;
}
static void check(int result) {
    note(result);
    note(*_errno());
    note(calls * 1000 + code);
    note(middle);
    note(fingerprint());
}
#define OBSERVE(expr)                                                                              \
    do {                                                                                           \
        prepare();                                                                                 \
        check((expr));                                                                             \
    } while (0)
void start(void) {
    Handler old = _set_invalid_parameter_handler(observer);
    OBSERVE(memcpy_s(bytes + 1, 3, "hello", 4));
    OBSERVE(memcpy_s(bytes + 1, 5, 0, 2));
    OBSERVE(memmove_s(bytes + 1, 3, "hello", 4));
    OBSERVE(memmove_s(bytes + 1, 5, 0, 2));
    OBSERVE(wmemcpy_s(units + 1, 3, L"火水木金", 4));
    OBSERVE(wmemmove_s(units + 1, 3, L"火水木金", 4));
    OBSERVE(strcpy_s(bytes + 1, 0, "hi"));
    OBSERVE(strcpy_s(bytes + 1, 3, "hi!"));
    OBSERVE(wcscpy_s(units + 1, 4, 0));
    OBSERVE(strcat_s(bytes + 1, 3, "!"));
    OBSERVE(strcat_s(bytes + 1, 5, "hi"));
    OBSERVE(wcscat_s(units + 1, 7, 0));
    OBSERVE(strncpy_s(bytes + 1, 2, "hello", 2));
    OBSERVE(strncat_s(bytes + 1, 4, "!", 1));
    OBSERVE(wcsncpy_s(units + 1, 2, L"日本語", 4));
    OBSERVE(wcsncat_s(units + 1, 4, L"日", 1));
    OBSERVE(strncpy_s(0, 0, 0, 0));
    OBSERVE(strncat_s(0, 0, 0, 0));
    OBSERVE(memmove_s(0, 0, 0, 0));
    _set_invalid_parameter_handler(old);
    finish();
}
