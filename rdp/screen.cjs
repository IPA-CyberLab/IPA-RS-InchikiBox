// Server-side RGB display. The private seat sends RGB deltas, while
// MS-RDPBCGR 2.2.9.1.1.3.1.2 carries bottom-up rectangles with BGR pixels.
'use strict';
const {check, bytes, cat, words} = require('./wire.cjs');
const {buttons} = require('./input.cjs');
const {shareData, width, height, stripHeight, loginOffset} = require('./protocol.cjs');
const {encode, encodeRgb, planar} = require('./rle.cjs');
const rowBytes = width * 3, rgbBytes = rowBytes * height;

// This page belongs to the gateway. It must never contain guest data, a
// username, an authentication code or the value of a key that was typed.
const sea = 0x00665a, empty = 0xcad6d2;
function mark(rgb, i, filled) {
    const x = 364 + 16 * i + 12 * (i >> 3), color = filled ? sea : empty;
    const pixel = bytes(color >> 16, color >> 8, color);
    for (let y = 223; y < 231; y++) {
        const p = rowBytes * (y + loginOffset) + 3 * x;
        rgb.fill(pixel, p, p + 24);
    }
}
function canvas(font, rgb) {
    check(font.length >= 8 && font.toString('ascii', 0, 4) === 'IBF1' &&
        font.readUInt32LE(4) * 38 + 8 === font.length, 'bad terminal font');
    function box(x, y, w, h, color) {
        check(x >= 0 && y >= 0 && w >= 0 && h >= 0 && x + w <= width && (y + h) * rowBytes <= rgb.length,
            'gateway drawing bounds');
        const pixel = bytes(color >> 16, color >> 8, color);
        for (let j = y; j < y + h; j++) rgb.fill(pixel, j * rowBytes + x * 3, j * rowBytes + (x + w) * 3);
    }
    function label(x, y, text, color, zoom = 1) {
        for (const ch of text) {
            const code = ch.codePointAt(0);
            let a = 0, b = font.readUInt32LE(4);
            while (a < b) {
                const i = (a + b) >> 1;
                if (font.readUInt32LE(8 + i * 38) < code) a = i + 1;
                else b = i;
            }
            const at = 8 + a * 38;
            check(at < font.length && font.readUInt32LE(at) === code, 'missing terminal glyph');
            const advance = font.readUInt16LE(at + 4);
            for (let r = 0; r < 16; r++) {
                const bits = font.readUInt16LE(at + 6 + 2 * r);
                for (let j = 0; j < advance; j++)
                    if (bits & (1 << j)) box(x + j * zoom, y + r * zoom, zoom, zoom, color);
            }
            x += advance * zoom;
        }
    }
    return {box, label};
}
function loginPage(font, failed, rgb) {
    const {box, label} = canvas(font, rgb.subarray(loginOffset * rowBytes));
    const ink = 0x18343a, paper = 0xfffcf4, gold = 0xebb657;
    rgb.fill(bytes(ink >> 16, ink >> 8, ink));
    box(48, 36, 928, 312, paper);
    box(48, 36, 252, 312, sea);
    box(48, 36, 7, 312, gold);
    // Two window outlines, matching the colors of the two guest programs.
    box(82, 85, 90, 65, paper);
    box(87, 98, 80, 47, sea);
    box(119, 113, 90, 65, gold);
    box(124, 126, 80, 47, ink);
    label(82, 200, 'InchikiBox', paper, 2);
    label(82, 296, 'RDP   /   TLS', paper);
    label(344, 74, '接続コードを入力', ink, 2);
    label(344, 131, '起動した端末に表示された 32 桁の英数字を入力してください。', ink);
    label(344, 155, 'Windows のパスワードは入力しないでください。', ink);
    box(344, 194, 580, 66, 0xd7e5df);
    box(345, 195, 578, 64, 0xffffff);
    for (let i = 0; i < 32; i++) mark(rgb, i, false);
    box(780, 282, 144, 40, sea);
    label(803, 294, 'Enter   接続', paper);
    label(344, 294, failed ? 'コードを確認し、もう一度入力してください。' :
        'Backspace で 1 文字戻ります。', failed ? 0xa93d2b : ink);
}

// The diff generator may still be sending target relative to previous.
// The newest unsent frame can be replaced, even under back pressure.
class Login {
    constructor(font) {
        this.font = font;
        this.pages = [];
    }
    render(count, failed = false, previous, target) {
        check(Number.isInteger(count) && count >= 0 && count <= 32, 'login marker count');
        let page = this.pages.find(p => p.rgb !== previous && p.rgb !== target);
        if (!page) {
            check(this.pages.length < 3, 'login buffer limit');
            page = {rgb: Buffer.alloc(rgbBytes)};
            this.pages.push(page);
        }
        if (page.failed !== failed) {
            loginPage(this.font, failed, page.rgb);
            page.count = 0;
            page.failed = failed;
        }
        while (page.count < count) mark(page.rgb, page.count++, true);
        while (page.count > count) mark(page.rgb, --page.count, false);
        return page.rgb;
    }
}
// This is a control strip of the RDP gateway, outside the guest's surface.
// It becomes interactive only when the authenticated attachment produces
// an image. No button, even when pressed during a drag, injects a pointer.
function strip(font, active) {
    const rgb = Buffer.alloc(stripHeight * rowBytes);
    const {box, label} = canvas(font, rgb);
    const ink = 0x142e39, paper = 0xf8f7f0, sea = 0x78dbc4, gold = 0xffcf7c;
    box(0, 0, width, stripHeight, active ? ink : 0x18343a);
    if (!active) return rgb;
    box(0, 0, width, 1, 0x5e7d86);
    box(20, 13, 20, 16, sea);
    box(22, 17, 16, 10, ink);
    box(28, 20, 20, 16, gold);
    box(30, 24, 16, 10, ink);
    label(60, 16, 'InchikiBox', paper);
    for (const {x, w, action, label: text} of buttons) {
        const bright = action === 25;
        const bg = bright ? gold : action <= 2 ? 0x16675f : 0x2b4752;
        const fg = bright ? ink : paper;
        box(x + 2, 7, w - 4, 34, bg);
        box(x, 9, w, 30, bg);
        const left = x + ((w - text.length * 16 - 20) >> 1);
        label(left + 20, 16, text, fg);
        const pen = action <= 2 ? 0xbff9eb : bright ? ink : 0xadd8e3;
        if (action <= 2) {
            for (let i = -5; i <= 5; i++)
                box(left + 5 + (action === 1 ? -1 : 1) * (Math.abs(i) - 3), 24 + i, 2, 1, pen);
        } else if (action === 3) box(left, 28, 12, 2, pen);
        else if (action === 4) {
            box(left, 18, 12, 12, pen);
            box(left + 1, 21, 10, 8, bg);
        } else if (action === 5) {
            box(left + 3, 17, 10, 10, pen);
            box(left + 4, 19, 8, 7, bg);
            box(left, 20, 10, 10, pen);
            box(left + 1, 22, 8, 7, bg);
        } else if (action === 6) {
            for (let row = 19; row <= 29; row += 5) box(left, row, 12, 2, pen);
        } else label(left - 1, 16, 'あ', pen);
    }
    return rgb;
}
function bitmap(rgb, depth, x, y, w, h, scratch, pixels, origin, output, line) {
    const stride = w * (depth / 8);
    check((depth === 16 || depth === 24 || depth === 32) && x >= 0 && y >= 0 && w > 0 && h > 0 &&
        x + w <= width && (y + h) * rowBytes <= rgb.length && !(stride & 3) && stride * h <= 12288,
        'bitmap extent');
    // Opaque 24-bit runs need just one BGR triple per solid color.
    // Expand the rectangle only if it must be sent uncompressed.
    let n = scratch && depth === 24
        ? encodeRgb(rgb, y * rowBytes + x * 3, rowBytes, w, h, scratch) : 0;
    const data = pixels.subarray(0, stride * h);
    let at = 0;
    for (let row = y + h - 1; !n && row >= y; row--) {
        let i = row * rowBytes + x * 3;
        for (const end = i + 3 * w; i < end; i += 3) {
            const r = rgb[i], g = rgb[i + 1], b = rgb[i + 2];
            if (depth === 16) {
                data[at++] = ((g & 28) << 3) | (b >> 3);
                data[at++] = (r & 248) | (g >> 5);
            } else {
                data[at++] = b;
                data[at++] = g;
                data[at++] = r;
                if (depth === 32) data[at++] = 255;
            }
        }
    }
    if (scratch && depth !== 24) {
        n = depth === 32 ? planar(data, w, scratch, line, output.skipAlpha)
                         : encode(data, w, depth / 8, scratch);
    }
    const rect = words(x, y + origin, x + w - 1, y + origin + h - 1, w, h, depth);
    if (n) {
        if (output.compact) return cat(rect, words(0x401, n), scratch.subarray(0, n));
        // TS_BITMAP_DATA includes the eight bytes of TS_CD_HEADER in
        // bitmapLength. cbScanWidth is expressed in pixels.
        return cat(rect, words(1, 8 + n, 0, n, w, data.length), scratch.subarray(0, n));
    }
    return cat(rect, words(0, data.length), data);
}
// Compare a band of scan lines at once. For a changed band trim groups of 128,
// 32, then 8 pixels. A nonempty interval of changed pixels remains after
// each pass. Both ends are aligned to the next (smaller) group size.
function differs(rgb, previous, from, end, column, count) {
    const bytes = count * 3;
    for (let p = from + column * 3; p < end; p += rowBytes)
        if (rgb.compare(previous, p, p + bytes, p, p + bytes)) return true;
    return false;
}
function* regions(rgb, previous, rows, band, changes) {
    const maxPixels = width * band;
    let left = 0, right = 0, top = 0;
    for (let y = 0; y < rows; y += band) {
        let x = 0, endX = width;
        if (previous) {
            const from = y * rowBytes, end = from + band * rowBytes;
            if (changes) {
                x = width;
                endX = 0;
                for (let i = y; i < y + band; ++i) {
                    x = Math.min(x, changes.left[i]);
                    endX = Math.max(endX, changes.right[i]);
                }
                x &= ~7;
                endX = (endX + 7) & ~7;
            }
            // A literal may repeat the previous pixel. Preserve the
            // exact same eight-pixel trim as a complete comparison.
            const equal = endX - x === width ? !rgb.compare(previous, from, end, from, end)
                : !endX || !differs(rgb, previous, from, end, x, endX - x);
            if (equal) {
                x = endX = 0;
            } else {
                for (let group = 128; group >= 8; group /= 4) {
                    while (endX - x > group && !differs(rgb, previous, from, end, x, group)) x += group;
                    while (endX - x > group && !differs(rgb, previous, from, end, endX - group, group)) endX -= group;
                }
            }
        }
        // Only contiguous, equally wide spans with identical horizontal
        // bounds may share a rectangle. Stay within both 12 KiB staging buffers.
        if (left === x && right === endX && (right - left) * (y + band - top) <= maxPixels) continue;
        if (right > left) yield {x: left, y: top, w: right - left, h: y - top};
        left = x;
        right = endX;
        top = y;
    }
    if (right > left) yield {x: left, y: top, w: right - left, h: rows - top};
}
// Each TS_UPDATE_BITMAP_DATA carries one or more
// self-contained rectangles, with room for all outer headers under 16 KiB.
// Never mix frames or retain references to the encoder's staging buffers.
const maxPayload = 14 * 1024, maxRectangles = 96;
function* updates(rgb, previous, depth, scratch, pixels, origin = 0, output = {}, changes) {
    let rects = [], length = 4;
    function pack() {
        const bitmapHeader = words(1, rects.length);
        if (!output.fast) return shareData(2, cat(bitmapHeader, ...rects));
        // MS-RDPBCGR 2.2.9.1.2. One complete TS_FP_UPDATE_BITMAP per
        // TLS payload. Only rectangles may use RLE. No bulk compression,
        // Standard RDP Security flags or fragmentation headers.
        const size = length + (length + 5 < 128 ? 5 : 6);
        const header = size < 128 ? bytes(0, size, 1) : bytes(0, 128 | (size >> 8), size, 1);
        return cat(header, words(length), bitmapHeader, ...rects);
    }
    const rows = origin === height ? stripHeight : height;
    check((origin === 0 || origin === height) && rgb.length === rows * rowBytes &&
        (!previous || previous.length === rgb.length), 'RGB buffer extent');
    // Three BGRA rows or four BGR24 rows, including the optional strip.
    const band = depth === 32 ? 3 : 4;
    let line;
    // Under back pressure a newer frame may replace an unsent one.
    // Its copy records refer to the skipped frame, not the display.
    if (!previous || !changes || origin || changes.base !== previous || changes.target !== rgb) changes = null;
    for (const {x, y, w, h} of regions(rgb, previous, rows, band, changes)) {
        if (scratch && depth === 32 && !line) line = Buffer.alloc(width);
        const rect = bitmap(rgb, depth, x, y, w, h, scratch, pixels, origin, output, line);
        if (rects.length === maxRectangles || length + rect.length > maxPayload) {
            yield pack();
            rects = [];
            length = 4;
        }
        rects.push(rect);
        length += rect.length;
    }
    if (rects.length) yield pack();
}
module.exports = {Login, strip, updates};
