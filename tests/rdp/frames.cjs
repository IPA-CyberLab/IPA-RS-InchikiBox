// Independent examples of our internal 1024 x 384 RGB24 wire format.
'use strict';
const assert = require('node:assert/strict');
const {Frames} = require('../../rdp/frames.cjs');
const {Input} = require('../../rdp/input.cjs');
const bytes = 1024 * 384 * 3;
const sample = Buffer.from([19, 33, 37]);
const first = Buffer.alloc(bytes, sample);
const repeat = Buffer.from([255, 127, ...sample]); // 16384 RGB triples
const full = Buffer.alloc(24 * 5, repeat);
const skip = Buffer.alloc(24 * 2, Buffer.from([255, 191]));
const delta = Buffer.concat([Buffer.from([0, 0, 1, 2, 3, 254, 191]), skip.subarray(2)]);
function header(kind, size, serial) {
    const result = Buffer.alloc(12);
    result.set([73, 66, 2, kind]);
    result.writeUInt32LE(size, 4);
    result.writeUInt32LE(serial, 8);
    return result;
}
function feed(decoder, kind, payload, serial) {
    assert.equal(decoder.header(header(kind, payload.length, serial)), payload.length);
    return decoder.decode(payload);
}
// Exercise both sides of each short-record cutoff. Begin a literal
// two pixels before a row boundary. The destination buffer is fresh,
// so a skipped copy would leave zeros rather than the base pattern.
{
    const pictures = new Frames(() => false);
    const source = Buffer.alloc(bytes);
    for (let i = 0; i < source.length; i++) source[i] = 1 + i % 251;
    feed(pictures, 0, source, 1);
    const wanted = Buffer.from(source), runs = [];
    let at = 0;
    function record(kind, count) {
        const tag = Buffer.alloc(2);
        tag.writeUInt16LE((kind << 14) | (count - 1));
        runs.push(tag);
        const end = at + count * 3;
        if (kind === 0) {
            const rgb = Buffer.alloc(3 * count);
            for (let i = 0; i < rgb.length; i++) rgb[i] = (31 * i + count) & 255;
            runs.push(rgb);
            rgb.copy(wanted, at);
        } else if (kind === 1) {
            const pixel = Buffer.from([count, count >> 1, 217]);
            runs.push(pixel);
            wanted.fill(pixel, at, end);
        }
        at = end;
    }
    record(2, 1022);
    for (const count of [4, 5, 1, 2, 3, 6, 7, 31, 32, 33, 127, 1023, 16384])
        for (let kind = 0; kind < 3; kind++) record(kind, count);
    while (at < bytes) record(2, Math.min((bytes - at) / 3, 16384));
    assert.deepEqual(feed(pictures, 2, Buffer.concat(runs), 2), wanted);
    assert.equal(pictures.changes.left[0], 1022);
    assert.equal(pictures.changes.right[0], 1024);
    assert.equal(pictures.changes.left[1], 0);
}
const pinned = new Set();
const live = new Frames(b => pinned.has(b));
const a = feed(live, 1, full, 1);
assert.deepEqual(a, first);
pinned.add(a);
const b = feed(live, 2, delta, 2);
const changed = Buffer.from(first);
changed.set([1, 2, 3]);
assert.deepEqual(b, changed);
pinned.add(b);
for (let i = 3; i < 64; i++) {
    const c = feed(live, 2, skip, i);
    assert.notEqual(c, a);
    assert.notEqual(c, b);
    assert.deepEqual(c, changed);
}
assert.equal(live.pool.length, 4);
assert.deepEqual(feed(live, 0, first, 64), first);
assert.deepEqual(a, first);
assert.deepEqual(b, changed);
const fresh = () => new Frames(() => false);
for (const bad of [header(2, skip.length, 1), header(1, bytes, 1), header(0, bytes - 1, 1),
    header(3, 12, 1), header(1, 1, 1), header(1, 5, 2), header(0, bytes, 1).subarray(0, 7)]) {
    assert.throws(() => fresh().header(bad), /display/);
}
for (const payload of [delta.subarray(0, -1), delta.subarray(0, -2), Buffer.from([0, 0, 0]),
    Buffer.from([255, 127, 1]), Buffer.from([255, 255]), Buffer.concat([delta, repeat])]) {
    const f = fresh(), retained = feed(f, 1, full, 1);
    assert.throws(() => feed(f, 2, payload, 2));
    assert.equal(f.latest, retained);
    assert.equal(f.serial, 2);
    assert.deepEqual(f.latest, first);
}
assert.throws(() => feed(fresh(), 1, skip, 1), /reference/);
const split = fresh();
const parts = [null, header(1, full.length, 1), null, full];
const input = {read(length) {
    const part = parts.shift();
    if (part) assert.equal(length, part.length);
    return part;
}};
assert.equal(split.read(input), undefined);
assert.equal(split.read(input), undefined);
assert.deepEqual(split.read(input), first);

// JIS and US physical key 0x29 differ. Neither changes the login state.
const records = [];
const sink = {unlocked: false, write: data => records.push([...data]), code: () => assert.fail()};
const jp = new Input(0x411, sink);
const us = new Input(0x409, sink);
jp.scan(0, 41);
us.scan(0, 41);
assert.deepEqual(records, []);
const chord = win => {
    jp.scan(0x100, win);
    jp.scan(0, 48);
    jp.scan(0x4000, 48);
    jp.scan(0x8000, 48);
    jp.scan(0, 30);
    jp.scan(0x8100, win);
};
chord(91);
assert.deepEqual(records, []);
sink.unlocked = true;
chord(91);
chord(92);
jp.scan(0, 48);
assert.deepEqual(records, [[224, 8, 0, 0], [224, 8, 0, 0], [0, 66]]);
records.length = 0;
jp.scan(0, 41);
jp.scan(0x4000, 41);
jp.scan(0x8000, 41);
jp.scan(0, 41);
us.scan(0, 41);
us.scan(0x8000, 41);
us.scan(0, 56);
us.scan(0, 41);
assert.deepEqual(records, [[0, 25], [0, 25], [192, 0, 96, 0], [0, 25]]);
records.length = 0;
us.scan(0, 15);
us.scan(0, 42);
us.scan(0, 15);
us.scan(0x8000, 42);
for (const code of [73, 81, 82, 83, 57]) us.scan(0x100, code);
us.scan(0, 29);
us.scan(0x100, 83); // never reinterpret Ctrl+Alt+Delete as an application shortcut
assert.deepEqual(records, [1, 2, 1, 2, 1, 6, 6].map(action => [224, action, 0, 0]));
console.log('RDP raw, repeated, delta, retained, malformed, split updates and IME selectors passed');

// Cross-check the complete set of digit and punctuation positions in
// the self-authored PE records also checked by tests/key-input. The
// remote protocol delivers unshifted digits as keys and symbols as text.
for (const model of [101, 106]) {
    const values = require('node:fs').readFileSync(
        `tests/keypairs/runtime-${model}.txt`, 'utf8').trim().split(',').map(Number);
    assert.equal(values.length, 98);
    assert.deepEqual(values.slice(0, 2), [1041, model === 106 ? 7 : 4]);
    const remote = new Input(model === 106 ? 0x411 : 0x409, sink);
    for (let i = 2; i < values.length; i += 4) {
        const [scan, vk, plain, shifted] = values.slice(i, i + 4);
        if (!vk || (model === 101 && scan === 86)) continue;
        for (const shift of [false, true]) {
            records.length = 0;
            if (shift) remote.scan(0, 42);
            remote.scan(0, scan);
            remote.scan(0x8000, scan);
            if (shift) remote.scan(0x8000, 42);
            const ch = shift ? shifted : plain;
            const expected = !ch ? [] : scan <= 11 && !shift ? [[0, ch]] : [[192, 0, ch, 0]];
            assert.deepEqual(records, expected, `model ${model} scan ${scan} shift ${shift}`);
        }
    }
}
console.log('RDP 101 and 106 digit and symbol positions matched the guest conversion records');

// Cross-check independent decoding, order lengths and the raw fallback.
const {encode, encodeRgb} = require('../../rdp/rle.cjs');
const {unpack} = require('./client.cjs');
const scratch = Buffer.alloc(12288);
// Compare the top-down RGB path with explicitly reversed, bottom-up
// BGR. Include row padding and a nonzero origin on both axes. Verify
// order bytes, not just the decompressed colors.
function compareRgb(plain, w, h, expected) {
    const pitch = w * 3 + 21, offset = 2 * pitch + 6;
    const source = Buffer.alloc((h + 3) * pitch, 0xa7);
    let pos = 0;
    for (let y = h - 1; y >= 0; --y) {
        for (let x = 0; x < w; ++x) {
            const i = offset + y * pitch + 3 * x;
            source[i + 2] = plain[pos++];
            source[i + 1] = plain[pos++];
            source[i] = plain[pos++];
        }
    }
    const direct = Buffer.alloc(plain.length + 1, 0xe9);
    const n = encodeRgb(source, offset, pitch, w, h, direct.subarray(0, plain.length));
    assert.equal(n, expected);
    assert.equal(direct[plain.length], 0xe9);
    if (n) assert.deepEqual(direct.subarray(0, n), scratch.subarray(0, n));
}
for (const unit of [2, 3]) {
    const bytes = 1024 * unit;
    const line = Buffer.alloc(bytes);
    const pixel = Buffer.from([165, 89, 181].slice(0, unit));
    for (const run of [1, 2, 3, 30, 31, 32, 33, 286, 287, 288, 289, 1024]) {
        for (const repeat of [false, true]) {
            line.fill(0);
            for (let i = 0; i < run; i++) {
                pixel.copy(line, unit * i);
                if (!repeat) line[unit * i] = i % 2;
            }
            const n = encode(line, 1024, unit, scratch);
            if (unit === 3) compareRgb(line, 1024, 1, n);
            if (run === 1024 && !repeat) { assert.equal(n, 0); continue; }
            assert.ok(n && n + 8 < line.length);
            const data = scratch.subarray(0, n);
            assert.deepEqual(unpack(data, 1024, unit), line);
            const base = repeat && run >= 3 ? 96 : 128;
            const header = run <= 31 ? [base + run] :
                run <= 287 ? [base, run - 32] : [base === 96 ? 243 : 244, run & 255, run >>> 8];
            assert.deepEqual([...data.subarray(0, header.length)], header);
        }
    }
    // Reusing the scratch buffer cannot introduce inactive rows.
    let seed = 0x16842;
    for (let w = 4; w <= 1024; w += 4) {
        const plain = Buffer.alloc(4 * w * unit);
        const colors = Buffer.alloc(plain.length);
        for (let i = 0; i < plain.length;) {
            seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0;
            const end = Math.min(i + unit * (1 + (seed >>> 23) % (w % 61 + 1)), plain.length);
            const pixel = Buffer.from([seed & 255, (seed >>> 8) & 255, (seed >>> 16) & 255]);
            plain.fill(seed & 255, i, end);
            colors.fill(pixel.subarray(0, unit), i, end);
            i = end;
        }
        for (const data of [plain, colors]) {
            const n = encode(data, w, unit, scratch);
            if (unit === 3) compareRgb(data, w, 4, n);
            if (!n) continue;
            assert.ok(n + 8 < data.length);
            assert.deepEqual(unpack(scratch.subarray(0, n), 4 * w, unit), data);
        }
    }
}
// Small rectangles can still merge into tall bitmap orders.
for (const [w, h] of [[8, 512], [16, 256], [128, 32], [1024, 4]]) {
    const rect = Buffer.alloc(w * h * 3);
    for (let y = 0; y < h; ++y)
        rect.fill(Buffer.from([y, 137, y >> 2]), y * w * 3, (y + 1) * w * 3);
    compareRgb(rect, w, h, encode(rect, w, 3, scratch));
}
for (const args of [[0, 24, 8, 0], [-1, 24, 8, 1], [1, 24, 8, 1], [0, 23, 8, 1],
                    [0, 24, 8, 3], [0, 24, 8.5, 2], [0, 24, 8, 1.5]]) {
    assert.throws(() => encodeRgb(Buffer.alloc(48), ...args, scratch), /extent/);
}
assert.throws(() => encodeRgb(Buffer.alloc(48), 0, 24, 8, 2, Buffer.alloc(47)), /extent/);
console.log('RDP direct RGB24 and bottom-up BGR24 matched in 540 rectangles');
for (const broken of [[0x61], [0xf3, 0, 0], [0x84, 0], [0, 1], [0x60], [0x65, 1, 2]])
    assert.throws(() => unpack(Buffer.from(broken), 4, 2));
assert.throws(() => encode(Buffer.alloc(127), 32, 2, scratch), /extent/);
assert.throws(() => encode(Buffer.alloc(128), 32, 2, Buffer.alloc(127)), /extent/);
console.log('RDP 16/24-bit raw and RLE bitmaps, 31/32, 287/288 and four-line rectangles passed');

// Compare with the concatenated RGB frames of the original full redraw,
// for every marker count in the normal and failed states. While TLS stalls,
// neither of the two frames in a pending diff may be reused for new input.
const {Login} = require('../../rdp/screen.cjs');
const loginFont = require('node:fs').readFileSync('fonts/IB16.ibf');
const pages = new Login(loginFont);
const digest = require('node:crypto').createHash('sha256');
let last;
for (const failed of [false, true]) {
    for (let i = 0; i <= 32; i++) {
        const next = pages.render(i, failed, last, last);
        assert.notEqual(last, next);
        digest.update(next);
        last = next;
    }
}
assert.equal(digest.digest('hex'), 'd55cb2243cb5acb69c9f2e83233f0b7b3ce3dcd5fb0369731b59b9b205915e31');
assert.equal(pages.pages.length, 2);
const other = pages.render(12, false, last);
const before = Buffer.from(last), old = Buffer.from(other);
for (let n = 32; n >= 0; n--) {
    const now = pages.render(n, false, other, last);
    assert.notEqual(now, last);
    assert.notEqual(now, other);
    if (n === 12) assert.deepEqual(now, old);
}
assert.deepEqual(last, before);
assert.deepEqual(other, old);
assert.equal(pages.pages.length, 3);
for (const bad of [-1, 33, 0.5]) assert.throws(() => pages.render(bad), /marker count/);
console.log('RDP login pixels, deletion and stalled output passed');

// A frame may contain both literal and compressed rectangles. Queue every
// packet before decoding, then overwrite both scratch buffers. A decoder
// that trusts the rectangle count or borrows either buffer must fail.
const {updates} = require('../../rdp/screen.cjs');
const {Display} = require('./client.cjs');
async function packets() {
    for (const depth of [16, 24]) {
        const photo = Buffer.alloc(bytes);
        for (let y = 0; y < 384; y++) {
            for (let x = 0; x < 1024; x++) {
                const pos = (1024 * y + x) * 3;
                if (y % 52 < 4) { // adjacent pixels must differ even at RGB565
                    photo[pos] = (x << 3) & 248;
                    photo[pos + 1] = (x + y) & 252;
                }
                photo[pos + 2] = y & 248;
            }
        }
        const work = Buffer.alloc(12288), raw = Buffer.alloc(12288);
        for (const coding of [work, null]) {
            for (const extra of [0, 0x400, 1, 0x401]) {
                const output = {fast: !!(extra & 1), compact: !!(extra & 0x400)};
                const wire = [...updates(photo, null, depth, coding, raw, 0, output)];
                assert.ok(wire.every(p => p.length < 16384));
                const count = wire.length;
                assert.ok(coding ? count < 20 : count === 96);
                raw.fill(241);
                work.fill(254);
                const stream = {read: () => wire.shift(), readableEnded: true};
                const screen = new Display(stream, depth, 384, false, extra);
                await screen.full();
                assert.equal(wire.length, 0);
                assert.equal(screen.packets, count);
                assert.equal(screen.compressed, coding ? 88 : 0);
                assert.deepEqual(screen.frame.subarray(16), photo);
                assert.equal([...updates(photo, photo, depth, coding, raw, 0, output)].length, 0);
            }
        }
    }
    // Exercise a packed run of 96 tiny updates, a replacement frame with
    // only one changed band, and a spurious trailing byte.
    const work = Buffer.alloc(12288), raw = Buffer.alloc(12288);
    const wire = [...updates(first, null, 24, work, raw)];
    assert.equal(wire.length, 1);
    const screen = new Display({read: () => wire.shift(), readableEnded: true}, 24);
    await screen.full();
    assert.deepEqual(screen.frame.subarray(16), first);
    wire.push(...updates(changed, first, 24, work, raw));
    assert.deepEqual(await screen.update(), [{x: 0, y: 0, w: 8, h: 4}]);
    assert.deepEqual(screen.frame.subarray(16), changed);
    // Compare application bytes including all RDP framing, excluding TLS.
    // Force the one-byte and two-byte length forms on a private station.
    const totals = [];
    for (const extra of [0, 1, 0x400, 0x401]) {
        const output = {fast: !!(extra & 1), compact: !!(extra & 0x400)};
        const full = [...updates(first, null, 24, work, raw, 0, output)];
        const patch = [...updates(changed, first, 24, work, raw, 0, output)];
        assert.equal(full.length, 1);
        assert.equal(patch.length, 1);
        if (output.fast) {
            assert.ok(full[0][1] & 128);
            assert.equal(patch[0][1], patch[0].length);
        }
        totals.push([full[0].length, patch[0].length]);
        const stream = {read: () => full.shift() || patch.shift(), readableEnded: true};
        const display = new Display(stream, 24, 384, false, extra);
        await display.full();
        assert.deepEqual(display.frame.subarray(16), first);
        assert.deepEqual(await display.update(), [{x: 0, y: 0, w: 8, h: 4}]);
        assert.deepEqual(display.frame.subarray(16), changed);
    }
    assert.equal(totals[0][0] - totals[2][0], 8 * 96);
    assert.equal(totals[1][1] - totals[3][1], 8);
    assert.ok(totals[3][0] < totals[2][0] && totals[3][1] < totals[2][1]);
    console.log('RDP output bytes before TLS (full, patch) none/fast/short/both', JSON.stringify(totals));
    const lone = Buffer.alloc(4 + 18 + 12);
    lone[0] = lone[2] = lone[14] = 1;
    lone[8] = 3;
    lone[12] = 4;
    lone[16] = 24;
    lone[20] = 12;
    assert.deepEqual(screen.paint(lone), [{x: 0, y: 0, w: 4, h: 1}]);
    for (const malformed of [Buffer.concat([lone, Buffer.alloc(1)]), lone.subarray(0, -1),
        lone.subarray(0, 3), Buffer.from([1, 0, 0, 0]), Buffer.from([1, 0, 97, 0])])
        assert.throws(() => screen.paint(malformed));
    lone[2] = 2;
    assert.throws(() => screen.paint(lone));
}
packets().then(() => console.log('RDP single, grouped, mixed and truncated rectangles passed'))
    .catch(error => { console.error(error); process.exitCode = 1; });

// The control strip is never part of the guest coordinate space. A
// release can invoke an action only if its press was on the same control.
const sent = [];
const destination = {unlocked: false, controls: false, write: data => sent.push([...data]),
    code: () => assert.fail('the strip must not enter a code')};
const mouse = new Input(0x411, destination);
function button(x, releaseX = x, releaseY = 408) {
    mouse.mouse(0x9000, x, 408);
    mouse.mouse(0x1000, releaseX, releaseY);
}
button(950);
destination.unlocked = true;
button(950);
destination.controls = true;
button(950, 792);
button(480, 486, 300);
button(118, 450);
button(482, 480, 431);
mouse.mouse(0x1000, 335, 408);
mouse.mouse(0xa000, 335, 408);
mouse.mouse(0x2000, 335, 408);
mouse.mouse(0x0278, 335, 408);
assert.deepEqual(sent, []);
for (const x of [223, 322, 450, 557, 689, 806, 924]) button(x);
assert.deepEqual(sent, [...[2, 1, 3, 4, 5, 6].map(action => [224, action, 0, 0]), [0, 25]]);
sent.length = 0;
mouse.mouse(0x9000, 450, 372);
mouse.mouse(0x0800, 450, 400);
mouse.mouse(0x1000, 450, 408);
assert.deepEqual(sent, [[128, 82, 194, 116], [128, 81, 194, 127], [128, 83, 194, 127]]);
sent.length = 0;
button(450);
assert.deepEqual(sent, [[224, 3, 0, 0]]);
console.log('RDP locked, absent and active strip, button release and cross-boundary drag passed');
