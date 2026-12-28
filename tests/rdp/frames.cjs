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
