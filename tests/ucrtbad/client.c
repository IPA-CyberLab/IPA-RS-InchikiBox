// The release CRT calls an application-defined invalid parameter handler.
// The second guest thread checks the precedence and lifetime of both slots.
#include "../ucrtdll/api.h"
typedef void (*Handler)(const W *, const W *, const W *, D, Q);
API Handler _set_invalid_parameter_handler(Handler);
API Handler _set_thread_local_invalid_parameter_handler(Handler);
API Handler _get_invalid_parameter_handler(void);
API Handler _get_thread_local_invalid_parameter_handler(void);
API int *_errno(void);
API int _itoa_s(int, char *, Q, int);
API int _i64tow_s(long long, W *, Q, int);
API long strtol(const char *, char **, int);
API int atoi(const char *);
API H CreateThread(H, Q, D (*)(H), H, D, D *);
API D WaitForSingleObject(H, D);
API int CloseHandle(H);
static D sequence, calls, flags, code;
static void global(const W *expr, const W *routine, const W *file, D line, Q reserved) {
    sequence = sequence * 10 + 1;
    calls++;
    flags |= !!expr + 2 * !!routine + 4 * !!file + 8 * !!line + 16 * !!reserved;
    code = *_errno();
}
static void local(const W *expr, const W *routine, const W *file, D line, Q reserved) {
    global(expr, routine, file, line, reserved);
    sequence++;
}
static void reset(void) {
    *_errno() = 71;
    code = 0;
}
static void inspect(D result) {
    note(result);
    note(*_errno());
    note(code);
    note(sequence);
}
static D other(H p) {
    (void)p;
    note(_get_invalid_parameter_handler() == global);
    note(_get_thread_local_invalid_parameter_handler() == 0);
    reset();
    inspect(atoi(0));
    note(_set_thread_local_invalid_parameter_handler(local) == 0);
    reset();
    inspect(_itoa_s(0, 0, 5, 10));
    return 0;
}
void start(void) {
    Handler original = _set_invalid_parameter_handler(global);
    note(_get_invalid_parameter_handler() == global);
    note(_get_thread_local_invalid_parameter_handler() == 0);
    const char *s = "10";
    char *end = 0;
    reset();
    inspect(strtol(s, &end, 1));
    note(end == s);
    note(_set_thread_local_invalid_parameter_handler(local) == 0);
    note(_get_thread_local_invalid_parameter_handler() == local);
    char digits[5] = "ABCD";
    reset();
    inspect(_itoa_s(134, digits, 3, 10));
    note(digits[0]);
    note(digits[3]);
    W wide[5] = L"ABCD";
    reset();
    inspect(_i64tow_s(-23, wide, 4, 10));
    note(wide[0] == '-' && wide[1] == '2' && wide[2] == '3' && !wide[3]);
    reset();
    inspect(_i64tow_s(11, wide, 0, 10));
    note(wide[0]);
    reset();
    inspect(_itoa_s(10, digits, 4, 37));
    note(digits[0]);
    H thread = CreateThread(0, 0, other, 0, 0, 0);
    CHECK(thread && !WaitForSingleObject(thread, 0xffffffff) && CloseHandle(thread), 12);
    note(_get_thread_local_invalid_parameter_handler() == local);
    note(*_errno());
    reset();
    inspect(atoi(0));
    note(_set_thread_local_invalid_parameter_handler(0) == local);
    reset();
    inspect(_itoa_s(10, digits, 4, 1));
    note(_set_invalid_parameter_handler(original) == global);
    note(flags);
    note(calls);
    finish();
}
