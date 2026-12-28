// Independent packet examples, exact byte counts and arbitrary splits.
// No OS socket, account code or guest needed for this framing test.
'use strict';
const assert = require('node:assert/strict');
const {EventEmitter} = require('node:events');
const {readPackets} = require('../../rdp/wire.cjs');
const {Protocol} = require('../../rdp/protocol.cjs');
const {fast, scan, unicode, event, pointer, keyboard, Display} = require('./client.cjs');
const bytes = (...values) => Buffer.from(values);

class Source extends EventEmitter {
    buffer = Buffer.alloc(0);
    feed(data) {
        this.buffer = Buffer.concat([this.buffer, data]);
        this.emit('readable');
    }
    read(size) {
        if (size > this.buffer.length) return null;
        const value = this.buffer.subarray(0, size);
        this.buffer = this.buffer.subarray(size);
        return value;
    }
}
function decoder() {
    const seen = [], source = new Source();
    const channel = new Protocol(1, {event: (...args) => seen.push(args)});
    channel.stage = 'active';
    readPackets(source, (packet, count) => {
        if (count === -1) seen.push(Buffer.from(packet));
        else channel.fastInput(count, packet);
    }, error => { throw error; }, {fastInput: true});
    return {source, seen};
}
const sync = event(0, 0, 6);
const seq = [scan(30), scan(30, 0x8000), scan(29, 256), scan(29, 0x8100),
    scan(29, 512), scan(29, 0x8200), pointer(0x9000, 655, 280), pointer(0x1000, 655, 280),
    unicode(0x65e5), event(5, 0x8000, 0x65e5)];
const batch = fast(...seq);
assert.deepEqual(batch, bytes(40, 34, 0, 30, 1, 30, 2, 29, 3, 29, 4, 29, 5, 29,
    32, 0, 144, 143, 2, 24, 1, 32, 0, 16, 143, 2, 24, 1, 128, 229, 101, 129, 229, 101));
assert.deepEqual(fast(sync), bytes(4, 3, 0x66));
const slow = bytes(3, 0, 0, 7, 2, 240, 128);
const mixed = Buffer.concat([fast(sync), slow, batch, slow, fast(scan(1))]);
const expected = [[0, 0, 6, 0], slow.subarray(4), ...seq.map(e =>
    [4, 6, 8, 10].map(offset => e.readUInt16LE(offset))), slow.subarray(4), [4, 0, 1, 0]];
for (let i = 0; i <= mixed.length; i++) {
    const {source, seen} = decoder();
    source.feed(mixed.subarray(0, i));
    source.feed(mixed.subarray(i));
    assert.deepEqual(seen, expected);
    assert.equal(source.buffer.length, 0);
}
for (const n of [1, 15, 16, 124, 125, 255]) {
    const {source, seen} = decoder();
    const message = fast(...Array(n).fill(sync));
    assert.equal(message[0], n > 15 ? 0 : 4 * n);
    assert.equal(message.length, n + (n < 16 ? 2 : n <= 124 ? 3 : 4));
    if (n === 124) assert.equal(message[1], 127);
    if (n === 125) assert.deepEqual(message.subarray(0, 4), bytes(0, 128, 129, 125));
    for (const b of message) source.feed(bytes(b));
    assert.deepEqual(seen, Array(n).fill([0, 0, 6, 0]));
}
{
    const {source, seen} = decoder();
    const largest = fast(...Array(255).fill(pointer(0x800, 986, 391)));
    assert.equal(largest.length, 1789);
    source.feed(largest.subarray(0, -1));
    assert.deepEqual(seen, []);
    source.feed(largest.subarray(-1));
    assert.deepEqual(seen, Array(255).fill([0x8001, 0x800, 986, 391]));
    // A TPKT-only reader must neither accept a fast header nor consume
    // even a single byte of the TLS record after its one allowed packet.
    const early = new Source(), stop = e => { throw e; };
    readPackets(early, () => assert.fail(), stop, {once: true});
    assert.throws(() => early.feed(fast(sync)), /unexpected fast-path/);
    const once = new Source();
    readPackets(once, p => assert.deepEqual(p, slow.subarray(4)), stop, {once: true});
    const rest = bytes(22, 3, 3);
    once.feed(Buffer.concat([slow, rest]));
    assert.deepEqual(once.buffer, rest);
}
// Do not apply a preceding Enter key when the second event is malformed.
for (const tail of [[0], [8, 1], [32, 1, 0], [33, 1, 0, 0, 0, 0, 0], [0x70],
        [0x80], [0x82, 65, 0], [0x40], [0xa0], [0xc0], [0xe0], [0x60, 1]]) {
    const {source, seen} = decoder();
    assert.throws(() => source.feed(bytes(8, 4 + tail.length, 0, 28, ...tail)), /fast-path/);
    assert.deepEqual(seen, []);
}
for (const invalid of [[4, 2], [0, 3, 1], [0, 4, 0, 0x60], [4, 128, 2], [4, 10],
        [0, 255, 255], [1, 3], [2, 3], [7, 3], [68, 3], [132, 3], [196, 3]]) {
    const {source, seen} = decoder();
    assert.throws(() => source.feed(bytes(...invalid)), /fast-path/);
    assert.deepEqual(seen, []);
}
function compare(label, expectedSlow, expectedFast, events) {
    let slow, compact;
    new Display({write: p => { slow = p.length; }}, 24).input(...events);
    new Display({write: p => { compact = p.length; }}, 24, 432, true).input(...events);
    assert.equal(slow, expectedSlow);
    assert.equal(compact, expectedFast);
    console.log('RDP input bytes before TLS', label, 'events=' + events.length,
        'slow=' + slow, 'fast=' + compact);
}
compare('single', 48, 4, [scan(30)]);
compare('pointer', 60, 16, [pointer(0x9000, 117, 120), pointer(0x1000, 117, 120)]);
compare('code', 817, 134, [...keyboard('0123456789abcdef'.repeat(2)), scan(28)]);
compare('save', 229, 43, [scan(29), scan(30), scan(30, 0x8000), scan(29, 0x8000),
    ...[...'駅前で十時に集合'].map(c => unicode(c.charCodeAt(0))),
    scan(29), scan(31), scan(31, 0x8000), scan(29, 0x8000)]);
console.log('RDP fast-path mixed framing, limits, splits and rejection cases passed');
