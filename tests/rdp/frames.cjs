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
sink.unlocked = true;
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

// Cross-check independent decoding, order lengths and the raw fallback.
const {encode} = require('../../rdp/rle.cjs');
const {unpack} = require('./client.cjs');
const scratch = Buffer.alloc(12288);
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
        for (let i = 0; i < plain.length;) {
            seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0;
            const end = Math.min(i + unit * (1 + (seed >>> 23) % (w % 61 + 1)), plain.length);
            plain.fill(seed & 255, i, end);
            i = end;
        }
        const n = encode(plain, w, unit, scratch);
        if (!n) continue;
        assert.ok(n + 8 < plain.length);
        assert.deepEqual(unpack(scratch.subarray(0, n), 4 * w, unit), plain);
    }
}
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
