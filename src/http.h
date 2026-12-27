// A closed set of HTTP/1.1 requests over a single-use Unix stream.
// In particular, there is no proxying, path decoding, file access, chunked
// request body, keep-alive or retry of a previous input record.
enum { HttpSize = 4096, BodyLimit = 64, SecretSize = 32 };
enum { More, Invalid, Denied, Page, Style, Script, License, Watch, Updates, Events, Disconnect };
typedef struct {
    const u8 *p;
    unsigned n;
} Slice;
typedef struct {
    const char *origin;
    char code[SecretSize + 1], view[SecretSize + 1];
    int floating;
} Access;
typedef struct {
    unsigned route;
    Slice body;
} Request;
static int matches(Slice s, const char *token, int insensitive) {
    unsigned i = 0;
    for (; i < s.n && token[i]; i++) {
        u8 ch = s.p[i];
        if (insensitive && ch >= 'A' && ch <= 'Z')
            ch += 'a' - 'A';
        if (ch != (u8)token[i])
            return 0;
    }
    return i == s.n && !token[i];
}
static int credential(Slice s, const char *value) {
    if (s.n != SecretSize || !*value)
        return 0;
    volatile unsigned diff = 0;
    for (unsigned i = 0; i < SecretSize; i++)
        diff |= s.p[i] ^ value[i];
    return !diff;
}
static int bounded_decimal(Slice s, unsigned limit, unsigned *result) {
    if (!s.n || s.n > 5 || (s.n > 1 && s.p[0] == '0'))
        return 0;
    unsigned n = 0;
    for (unsigned i = 0; i < s.n; i++) {
        if (s.p[i] < '0' || s.p[i] > '9')
            return 0;
        n = n * 10 + s.p[i] - '0';
    }
    *result = n;
    return n <= limit;
}
static unsigned route(Slice s) {
    static const char *lines[] = {[Page] = "GET / HTTP/1.1",
                                  [Style] = "GET /screen.css HTTP/1.1",
                                  [Script] = "GET /screen.js HTTP/1.1",
                                  [License] = "GET /LICENSE HTTP/1.1",
                                  [Watch] = "POST /watch HTTP/1.1",
                                  [Updates] = "POST /updates HTTP/1.1",
                                  [Events] = "POST /events HTTP/1.1",
                                  [Disconnect] = "POST /disconnect HTTP/1.1"};
    for (unsigned i = Page; i <= Disconnect; i++)
        if (matches(s, lines[i], 0))
            return i;
    return Invalid;
}
static int valid_events(Slice body, int floating) {
    for (unsigned i = 0; i < body.n;) {
        unsigned n = input_size(body.p[i]);
        if (n > body.n - i || !valid_layout_record(body.p + i, floating))
            return 0;
        // The relay emits this record after losing a viewer. A browser
        // may request a menu, but cannot synthesize a relay disconnect.
        if (body.p[i] == SwitchRecord && body.p[i + 1] == CancelTracking)
            return 0;
        i += n;
    }
    return body.n != 0;
}
static unsigned parse_http(Slice data, const Access *auth, Request *out) {
    enum { Host, Origin, Authorization, View, ContentLength, ContentType, Fields };
    static const char *fields[Fields] = {"host",        "origin",         "authorization",
                                         "x-seat-view", "content-length", "content-type"};
    Slice values[Fields] = {0};
    unsigned at = 0, kind = 0;
    for (;;) {
        unsigned begin = at;
        while (at < data.n && data.p[at] != '\r') {
            if (data.p[at] < 32 || data.p[at] >= 127)
                return Invalid;
            at++;
        }
        if (at + 1 >= data.n)
            return data.n == HttpSize ? Invalid : More;
        if (data.p[at + 1] != '\n')
            return Invalid;
        Slice line = {data.p + begin, at - begin};
        at += 2;
        if (!begin) {
            kind = route(line);
            if (kind == Invalid)
                return Invalid;
            continue;
        }
        if (!line.n)
            break;
        unsigned colon = 0;
        while (colon < line.n && line.p[colon] != ':') {
            u8 ch = line.p[colon++];
            if (!(ch >= 'a' && ch <= 'z') && !(ch >= 'A' && ch <= 'Z') &&
                !(ch >= '0' && ch <= '9') && ch != '-')
                return Invalid;
        }
        if (!colon || colon == line.n)
            return Invalid;
        Slice name = {line.p, colon};
        if (matches(name, "transfer-encoding", 1) || matches(name, "expect", 1) ||
            matches(name, "upgrade", 1) || matches(name, "content-encoding", 1))
            return Invalid;
        unsigned start = colon + 1;
        while (start < line.n && line.p[start] == ' ')
            start++;
        for (unsigned j = 0; j < Fields; j++) {
            if (matches(name, fields[j], 1)) {
                if (values[j].p)
                    return Invalid;
                values[j] = (Slice){line.p + start, line.n - start};
            }
        }
    }
    unsigned count = 0;
    if (values[ContentLength].p && !bounded_decimal(values[ContentLength], BodyLimit, &count))
        return Invalid;
    if (count + at > HttpSize || data.n > count + at)
        return Invalid;
    // Drain a bounded, well-framed request first, including a stale view's
    // payload. Unread bytes at close could otherwise discard the 403 reply.
    if (data.n < at + count)
        return More;
    if (!matches(values[Host], auth->origin + 7, 0) ||
        ((kind >= Watch || values[Origin].p) && !matches(values[Origin], auth->origin, 0)))
        return Denied;
    if (kind >= Watch) {
        Slice key = values[Authorization];
        if (key.n != SecretSize + 7 || !matches((Slice){key.p, 7}, "Bearer ", 0) ||
            !credential((Slice){key.p + 7, key.n - 7}, auth->code))
            return Denied;
        if (kind != Watch && kind != Updates && !credential(values[View], auth->view))
            return Denied;
        if (!values[ContentLength].p ||
            !matches(values[ContentType], "application/octet-stream", 0))
            return Invalid;
    }
    if ((kind == Events) != !!count)
        return Invalid;
    out->body = (Slice){data.p + at, count};
    if (kind == Events && !valid_events(out->body, auth->floating))
        return Invalid;
    out->route = kind;
    return kind;
}
