// Server-side RGB display. The private seat sends RGB deltas, while
// MS-RDPBCGR 2.2.9.1.1.3.1.2 carries bottom-up rectangles with BGR pixels.
'use strict';
const {check, bytes, cat, words} = require('./wire.cjs');
const {shareData, width, height} = require('./protocol.cjs');
const {encode} = require('./rle.cjs');
const rowBytes = width * 3, rgbBytes = rowBytes * height;

// This page belongs to the gateway. It must never contain guest data, a
// username, an authentication code or the value of a key that was typed.
const sea = 0x00665a, empty = 0xcad6d2;
function mark(rgb, i, filled) {
    const x = 364 + 16 * i + 12 * (i >> 3), color = filled ? sea : empty;
    const pixel = bytes(color >> 16, color >> 8, color);
    for (let y = 223; y < 231; y++) {
        const p = rowBytes * y + 3 * x;
        rgb.fill(pixel, p, p + 24);
    }
}
function loginPage(font, failed, rgb) {
    check(font.length >= 8 && font.toString('ascii', 0, 4) === 'IBF1' &&
        font.readUInt32LE(4) * 38 + 8 === font.length, 'bad terminal font');
    function box(x, y, w, h, color) {
        check(x >= 0 && y >= 0 && w >= 0 && h >= 0 && x + w <= width && y + h <= height,
            'login page bounds');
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
    const ink = 0x18343a, paper = 0xfffcf4, gold = 0xebb657;
    box(0, 0, width, height, ink);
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
function bitmap(rgb, depth, x, y, w, h, scratch) {
    const stride = w * (depth / 8);
    check((depth === 16 || depth === 24) && x >= 0 && y >= 0 && w > 0 && h > 0 &&
        x + w <= width && y + h <= height && !(stride & 3) && stride * h <= 12288,
        'bitmap extent');
    const data = Buffer.alloc(stride * h);
    let at = 0;
    for (let row = y + h - 1; row >= y; row--) {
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
            }
        }
    }
    const n = scratch ? encode(data, w, depth / 8, scratch) : 0;
    const rect = words(1, 1, x, y, x + w - 1, y + h - 1, w, h, depth);
    if (n) {
        // TS_BITMAP_DATA includes the eight bytes of TS_CD_HEADER in
        // bitmapLength. cbScanWidth is expressed in pixels.
        return shareData(2, cat(rect, words(1, 8 + n, 0, n, w, data.length), scratch.subarray(0, n)));
    }
    return shareData(2, cat(rect, words(0, data.length), data));
}
// Compare groups of four complete scan lines, trimming unchanged 32-pixel
// columns on both sides. Every packet is independent and
// fits in a single MCS SendDataIndication even for 24-bit color.
function* updates(rgb, previous, depth, scratch) {
    check(rgb.length === rgbBytes && (!previous || previous.length === rgbBytes), 'RGB buffer extent');
    for (let y = 0; y < height; y += 4) {
        let x = 0, right = width;
        if (previous) {
            const from = y * rowBytes, end = from + 4 * rowBytes;
            if (!rgb.compare(previous, from, end, from, end)) continue;
            function changed(column) {
                for (let p = from + 3 * column; p < end; p += rowBytes)
                    if (rgb.compare(previous, p, p + 96, p, p + 96)) return true;
                return false;
            }
            while (x < width && !changed(x)) x += 32;
            while (right > x && !changed(right - 32)) right -= 32;
        }
        yield bitmap(rgb, depth, x, y, right - x, 4, scratch);
    }
}
module.exports = {Login, updates};
