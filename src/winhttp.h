#include "httpurl.h"
#include "httpproxy.h"
// Process-scoped handles are opaque tokens. A closed slot never gives its
// old token to a new caller, even if the same slot is selected again.
enum { HttpCount = 16, HttpText = 256, HttpBase = 0x34000000u, HttpLimit = 0x35000000u };
typedef struct {
    u32 access;
    u16 agent[HttpText], proxy[HttpText], bypass[HttpText];
    u32 timeout[4];
} HttpOptions;
typedef struct {
    u32 token;
    HttpOptions options;
} HttpSession;
static HttpSession http_sessions[HttpCount];
static u32 next_http = HttpBase;
static unsigned http_copy_text(u16 *out, u64 source) {
    if (!source)
        return 1;
    for (unsigned i = 0; i < HttpText; i++) {
        u16 c = load(source + 2 * i, 2);
        if (c == 10 || c == 13)
            return 0;
        out[i] = c;
        if (!c)
            return 1;
    }
    return 0;
}
static unsigned http_text_bytes(const u16 *text) {
    unsigned n = 0;
    while (text[n])
        ++n;
    return 2 * (n + 1);
}
static u64 http_open(const u64 *a) {
    u32 kind = a[1];
    if ((u32)a[4])
        return error(50); // asynchronous callbacks and secure defaults
    if (kind > 4 || kind == 2 || (kind == 3 && !a[2]) || (kind != 3 && (a[2] || a[3])))
        return error(87);
    HttpOptions options = {.access = kind, .timeout = {0, 60000, 30000, 30000}};
    if (!http_copy_text(options.agent, a[0]) || !http_copy_text(options.proxy, a[2]) ||
        !http_copy_text(options.bypass, a[3]) || (kind == 3 && !options.proxy[0]))
        return error(87);
    if (next_http < HttpLimit)
        for (unsigned i = 0; i < HttpCount; ++i) {
            HttpSession *s = &http_sessions[i];
            if (!s->token) {
                s->token = next_http;
                next_http += 4;
                s->options = options;
                return s->token;
            }
        }
    return error(8);
}
static HttpSession *http_session(u64 token) {
    if (token >= HttpBase && token < next_http)
        for (unsigned i = 0; i < HttpCount; ++i)
            if (http_sessions[i].token == token)
                return http_sessions + i;
    return 0;
}
static u64 http_proxy_info(u64 out, const HttpOptions *options) {
    if (!out)
        return error(87);
    u8 *p = access_at(out, 24, W);
    u64 strings[2] = {0};
    u32 kind = options ? options->access : 1;
    if (kind == 3) {
        for (unsigned i = 0; i < 2; ++i) {
            const u16 *src = i ? options->bypass : options->proxy;
            if (!src[0])
                continue;
            unsigned n = http_text_bytes(src);
            Block *copy = allocate(n, GlobalFixed);
            if (!copy) {
                if (strings[0])
                    discard(by_handle(strings[0]));
                return error(8);
            }
            memcpy(pool + copy->offset, src, n);
            strings[i] = address_of(copy);
        }
    }
    memset(p, 0, 24);
    encode(p, 4, kind == 0 ? 1 : kind);
    encode(p + 8, 8, strings[0]);
    encode(p + 16, 8, strings[1]);
    return 1;
}
static u64 http_query_option(const HttpSession *s, const u64 *a) {
    if (!a[3])
        return error(87);
    u32 option = a[1], size = 4, value = 0;
    if (option == 9)
        value = 1; // WINHTTP_HANDLE_TYPE_SESSION
    else if (option == 38)
        size = 24;
    else if (option == 41)
        size = http_text_bytes(s->options.agent);
    else if (option == 2 || option == 3 || option == 5 || option == 6)
        value = s->options.timeout[option < 4 ? option - 2 : option - 3];
    else
        return error(12009);
    u32 cap = load(a[3], 4);
    save(a[3], 4, size);
    if (!a[2] || cap < size)
        return error(122);
    if (option == 38)
        return http_proxy_info(a[2], &s->options);
    if (option == 41) {
        memcpy(access_at(a[2], size, W), s->options.agent, size);
        save(a[3], 4, size - 2);
    } else
        save(a[2], 4, value);
    return 1;
}
static u64 winhttp_api(unsigned id, const u64 *a) {
    switch (id) {
    case ApiWinHttpCrackUrl:
        return http_crack(a);
    case ApiWinHttpOpen:
        return http_open(a);
    case ApiWinHttpGetDefaultProxyConfiguration:
        return http_proxy_info(a[0], 0);
    case ApiWinHttpGetIEProxyConfigForCurrentUser:
        return http_user_proxy(a[0]);
    case ApiWinHttpDetectAutoProxyConfigUrl:
        if (!a[1])
            return error(87);
        save(a[1], 8, 0);
        return error(http_discover(a[0]));
    default:
        break;
    }
    HttpSession *s = http_session(a[0]);
    if (!s)
        return error(InvalidHandle);
    switch (id) {
    case ApiWinHttpCloseHandle:
        memset(s, 0, sizeof *s);
        return 1;
    case ApiWinHttpSetTimeouts:
        for (unsigned i = 1; i <= 4; i++)
            if ((int)a[i] < -1)
                return error(87);
        for (unsigned i = 0; i < 4; i++)
            s->options.timeout[i] = a[i + 1];
        return 1;
    case ApiWinHttpQueryOption:
        return http_query_option(s, a);
    case ApiWinHttpGetProxyForUrl:
        return http_find_proxy(a);
    default:
        fail("unsupported WinHTTP call", id);
    }
}
