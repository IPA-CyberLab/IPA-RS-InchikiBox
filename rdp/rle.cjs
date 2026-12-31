// MS-RDPBCGR 2.2.9.1.1.3.1.2.4. Only COLOR_RUN and COLOR_IMAGE orders.
// No reference to a previous bitmap or another connection's data. Keep
// each order inside one row, including the special first scanline.
'use strict';
const {check} = require('./wire.cjs');

function encode(pixels, width, unit, target) {
    const stride = width * unit;
    check((unit === 2 || unit === 3) && Number.isInteger(width) &&
        width > 0 && width <= 1024 && !(width & 3) && pixels.length > 0 &&
        pixels.length <= 12288 && !(pixels.length % stride) && target.length >= pixels.length,
        'RLE bitmap extent');

    return interleaved(pixels, unit, target, 0, stride, stride, pixels.length, false);
}

// Read RGB directly from its top-down surface. Convert just the pixels
// carried on the wire. Negative pitch visits the bottom row first.
function encodeRgb(pixels, offset, pitch, w, h, target) {
    const stride = w * 3, length = stride * h;
    const bottom = offset + pitch * (h - 1);
    check(Number.isInteger(w) && Number.isInteger(h) && Number.isSafeInteger(offset) &&
        Number.isSafeInteger(pitch) && w > 0 && w <= 1024 && !(w & 3) && h > 0 && offset >= 0 &&
        pitch >= stride && offset % pitch + stride <= pitch &&
        bottom + stride <= pixels.length && length <= 12288 &&
        length <= target.length, 'RGB bitmap extent');
    return interleaved(pixels, 3, target, bottom, -pitch, stride, length, true);
}

function interleaved(pixels, unit, target, startRow, pitch, stride, total, rgb) {
    let used = 0;
    function order(kind, from, length) {
        const count = length / unit;
        const size = kind === 3 ? unit : length;
        const bytes = count <= 31 ? 1 : count <= 287 ? 2 : 3;
        // Include the mandatory header in the savings test. Stop before
        // writing if a raw bitmap is as small or smaller.
        if (used + bytes + size + 8 >= total) return false;
        if (bytes === 1) {
            target[used++] = (kind << 5) | count;
        } else if (bytes === 2) {
            target[used++] = kind << 5;
            target[used++] = count - 32;
        } else {
            target[used++] = 0xf0 | kind;
            target[used++] = count;
            target[used++] = count >> 8;
        }
        if (rgb) {
            for (const end = from + size; from < end; from += 3) {
                target[used++] = pixels[from + 2];
                target[used++] = pixels[from + 1];
                target[used++] = pixels[from];
            }
        } else if (kind === 3) {
            target[used++] = pixels[from];
            target[used++] = pixels[from + 1];
            if (unit === 3) target[used++] = pixels[from + 2];
        } else if (length <= 24) {
            for (let k = 0; k < length; k++) target[used++] = pixels[from + k];
        } else {
            target.set(pixels.subarray(from, from + length), used);
            used += length;
        }
        return true;
    }

    for (let row = startRow, n = 0; n < total; n += stride, row += pitch) {
        const end = row + stride;
        let plain = row, i = row;
        while (i < end) {
            const start = i;
            i += unit;
            while (i < end && pixels[i] === pixels[start] && pixels[i + 1] === pixels[start + 1] &&
                (unit === 2 || pixels[i + 2] === pixels[start + 2])) i += unit;
            if (i - start < 3 * unit) continue;
            if (plain < start && !order(4, plain, start - plain)) return 0;
            if (!order(3, start, i - start)) return 0;
            plain = i;
        }
        if (plain < end && !order(4, plain, end - plain)) return 0;
    }
    return used;
}

// MS-RDPEGDI 2.2.2.5.1 and 3.1.9.2. Source is bottom-up, opaque BGRA.
// Only the first line of each plane is absolute. Keep just one line of
// delta codes and never reference pixels from a previous rectangle.
function planar(pixels, width, target, line, skipAlpha) {
    const stride = width * 4;
    check(Number.isInteger(width) && width > 0 && width <= 1024 &&
        pixels.length > 0 && pixels.length <= 12288 && !(pixels.length % stride) &&
        target.length >= pixels.length && line.length >= width, 'planar bitmap extent');
    const limit = pixels.length - 8;
    if (limit <= 1) return 0;
    let used = 0;
    target[used++] = skipAlpha ? 0x30 : 0x10; // lossless, RLE, optional NA
    for (let channel = skipAlpha ? 2 : 3; channel >= 0; channel--) {
        for (let y = 0; y < pixels.length; y += stride) {
            for (let x = 0, i = y + channel; x < width; x++, i += 4) {
                if (!y) line[x] = pixels[i];
                else {
                    const delta = (pixels[i] - pixels[i - stride]) << 24 >> 24;
                    line[x] = (delta << 1) ^ (delta >> 7);
                }
            }
            let first = 0, pos = 0;
            while (pos < width) {
                const value = line[pos++];
                // At the start of each line the implicit value is zero.
                // Consecutive identical source rows often need only runs.
                const start = pos === 1 && !value ? 0 : pos;
                while (pos < width && line[pos] === value) pos++;
                const repeat = pos - start;
                if (repeat < 3 && pos < width) continue;
                // Attach runs of 3..15 to the preceding literal block.
                // The last literal is also the seed for longer runs.
                const end = repeat < 3 ? pos : start;
                let run = pos - end;
                while (first < end) {
                    const count = Math.min(15, end - first);
                    if (used + count + 1 >= limit) return 0;
                    let code = count << 4;
                    if (first + count === end && run <= 15) {
                        code |= run;
                        run = 0;
                    }
                    target[used++] = code;
                    for (let k = 0; k < count; k++) target[used++] = line[first++];
                }
                // Low nibbles 1 and 2 repurpose the high nibble to
                // extend the run. Never leave a tail of just 1 or 2.
                while (run) {
                    if (used + 1 >= limit) return 0;
                    const count = run <= 47 ? run : Math.min(47, run - 3);
                    target[used++] = count <= 15 ? count : ((count & 15) << 4) | (count >> 4);
                    run -= count;
                }
                first = pos;
            }
        }
    }
    return used;
}
module.exports = {encode, encodeRgb, planar};
