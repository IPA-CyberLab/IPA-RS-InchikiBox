// Offsets are UTF-16 code units. Return slices of the guest URL or
// terminated copies into the caller's individual component buffers.
enum {
    UrlMax = 2048,
    UrlBad = 12005,
    UrlSchemeError = 12006,
};
typedef struct {
    u16 text[UrlMax + 1];
    unsigned start[6], size[6], scheme, port;
} HttpUrl;
static int http_prefix(const u16 *url, const char *want) {
    while (*want) {
        unsigned c = *url++;
        if (c >= 'A' && c <= 'Z')
            c += 32;
        if (c != (unsigned)*want++)
            return 0;
    }
    return 1;
}
static u32 http_parse_url(HttpUrl *url, u64 in, u32 length, int extra) {
    if (!in)
        return 87;
    if (length > UrlMax)
        return UrlBad;
    unsigned end = 0;
    while (!length || end < length) {
        u16 c = load(in + 2 * end, 2);
        if (!c) {
            if (length && end + 1 != length)
                return UrlBad;
            break;
        }
        if (end == UrlMax || c < 32 || c == 127 || c == '\\')
            return UrlBad;
        url->text[end++] = c;
    }
    url->text[end] = 0;
    const u16 *s = url->text;
    unsigned base;
    if (http_prefix(s, "http://")) {
        url->scheme = 1;
        url->port = 80;
        base = 7;
    } else if (http_prefix(s, "https://")) {
        url->scheme = 2;
        url->port = 443;
        base = 8;
    } else {
        for (unsigned i = 0; i < end; ++i)
            if (s[i] == ':')
                return UrlSchemeError;
        return UrlBad;
    }
    url->size[0] = base - 3;
    unsigned path = base, at = 0;
    while (path < end && s[path] != '/' && s[path] != '?' && s[path] != '#') {
        if (s[path] == '@') {
            if (at)
                return UrlBad;
            at = path;
        }
        if (s[path] == ' ')
            return UrlBad;
        ++path;
    }
    if (at) {
        unsigned colon = base;
        while (colon < at && s[colon] != ':')
            colon++;
        url->start[2] = base;
        url->size[2] = colon - base;
        if (colon < at) {
            url->start[3] = colon + 1;
            url->size[3] = at - colon - 1;
        }
        base = at + 1;
    }
    unsigned port = base;
    while (port < path && s[port] != ':') {
        if (s[port] == '[' || s[port] == ']')
            return 50;
        port++;
    }
    if (port == base)
        return UrlBad;
    url->start[1] = base;
    url->size[1] = port - base;
    if (port < path) {
        unsigned n = 0;
        if (++port == path)
            return UrlBad;
        while (port < path) {
            unsigned digit = s[port++] - '0';
            if (digit > 9 || (n = 10 * n + digit) > 65535)
                return UrlBad;
        }
        url->port = n;
    }
    unsigned tail = path;
    while (tail < end && (!extra || (s[tail] != '?' && s[tail] != '#')))
        tail++;
    url->start[4] = path;
    url->size[4] = tail - path;
    url->start[5] = tail;
    url->size[5] = end - tail;
    return 0;
}
static u64 http_crack(const u64 *a) {
    if (!a[3] || load(a[3], 4) != 104)
        return error(87);
    if ((u32)a[2])
        return error(50);
    static const u8 field[] = {8, 24, 40, 56, 72, 88};
    u8 *out = access_at(a[3], 104, R | W);
    HttpUrl url = {0};
    u32 status = http_parse_url(&url, a[0], a[1], decode(out + 96, 4) != 0);
    if (status)
        return error(status);
    u64 ptr[6];
    u32 cap[6];
    int short_buffer = 0;
    for (unsigned i = 0; i < 6; i++) {
        ptr[i] = decode(out + field[i], 8);
        cap[i] = decode(out + field[i] + 8, 4);
        if (ptr[i] && cap[i] <= url.size[i]) {
            encode(out + field[i] + 8, 4, url.size[i] + 1);
            short_buffer = 1;
        }
    }
    if (short_buffer)
        return error(122);
    for (unsigned i = 0; i < 6; i++) {
        unsigned n = url.size[i];
        if (!cap[i])
            continue;
        if (ptr[i]) {
            u8 *p = access_at(ptr[i], 2 * (n + 1), W);
            for (unsigned j = 0; j < n; j++)
                encode(p + 2 * j, 2, url.text[url.start[i] + j]);
            encode(p + 2 * n, 2, 0);
        } else
            encode(out + field[i], 8, n ? a[0] + 2 * url.start[i] : 0);
        encode(out + field[i] + 8, 4, n);
    }
    encode(out + 20, 4, url.scheme);
    encode(out + 36, 2, url.port);
    return 1;
}
