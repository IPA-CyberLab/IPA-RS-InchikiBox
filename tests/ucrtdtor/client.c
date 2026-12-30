// The executable supplies an independent TLS cleanup callback. Observe
// its ABI and order relative to both kinds of returning CRT cleanup.
#include "../ucrtdll/api.h"
typedef void (*Tls)(H, D, H);
API void _set_app_type(int);
API int _query_app_type(void);
API void _register_thread_local_exe_atexit_callback(Tls);
API int _crt_atexit(void (*)(void));
API void _cexit(void);
API void _c_exit(void);
static D events[16], count, destructors;
static void event(D x) {
    CHECK(count < COUNT(events), 4);
    events[count++] = x;
}
static void callback(H module, D why, H reserved) {
    destructors++;
    event(30);
    event(module != 0);
    event(why);
    event(reserved != 0);
}
static void before(void) {
    event(20);
}
static void after(void) {
    event(21);
}
void start(void) {
    note(_query_app_type());
    _set_app_type(1);
    note(_query_app_type());
    _set_app_type(2);
    note(_query_app_type());
    _set_app_type(1);
    note(_query_app_type());
    note(_crt_atexit(before));
    _register_thread_local_exe_atexit_callback(callback);
    note(_crt_atexit(after));
    event(1);
    _c_exit();
    event(2);
    note(count);
    _cexit();
    event(3);
    note(count);
    _cexit();
    event(4);
    note(count);
    note(destructors);
    for (D i = 0; i < COUNT(events); ++i)
        note(events[i]);
    finish();
}
