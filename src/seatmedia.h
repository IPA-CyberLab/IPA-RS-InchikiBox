// A trusted init container, before any guests exist. Read one direct file
// mount, verify the actual bytes, then create the broker's private medium.
// The digest comes from the reviewed plan, never from the mounted volume.
#include "encoding.h"
#include "sha256.h"
static _Noreturn void prepare_msi(const char *source, const char *volume, const char *digest) {
    enum {
        MediaLimit = 1024 * 1024,
        Exclusive = 0x40 | 0x80,
        Mode = Audit == 0xc000003e ? 24 : 16
    };
    if (!prepare_process() || !close_extra_files() || call(Umask, 077, 0, 0) < 0 ||
        !cap_resource(0, 10) || !cap_resource(9, 16ul << 20))
        die("package launch protection");
    if (length(digest) != 64)
        die("expected a package SHA-256");
    int source_fd = open_private_fd(source, Cloexec | NoFollow | Nonblock);
    u8 st[256];
    if (!direct_mount(source_fd, source, 0100000) || call(StatFd, source_fd, st, 0) ||
        (decode(st + Mode, 4) & 0170000) != 0100000)
        die("package must be a regular file mounted directly");
    u64 size = decode(st + 48, 8);
    if (size < 1536 || size > MediaLimit || size % 512)
        die("projected package size");
    long region = sys(Map, 0, size, 3, 0x22, -1);
    if (region < 0)
        die("projected package buffer");
    u8 *bytes = (u8 *)region;
    for (u64 at = 0; at < size;) {
        long n = io(Read, source_fd, bytes + at, size - at);
        if (n <= 0)
            die("short projected package");
        at += n;
    }
    u8 hash[32], extra;
    if (io(Read, source_fd, &extra, 1) || call(Close, source_fd, 0, 0))
        die("projected package changed size");
    Sha256 ctx;
    sha256_begin(&ctx);
    sha256_feed(&ctx, bytes, size);
    sha256_end(&ctx, hash);
    const char *hex = "0123456789abcdef";
    for (unsigned i = 0; i < sizeof hash; i++)
        if (digest[i * 2] != hex[hash[i] >> 4] || digest[i * 2 + 1] != hex[hash[i] & 15])
            die("projected package SHA-256 mismatch");
    int dir = prepare_directory(volume);
    int fd = sys(OpenAt, dir, (long)"Files.msi", 1 | Exclusive | Cloexec | NoFollow, 0400, 0);
    if (fd < 3)
        die("create private package");
    if (!emit(fd, bytes, size) || call(StatFd, fd, st, 0) || decode(st + Mode, 4) != 0100400 ||
        decode(st + 48, 8) != size || call(Close, fd, 0, 0)) {
        call(UnlinkAt, dir, "Files.msi", 0);
        die("write private package");
    }
    quit(0);
}
