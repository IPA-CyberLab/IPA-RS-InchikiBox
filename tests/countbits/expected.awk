# Read bytes in decimal from od. Never pass a full 64-bit input through
# awk's numeric representation. Each report is produced one bit at a time.
function put(value) {
    printf "%02x", value
}
function counts(width, total, first, last, i) {
    total = 0
    first = last = width
    for (i = 0; i < width; i++) {
        if (bit[i]) {
            total++
            if (last == width) last = i
            first = width - i - 1
        }
    }
    if (width != 16) put(total)
    put(first)
    put(last)
}
function reverse(width, i, j, byte) {
    for (i = width - 1; i >= 0; i--) put(data[i])
    for (i = width - 1; i >= 0; i--) {
        byte = 0
        for (j = 0; j < 8; j++)
            byte = byte * 2 + bit[i * 8 + j]
        put(byte)
    }
}
{
    for (p = 1; p <= NF; p++) {
        pos = n++ % 8
        data[pos] = x = $p
        for (b = 0; b < 8; b++) {
            bit[8 * pos + b] = x % 2
            x = int(x / 2)
        }
        if (pos == 7) {
            counts(64)
            counts(32)
            counts(16)
            reverse(8)
            reverse(4)
        }
    }
}
END {
    if (n != 128) exit 1
    print ""
}
