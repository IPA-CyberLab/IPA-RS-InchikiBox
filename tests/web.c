#include "../src/seat_io.h"
#include "../src/input.h"
#include "../src/http.h"
static int floating;
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x)) {                                                                                \
            emit(2, #x "\n", sizeof(#x));                                                          \
            quit(2);                                                                               \
        }                                                                                          \
    } while (0)

#include "updates.h"
#define SITE "127.0.0.1:8841"
#define BASE "http://" SITE
#define TYPE "Content-Type: application/octet-stream\r\n"
#define HOST "Host: " SITE "\r\n"
#define COMMON HOST "Origin: " BASE "\r\n" TYPE
#define FIXED "0123456789abcdef0123456789abcdef"
#define AUTH "Authorization: Bearer " FIXED "\r\n"
#define SESSION "x-Seat-View: " FIXED "\r\n"
#define WATCH "POST /watch HTTP/1.1\r\n" COMMON AUTH
#define CONTROL "POST /events HTTP/1.1\r\n" COMMON AUTH SESSION
#define SIZE "Content-Length: "
#define CHECK_HTTP(data, expected)                                                                 \
    do {                                                                                           \
        Request r;                                                                                 \
        CHECK(parse_http((Slice){(const u8 *)(data), sizeof(data) - 1}, &access, &r) ==            \
              (expected));                                                                         \
    } while (0)
static void unit(void) {
    Access access = {BASE, FIXED, FIXED, 0};
    CHECK_HTTP("GET / HTTP/1.1\r\nhOst: " SITE "\r\n\r\n", Page);
    CHECK_HTTP("GET /x HTTP/1.1\r\n" HOST "\r\n", Invalid);
    CHECK_HTTP("GET / HTTP/1.1\r\n" HOST HOST "\r\n", Invalid);
    CHECK_HTTP("GET / HTTP/1.1\r\nHost: other\r\n\r\n", Denied);
    CHECK_HTTP("GET / HTTP/1.1\r\n" HOST "Origin: null\r\n\r\n", Denied);
    CHECK_HTTP("POST /watch HTTP/1.1\r\n" HOST TYPE AUTH SIZE "0\r\n\r\n", Denied);
    CHECK_HTTP("POST /watch HTTP/1.1\r\n" COMMON SIZE "0\r\n\r\n", Denied);
    CHECK_HTTP(WATCH SIZE "0\r\n\r\n", Watch);
    CHECK_HTTP("POST /updates HTTP/1.1\r\n" COMMON AUTH SIZE "0\r\n\r\n", Updates);
    CHECK_HTTP("POST /updates HTTP/1.1\r\n" COMMON SIZE "0\r\n\r\n", Denied);
    CHECK_HTTP("POST /updates HTTP/1.1\r\n" COMMON AUTH SIZE "1\r\n\r\nA", Invalid);
    CHECK_HTTP(WATCH SIZE "0\r\n" SIZE "0\r\n\r\n", Invalid);
    CHECK_HTTP(WATCH SIZE "00\r\n\r\n", Invalid);
    CHECK_HTTP(WATCH SIZE "0\r\nTransfer-Encoding: chunked\r\n\r\n", Invalid);
    CHECK_HTTP(WATCH SIZE "0\r\n\r\nX", Invalid);
    CHECK_HTTP(WATCH "X: A\nB\r\n\r\n", Invalid);
    CHECK_HTTP(WATCH "X: A\0B\r\n\r\n", Invalid);
    CHECK_HTTP(WATCH "X: A\r\n B\r\n\r\n", Invalid);
    CHECK_HTTP("POST /events HTTP/1.1\r\n" COMMON AUTH SIZE "2\r\n\r\n\0X", Denied);
    CHECK_HTTP(CONTROL SIZE "2\r\n\r\n\x80\x01", Invalid);
    CHECK_HTTP(CONTROL SIZE "6\r\n\r\n\0A\x80\x02\x14\x60", Invalid);
    CHECK_HTTP(CONTROL SIZE "4\r\n\r\n\xc0\0\xe5\x65", Events);
    CHECK_HTTP(CONTROL SIZE "4\r\n\r\n\xc0\0\0\xd8", Invalid);
    CHECK_HTTP(CONTROL SIZE "6\r\n\r\n\xc0\0\xe5\x65\xc1\0", Invalid);
    CHECK_HTTP(CONTROL SIZE "8\r\n\r\n\xd0\2S\0\x81\x09\x06\x0f", Events);
    CHECK_HTTP(CONTROL SIZE "4\r\n\r\n\xd1\4S\0", Invalid);
    CHECK_HTTP(CONTROL SIZE "4\r\n\r\n\xd1\0\0\0", Invalid);
    CHECK_HTTP(CONTROL SIZE "4\r\n\r\n\xd1\1X\1", Invalid);
    CHECK_HTTP(CONTROL SIZE "4\r\n\r\n\xe0\1\0\0", Invalid);
    CHECK_HTTP(CONTROL SIZE "4\r\n\r\n\xe0\4\0\0", Invalid);
    CHECK_HTTP(CONTROL SIZE "4\r\n\r\n\xe0\6\0\0", Invalid);
    CHECK_HTTP(CONTROL SIZE "4\r\n\r\n\xe0\x08\0\0", Invalid);
    access.floating = 1;
    CHECK_HTTP(CONTROL SIZE "4\r\n\r\n\xe0\1\0\0", Events);
    CHECK_HTTP(CONTROL SIZE "6\r\n\r\n\xe0\2\0\0\0X", Events);
    CHECK_HTTP(CONTROL SIZE "6\r\n\r\n\0X\xe0\1\0\1", Invalid);
    CHECK_HTTP(CONTROL SIZE "4\r\n\r\n\xe0\3\0\0", Events);
    CHECK_HTTP(CONTROL SIZE "4\r\n\r\n\xe0\4\0\0", Events);
    CHECK_HTTP(CONTROL SIZE "4\r\n\r\n\xe0\5\0\0", Events);
    CHECK_HTTP(CONTROL SIZE "4\r\n\r\n\xe0\6\0\0", Events);
    CHECK_HTTP(CONTROL SIZE "4\r\n\r\n\xe0\7\0\0", Invalid);
    CHECK_HTTP(CONTROL SIZE "4\r\n\r\n\xe0\x08\0\0", Events);
    CHECK_HTTP(CONTROL SIZE "4\r\n\r\n\xe0\x09\0\0", Invalid);
    CHECK_HTTP(CONTROL SIZE "4\r\n\r\n\xe1\1\0\0", Invalid);
    CHECK_HTTP("POST /events HTTP/1.1\r\n" COMMON AUTH SIZE "4\r\n\r\n\xe0\2\0\0", Denied);
    access.floating = 0;
    CHECK_HTTP(CONTROL SIZE "65\r\n\r\n", Invalid);
    CHECK_HTTP(CONTROL SIZE "0\r\n\r\n", Invalid);
    static const u8 valid[] = CONTROL SIZE "6\r\n\r\n\1A\x80\x02\x14\x50";
    Request r;
    for (unsigned n = 0; n < sizeof valid - 1; n++)
        CHECK(parse_http((Slice){valid, n}, &access, &r) == More);
    CHECK(parse_http((Slice){valid, sizeof valid - 1}, &access, &r) == Events && r.body.n == 6);
    u8 long_header[HttpSize];
    memset(long_header, 'a', sizeof long_header);
    CHECK(parse_http((Slice){long_header, sizeof long_header}, &access, &r) == Invalid);
    access.view[0] = 0;
    CHECK_HTTP(CONTROL SIZE "2\r\n\r\n\0", More);
    CHECK_HTTP(CONTROL SIZE "2\r\n\r\n\0A", Denied);
}
typedef struct {
    int fd;
    u8 data[4096];
    unsigned at, end;
} Stream;
static long take(Stream *s, void *dst, unsigned count) {
    unsigned n = s->end - s->at;
    if (!n)
        return io(Read, s->fd, dst, count);
    if (n > count)
        n = count;
    memcpy(dst, s->data + s->at, n);
    s->at += n;
    return n;
}
static void receive(Stream *s, u8 *dst, unsigned count) {
    while (count) {
        long n = take(s, dst, count);
        CHECK(n > 0);
        dst += n;
        count -= n;
    }
}
static const char *directory;
static char key[SecretSize + 1], view_id[SecretSize + 1];
static void send_text(int fd, const char *s) {
    CHECK(emit(fd, s, length(s)));
}
static const char *after(const char *s, const char *pattern) {
    for (unsigned i = 0; s[i]; i++) {
        unsigned j = 0;
        while (pattern[j] && s[i + j] == pattern[j])
            j++;
        if (!pattern[j])
            return s + i + j;
    }
    return 0;
}
static void reply(Stream *s, unsigned status, char *view) {
    char headers[2048];
    unsigned n = 0;
    for (;;) {
        if (s->end == s->at) {
            long got = io(Read, s->fd, s->data, sizeof s->data);
            CHECK(got > 0);
            s->end = got;
            s->at = 0;
        }
        CHECK(n < sizeof headers - 1);
        headers[n++] = s->data[s->at++];
        if (n >= 4 && matches((Slice){(u8 *)headers + n - 4, 4}, "\r\n\r\n", 0))
            break;
    }
    headers[n] = 0;
    CHECK(n >= 13 && matches((Slice){(u8 *)headers, 9}, "HTTP/1.1 ", 0));
    unsigned actual;
    CHECK(bounded_decimal((Slice){(u8 *)headers + 9, 3}, 999, &actual) && actual == status);
    CHECK(after(headers, "Referrer-Policy: same-origin"));
    CHECK(after(headers, "frame-ancestors 'none'") && after(headers, "Cache-Control: no-store"));
    CHECK(!after(headers, "Access-Control-Allow-Origin:") && !after(headers, key));
    const char *id = after(headers, "X-Seat-View: ");
    CHECK(!!after(headers, "X-Seat-Layout: workspace\r\n") == (view && floating));
    if (view) {
        CHECK(id && length(id) >= SecretSize && id[SecretSize] == '\r');
        memcpy(view, id, SecretSize);
    } else
        CHECK(!id);
}
// This path only exercises the isolated test link. No address besides
// 127.0.0.1 can be supplied. The production viewer uses a Unix socket.
static unsigned loop_port;
static int connect_web(void) {
    if (!loop_port)
        return named_endpoint(directory, 0, &web_addr);
    struct {
        u16 family, port;
        u8 ip[4], zero[8];
    } loop = {2, (loop_port >> 8) | (loop_port << 8), {127, 0, 0, 1}, {0}};
    int fd = call(Socket, 2, 1 | Cloexec, 0);
    CHECK(fd >= 3 && !call(Connect, fd, &loop, sizeof loop));
    return fd;
}
static Stream post(const char *name, const char *view, const u8 *events, unsigned n,
                   unsigned status) {
    Stream s = {.fd = connect_web()};
    send_text(s.fd, "POST /");
    send_text(s.fd, name);
    if (loop_port) {
        send_text(s.fd, " HTTP/1.1\r\nHost: 127.0.0.1:");
        send_text(s.fd, directory);
        send_text(s.fd, "\r\nOrigin: http://127.0.0.1:");
        send_text(s.fd, directory);
        send_text(s.fd, "\r\n" TYPE);
    } else
        send_text(s.fd, " HTTP/1.1\r\n" COMMON);
    send_text(s.fd, "Authorization: Bearer ");
    CHECK(emit(s.fd, key, SecretSize));
    send_text(s.fd, "\r\n");
    if (view) {
        send_text(s.fd, "X-Seat-View: ");
        CHECK(emit(s.fd, view, SecretSize));
        send_text(s.fd, "\r\n");
    }
    send_text(s.fd, SIZE);
    CHECK(n <= 64);
    if (n >= 10) {
        u8 tens = '0' + n / 10;
        CHECK(emit(s.fd, &tens, 1));
    }
    u8 digit = '0' + n % 10;
    CHECK(emit(s.fd, &digit, 1));
    send_text(s.fd, "\r\n\r\n");
    for (unsigned i = 0; i < n; i++)
        CHECK(emit(s.fd, events + i, 1));
    reply(&s, status, status == 200 ? view_id : 0);
    if (status != 200) {
        u8 c;
        CHECK(!take(&s, &c, 1));
        call(Close, s.fd, 0, 0);
    }
    return s;
}
static void pixels(Stream *s, unsigned serial) {
    if (!serial)
        receive(s, frame, FrameSize);
    else {
        receive(s, packet, 12);
        unsigned body = decode(packet + 4, 4);
        CHECK(body && body < FrameSize - 12);
        receive(s, packet + 12, body);
        CHECK(unpack(body + 12, serial));
    }
    validate(frame);
}
static void picture(Stream *s, int pressed, unsigned serial) {
    pixels(s, serial);
    u8 *pixel = frame + 14 + 3 * (73 * 320 + 3);
    CHECK(pixel[0] == (pressed ? 0x22 : 0xef) && pixel[1] == (pressed ? 0x51 : 0xe9));
}
// The script advances only after checking the complete reconstructed P6.
// Control bytes are local to this test pipe and never reach the runtime.
static _Noreturn void wide_viewer(const char *other) {
    wide_screen = 1;
    Stream in = {.fd = 0};
    receive(&in, (u8 *)key, SecretSize);
    Stream view = post("updates", 0, 0, 0, 200);
    unsigned serial = 1;
    post("events", view_id, (u8[]){129, 0x51, 255, 128}, 4, 400);
    for (;;) {
        u8 n;
        receive(&in, &n, 1);
        if (n == 0) {
            pixels(&view, serial++);
            CHECK(emit(1, frame, FrameSize));
        } else if (n <= 64) {
            u8 events[64];
            receive(&in, events, n);
            post("events", view_id, events, n, 204);
        } else if (n == 253 && other) {
            // Keep the real credentials and live view, changing only
            // which session's Unix socket receives these requests.
            const char *own = directory;
            directory = other;
            post("watch", 0, 0, 0, 403);
            post("updates", 0, 0, 0, 403);
            post("events", view_id, (u8[]){0, 27}, 2, 403);
            post("events", view_id, (u8[]){SwitchRecord, SwitchNext, 0, 0}, 4, 403);
            post("events", view_id, (u8[]){SwitchRecord, RequestMinimize, 0, 0}, 4, 403);
            post("disconnect", view_id, 0, 0, 403);
            directory = own;
            CHECK(emit(1, "R", 1));
        } else {
            CHECK(n == 254 || n == 255);
            post("disconnect", view_id, 0, 0, 204);
            call(Close, view.fd, 0, 0);
            if (n == 255)
                quit(0);
            char old[SecretSize + 1];
            memcpy(old, view_id, sizeof old);
            view = post("updates", 0, 0, 0, 200);
            CHECK(!equal(old, view_id));
            post("events", old, (u8[]){0, 'A'}, 2, 403);
            post("events", old, (u8[]){SwitchRecord, SwitchPrevious, 0, 0}, 4, 403);
            post("events", old, (u8[]){SwitchRecord, RequestMaximize, 0, 0}, 4, 403);
            memset(frame, 0xcc, FrameSize);
            serial = 1;
        }
    }
}
void boot(long *a) {
    char **argv = (char **)(a + 1);
    if (a[0] == 1) {
        unit();
        test_pixels();
        wide_screen = 1;
        test_pixels();
        quit(0);
    }
    if (a[0] == 2 && (equal(argv[1], "--updates") || equal(argv[1], "--updates-wide"))) {
        wide_screen = equal(argv[1], "--updates-wide");
        Stream in = {.fd = 0};
        for (unsigned serial = 1;; serial++) {
            long n = take(&in, source, FrameSize);
            if (!n)
                quit(serial == 1);
            CHECK(n > 0);
            receive(&in, source + n, FrameSize - n);
            validate(source);
            n = round_trip(serial);
            CHECK(emit(1, packet, n));
        }
    }
    directory = argv[1];
    if (a[0] == 3 && (equal(argv[2], "--test-loop-viewer") || equal(argv[2], "--test-loop-wide"))) {
        CHECK(bounded_decimal((Slice){(u8 *)directory, length(directory)}, 65535, &loop_port) &&
              loop_port >= 1024);
        floating = equal(argv[2], "--test-loop-viewer");
        wide_viewer(0);
    }
    if ((a[0] == 3 || a[0] == 4) &&
        (equal(argv[2], "--wide-viewer") || equal(argv[2], "--workspace-viewer"))) {
        floating = equal(argv[2], "--workspace-viewer");
        wide_viewer(a[0] == 4 ? argv[3] : 0);
    }
    if (a[0] == 3) {
        Stream s = {.fd = named_endpoint(directory, 0, &web_addr)};
        send_text(s.fd, "GET /");
        send_text(s.fd, argv[2]);
        send_text(s.fd, " HTTP/1.1\r\n" HOST "\r\n");
        key[0] = 1;
        reply(&s, 200, 0);
        long n;
        while ((n = take(&s, frame, FrameSize)) > 0)
            CHECK(emit(1, frame, n));
        CHECK(n == 0);
        quit(0);
    }
    Stream in = {.fd = 0};
    receive(&in, (u8 *)key, SecretSize);
    key[0] ^= 1;
    post("watch", 0, 0, 0, 403);
    post("updates", 0, 0, 0, 403);
    key[0] ^= 1;
    Stream first = post("watch", 0, 0, 0, 200);
    picture(&first, 0, 0);
    post("watch", 0, 0, 0, 409);
    post("updates", 0, 0, 0, 409);
    post("events", view_id, (u8[]){0, 'A', 128, 2, 160, 80}, 6, 400);
    post("events", view_id, (u8[]){128, 2, 20, 80}, 4, 204);
    picture(&first, 1, 0);
    post("disconnect", view_id, 0, 0, 204);
    CHECK(!take(&first, frame, 1));
    call(Close, first.fd, 0, 0);
    char old[SecretSize + 1];
    memcpy(old, view_id, sizeof old);
    Stream next = post("updates", 0, 0, 0, 200);
    CHECK(!equal(old, view_id));
    unsigned serial = 1;
    pixels(&next, serial++);
    if (frame[14 + 3 * (73 * 320 + 3)] == 0x22)
        picture(&next, 0, serial++);
    post("events", old, (u8[]){0, 'B'}, 2, 403);
    post("disconnect", old, 0, 0, 403);
    post("events", view_id, (u8[]){129, 2, 60, 80, 129, 3, 60, 80}, 8, 204);
    do {
        picture(&next, 0, serial++);
    } while (frame[14 + 3 * (73 * 320 + 203)] == 0x22);
    CHECK(packet[3] == 2);
    post("disconnect", view_id, 0, 0, 204);
    call(Close, next.fd, 0, 0);
    Stream reconnected = post("updates", 0, 0, 0, 200);
    memset(frame, 0xff, FrameSize);
    picture(&reconnected, 0, 1);
    CHECK(emit(1, frame, FrameSize));
    // One invalid scalar rejects the entire group, including the initial A.
    post("events", view_id, (u8[]){192, 0, 'A', 0, 192, 0, 0, 0xd8}, 8, 400);
    post("events", view_id, (u8[]){192, 0, 0xe5, 0x65, 192, 0, 0x2c, 0x67}, 8, 204);
    post("events", view_id, (u8[]){192, 0, 0x9e, 0x8a, 0, 0x71}, 6, 204);
    post("disconnect", view_id, 0, 0, 204);
    call(Close, reconnected.fd, 0, 0);
    quit(0);
}
