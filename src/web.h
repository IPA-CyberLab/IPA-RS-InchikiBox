// Trusted viewer helper. It only listens on DIR/web. The separate seat
// relay still controls the display, guest lifetimes and input cancellation.
#include "http.h"
#include "updates.h"
#define ASSET(name, file)                                                                          \
    asm(".pushsection .rodata\n" #name ":\n.incbin \"" file "\"\n" #name "End:\n.popsection");     \
    extern const u8 name[], name##End[]
ASSET(page, "web/index.html");
ASSET(css, "web/screen.css");
ASSET(js, "web/screen.js");
ASSET(license, "LICENSE");
#undef ASSET
#define BYTES(name) ((Slice){name, (u64)name##End - (u64)name})
enum { Connections = 8, Timeout = 5000 };
typedef struct {
    int fd, writing;
    u64 deadline;
    unsigned count;
    Slice reply, body;
    u8 buffer[HttpSize];
} Connection;
static Connection peers[Connections], *watcher;
static Access auth;
static int display = -1;
static unsigned packed, partial_frame, serial;
static u64 milliseconds(void) {
    long time[2];
    if (call(Clock, 1, time, 0))
        die("web clock");
    return (u64)time[0] * 1000 + time[1] / 1000000;
}
static void fresh_code(char *out) {
    static const char digits[] = "0123456789abcdef";
    u8 random[SecretSize / 2];
    long n;
    do {
        n = call(GetRandom, random, sizeof random, 0);
    } while (n == -4);
    if (n != sizeof random)
        die("random");
    for (unsigned i = 0; i < sizeof random; i++) {
        out[i * 2] = digits[random[i] >> 4];
        out[i * 2 + 1] = digits[random[i] & 15];
    }
    out[SecretSize] = 0;
}
static void close_peer(Connection *p) {
    if (p == watcher) {
        call(Close, display, 0, 0);
        display = -1;
        watcher = 0;
        memset(auth.view, 0, sizeof auth.view);
    }
    call(Close, p->fd, 0, 0);
    memset(p, 0, sizeof *p);
    p->fd = -1;
}
static int link_display(void) {
    int fd = call(Socket, 1, 1 | Nonblock | Cloexec, 0);
    if (fd < 0)
        return 0;
    if (call(Connect, fd, &addr, sizeof addr) || !same_uid(fd)) {
        call(Close, fd, 0, 0);
        return 0;
    }
    display = fd;
    return 1;
}
// This helper emits only constants and freshly generated server values.
// No part of the request is reflected.
static void append_header(Connection *p, const char *s) {
    unsigned n = length(s);
    if (n > sizeof p->buffer - p->reply.n)
        die("response overflow");
    memcpy(p->buffer + p->reply.n, s, n);
    p->reply.n += n;
}
static void response(Connection *p, const char *status, const char *mime, Slice body) {
    p->writing = 1;
    p->body = body;
    p->reply = (Slice){p->buffer, 0};
    append_header(p, "HTTP/1.1 ");
    append_header(p, status);
    append_header(p, "\r\nConnection: close\r\nCache-Control: no-store\r\n"
                     "X-Content-Type-Options: nosniff\r\nReferrer-Policy: same-origin\r\n"
                     "X-Frame-Options: DENY\r\nCross-Origin-Resource-Policy: same-origin\r\n"
                     "Cross-Origin-Opener-Policy: same-origin\r\n"
                     "Content-Security-Policy: default-src 'none'; script-src 'self'; "
                     "style-src 'self'; connect-src 'self'; frame-ancestors 'none'; "
                     "base-uri 'none'; form-action 'none'\r\n");
    if (mime) {
        append_header(p, "Content-Type: ");
        append_header(p, mime);
        append_header(p, "\r\n");
    }
    if (p == watcher) {
        if (workspace)
            append_header(p, "X-Seat-Layout: workspace\r\n");
        append_header(p, "X-Seat-View: ");
        append_header(p, auth.view);
        append_header(p, "\r\n");
    }
    append_header(p, "\r\n");
}
static void status_only(Connection *p, const char *status) {
    response(p, status, 0, (Slice){0});
}
static void handle_http(Connection *p) {
    Request r;
    switch (parse_http((Slice){p->buffer, p->count}, &auth, &r)) {
    case More:
        return;
    case Page:
        response(p, "200 OK", "text/html; charset=utf-8", BYTES(page));
        return;
    case Style:
        response(p, "200 OK", "text/css; charset=utf-8", BYTES(css));
        return;
    case Script:
        response(p, "200 OK", "text/javascript; charset=utf-8", BYTES(js));
        return;
    case License:
        response(p, "200 OK", "text/plain; charset=utf-8", BYTES(license));
        return;
    case Watch:
    case Updates:
        if (watcher)
            return status_only(p, "409 Conflict");
        if (!link_display())
            return status_only(p, "503 Service Unavailable");
        watcher = p;
        packed = r.route == Updates;
        serial = partial_frame = 0;
        fresh_code(auth.view);
        response(p, "200 OK", "application/octet-stream", (Slice){0});
        return;
    case Events:
        // Send a fully validated, bounded batch once. A partial delivery
        // requires a detach so the next message cannot complete old bytes.
        if (io(SendTo, display, r.body.p, r.body.n) != r.body.n) {
            close_peer(watcher);
            return status_only(p, "503 Service Unavailable");
        }
        return status_only(p, "204 No Content");
    case Disconnect:
        close_peer(watcher);
        return status_only(p, "204 No Content");
    case Denied:
        return status_only(p, "403 Forbidden");
    default:
        return status_only(p, "400 Bad Request");
    }
}
#undef BYTES
static void peer_step(Connection *p, unsigned ready, u64 now) {
    if (p->deadline <= now || (ready & ~(Input | Output)))
        return close_peer(p);
    if (ready & Input) {
        if (p->writing)
            return close_peer(p);
        long n = io(Read, p->fd, p->buffer + p->count, sizeof p->buffer - p->count);
        if (n <= 0) {
            if (n != -11)
                close_peer(p);
            return;
        }
        p->count += n;
        handle_http(p);
    }
    if (ready & Output) {
        Slice *data = p->reply.n ? &p->reply : &p->body;
        long n = io(SendTo, p->fd, data->p, data->n);
        if (n <= 0) {
            if (n != -11)
                close_peer(p);
            return;
        }
        data->n -= n;
        data->p += n;
        if (!p->reply.n && !p->body.n) {
            if (p != watcher)
                return close_peer(p);
            p->deadline = ~0ul; // No polling or periodic wakeups while idle.
        }
    }
}
static void web_loop(int listener) {
    for (unsigned i = 0; i < Connections; i++)
        peers[i].fd = -1;
    for (;;) {
        PollFd fds[Connections + 3] = {{0, Input, 0}, {listener, Input, 0}, {-1, Input, 0}};
        u64 deadline = ~0ul;
        for (unsigned i = 0; i < Connections; i++) {
            Connection *p = &peers[i];
            fds[3 + i] = (PollFd){p->fd, Input, 0};
            if (p->fd >= 0) {
                if (p->reply.n || p->body.n)
                    fds[3 + i].events |= Output;
                else if (p == watcher)
                    fds[2].fd = display;
                if (p->deadline < deadline)
                    deadline = p->deadline;
            }
        }
        u64 now = milliseconds();
        u64 wait = deadline <= now ? 0 : deadline - now;
        long t[2] = {wait / 1000, (wait % 1000) * 1000000};
        long result = call(Poll, fds, Connections + 3, deadline == ~0ul ? 0 : t);
        if (result == -4)
            continue;
        if (result < 0)
            die("web poll");
        if (fds[0].ready)
            return;
        now = milliseconds();
        // The relay already retains only the latest completed desktop
        // frame. Pause socket reads during backpressure, never splice frames.
        if (fds[2].ready) {
            long n = io(Read, display, incoming + partial_frame, FrameSize - partial_frame);
            if (n > 0) {
                watcher->deadline = now + Timeout;
                if (!packed)
                    watcher->body = (Slice){incoming, n};
                else if ((partial_frame += n) == FrameSize) {
                    validate(incoming);
                    unsigned size =
                        encode_frame(sending, incoming, serial ? latest : 0, serial + 1);
                    watcher->body = (Slice){sending, size};
                    u8 *swap = latest;
                    latest = incoming;
                    incoming = swap;
                    partial_frame = 0;
                    serial++;
                }
            } else if (n != -11)
                close_peer(watcher);
        }
        for (unsigned i = 0; i < Connections; i++) {
            if (peers[i].fd >= 0)
                peer_step(&peers[i], fds[3 + i].ready, now);
        }
        if (fds[1].ready) {
            int fd = sys(Accept4, listener, 0, 0, Cloexec | Nonblock, 0);
            if (fd == -4 || fd == -11)
                continue;
            if (fd < 0)
                die("web accept");
            unsigned i = 0;
            while (i < Connections && peers[i].fd >= 0)
                i++;
            if (i == Connections || !same_uid(fd))
                call(Close, fd, 0, 0);
            else {
                peers[i].fd = fd;
                peers[i].deadline = now + Timeout;
            }
        }
    }
}
static _Noreturn void web(const char *path, const char *port) {
    char origin[32] = "http://127.0.0.1:";
    unsigned number;
    u64 n = length(port);
    if (!bounded_decimal((Slice){(const u8 *)port, n}, 65535, &number) || number < 1024)
        die("local port must be 1024..65535");
    memcpy(origin + length(origin), port, n + 1);
    auth.origin = origin;
    int listener = named_endpoint(path, 1, &web_addr);
    if (call(ChdirFd, bound, 0, 0))
        die("web directory");
    fresh_code(auth.code);
    if (!emit(1, origin, length(origin)) || !emit(1, "/\n", 2) || !emit(1, auth.code, SecretSize) ||
        !emit(1, "\n", 1))
        die("write web endpoint");
    web_loop(listener);
    remove_socket();
    quit(0);
}
