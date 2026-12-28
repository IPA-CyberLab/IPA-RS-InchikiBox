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

    let used = 0;
    function order(kind, from, length) {
        const count = length / unit;
        const size = kind === 3 ? unit : length;
        const bytes = count <= 31 ? 1 : count <= 287 ? 2 : 3;
        // Include the mandatory header in the savings test. Stop before
        // writing if a raw bitmap is as small or smaller.
        if (used + bytes + size + 8 >= pixels.length) return false;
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
        if (kind === 3) {
            target[used++] = pixels[from];
            target[used++] = pixels[from + 1];
            if (unit === 3) target[used++] = pixels[from + 2];
        } else {
            target.set(pixels.subarray(from, from + length), used);
            used += length;
        }
        return true;
    }

    for (let row = 0; row < pixels.length; row += stride) {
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
module.exports = {encode};
