// Exercise only the public Win64 calling convention. The CRT's exit
// table is opaque to the caller. It is never inspected or serialized.
#include "../ucrtdll/api.h"
typedef int (*OnExit)(void);
typedef void (*Callback)(void);
typedef struct {
    Q opaque[3];
} Table;
API const W *GetCommandLineW(void);
API int _initialize_onexit_table(Table *);
API int _register_onexit_function(Table *, OnExit);
API int _execute_onexit_table(Table *);
API int _crt_atexit(Callback);
API int _crt_at_quick_exit(Callback);
API void _cexit(void);
API void _c_exit(void);
API __declspec(noreturn) void exit(int);
API __declspec(noreturn) void _exit(int);
API int *__p__commode(void);
API int _query_new_mode(void);
API int _set_new_mode(int);
static Table outer, inner;
static D count;
static int show_one(void) {
    note(1);
    return 7;
}
static int show_two(void) {
    note(2);
    return -1;
}
static int count_only(void) {
    count++;
    return 0;
}
static int call_inner(void) {
    note(3);
    note(_execute_onexit_table(&inner));
    note(4);
    return 9;
}
static void final_record(void) {
    note(9);
    D n;
    // The last callback must run before the process tears down the
    // standard handles. The exit status comes from the CRT.
    values[95] = cursor;
    CHECK(WriteFile(GetStdHandle(-11), values, sizeof values, &n, 0) && n == sizeof values, 90);
}
static void caller(void) {
    note(7);
}
static void callee(void) {
    note(8);
}
static void output(char c) {
    D n;
    CHECK(WriteFile(GetStdHandle(-11), &c, 1, &n, 0) && n == 1, 91);
}
static void a(void) {
    output('A');
}
static void b(void) {
    output('B');
}
static void q(void) {
    output('Q');
}
static W mode(void) {
    const W *p = GetCommandLineW();
    if (*p == '"') {
        ++p;
        while (*p && *p != '"')
            ++p;
        if (*p)
            ++p;
    } else
        while (*p && *p != ' ')
            ++p;
    while (*p == ' ')
        ++p;
    return *p;
}
static void alternate(W op) {
    if (op == 'N') {
        CHECK(_initialize_onexit_table(&outer) == 0, 17);
        for (D i = 0; i < 1024; i++)
            CHECK(!_register_onexit_function(&outer, count_only), 18);
        CHECK(_register_onexit_function(&outer, show_one) != 0, 19);
        CHECK(!_execute_onexit_table(&outer) && count == 1024 && !cursor, 20);
        ExitProcess(0);
    }
    if (op == 'T') {
        CHECK(!_initialize_onexit_table(&outer) && !_register_onexit_function(&outer, show_two),
              21);
        outer.opaque[1] ^= 1;
        _execute_onexit_table(&outer);
        ExitProcess(22);
    }
    CHECK(!_crt_atexit(a) && !_crt_at_quick_exit(q) && !_crt_atexit(b), 23);
    if (op == 'C') {
        _cexit();
        output('!');
        _cexit();
        ExitProcess(73);
    }
    if (op == 'M') {
        _c_exit();
        output('?');
        _exit(74);
    }
    if (op == 'Q') {
        H u = LoadLibraryW(L"ucrtbase.dll");
        CHECK(u, 24);
        void (*quick)(int) = (void (*)(int))GetProcAddress(u, "quick_exit");
        CHECK(quick, 25);
        quick(75);
    }
    if (op == 'E')
        exit(76);
    if (op == 'X')
        _exit(77);
    if (op == 'D')
        ExitProcess(78);
    if (op == 'V')
        finish();
    ExitProcess(94);
}
void start(void) {
    W op = mode();
    if (op)
        alternate(op);
    note(_initialize_onexit_table(&outer));
    note(_initialize_onexit_table(&inner));
    note(_register_onexit_function(&outer, show_one));
    note(_register_onexit_function(&inner, show_two));
    note(_register_onexit_function(&outer, call_inner));
    note(_register_onexit_function(&inner, show_one));
    note(_register_onexit_function(&outer, show_two));
    note(99);
    note(_execute_onexit_table(&outer));
    note(88);
    note(_initialize_onexit_table(&outer));
    note(_execute_onexit_table(&outer));
    note(_initialize_onexit_table(&outer));
    for (D i = 0; i < 95; i++)
        CHECK(!_register_onexit_function(&outer, count_only), 11);
    note(_execute_onexit_table(&outer));
    note(count);
    int *ptr = __p__commode();
    CHECK(ptr, 12);
    note(*ptr);
    *ptr = 0x4000;
    note(__p__commode() == ptr);
    note(*__p__commode());
    *ptr = 0;
    note(_query_new_mode());
    note(_set_new_mode(1));
    note(_query_new_mode());
    note(_set_new_mode(0));
    note(_query_new_mode());
    note(_crt_atexit(final_record));
    note(_crt_atexit(caller));
    note(_crt_at_quick_exit(q));
    note(_crt_atexit(callee));
    note(6);
    exit(0);
}
