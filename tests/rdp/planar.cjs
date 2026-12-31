// MS-RDPEGDI 34.0. Own colour vectors and a separate test-peer decoder.
'use strict';
const assert = require('node:assert/strict');
const {planar} = require('../../rdp/rle.cjs');
const {updates} = require('../../rdp/screen.cjs');
const {Protocol, height} = require('../../rdp/protocol.cjs');
const {Display, initial, unplanar} = require('./client.cjs');

function depth(high, masks, early) {
    const settings = initial(24);
    const start = settings.indexOf(Buffer.from([1, 192, 216, 0]));
    assert.ok(start > 0);
    [high, masks, early].forEach((value, i) => settings.writeUInt16LE(value, start + 140 + 2 * i));
    const peer = new Protocol(1, {send() {}});
    peer.packet(settings.subarray(4));
    return peer.depth;
}
assert.equal(depth(24, 15, 3), 32);
assert.equal(depth(24, 8, 2), 32);
assert.equal(depth(24, 15, 1), 24);
assert.equal(depth(24, 7, 3), 24);
assert.equal(depth(16, 15, 3), 16);
assert.throws(() => depth(32, 8, 2), /bit client/);
assert.throws(() => depth(24, 8, 0), /bit client/);

const scratch = Buffer.alloc(12288), row = Buffer.alloc(1024);
function roundTrip(image, width, skip) {
    scratch.fill(173);
    row.fill(197);
    const count = planar(image, width, scratch, row, skip);
    assert.ok(count > 0 && count + 8 < image.length);
    const encoded = scratch.subarray(0, count);
    assert.deepEqual(unplanar(encoded, width, image.length / 4 / width, skip), image);
    return encoded;
}
// R,G,B include the transitions 1 -> 0, 0 -> 128, 255 -> 0.
// Green and alpha each include a line using the implicit zero seed.
const sample = Buffer.alloc(32, Buffer.from([255, 0, 1, 255]));
sample.fill(Buffer.from([0, 128, 0, 255]), 16);
const planes = '130113010413ff13ff1302';
assert.equal(roundTrip(sample, 4, false).toString('hex'), '1013ff04' + planes);
assert.equal(roundTrip(sample, 4, true).toString('hex'), '30' + planes);
for (const [width, codes] of [[16, '1f7e'], [17, '107e01'], [32, '107ef1'],
        [33, '107e02'], [48, '107ef2'], [49, '107ed203'], [50, '107ee203'], [95, '107ef2f2']]) {
    const image = Buffer.alloc(width * 4, Buffer.from([126, 126, 126, 255]));
    assert.equal(roundTrip(image, width, true).toString('hex'), '30' + codes.repeat(3));
}
// All 65,536 ordered byte pairs, with both wrapping directions. Vary
// two other channels to exercise short literal tails and mixed segments.
const pairs = Buffer.alloc(2048, 255);
for (let from = 0; from < 256; ++from) {
    for (let to = 0; to < 256; ++to) {
        pairs[to * 4] = from;
        pairs[1024 + to * 4] = to;
        pairs[to * 4 + 1] = to * 3;
        pairs[1024 + to * 4 + 1] = from ^ to;
        pairs[to * 4 + 2] = to % 49 > 16 ? 99 : to;
        pairs[1024 + to * 4 + 2] = to % 19 > 11 ? 99 : from;
    }
    roundTrip(pairs, 256, false);
    roundTrip(pairs, 256, true);
}
for (const width of [3, 15, 16, 31, 32, 47, 48, 49, 94, 95, 1024]) {
    const rgb = Buffer.alloc(width * 4 * 3, Buffer.from([0, 0, 0, 255]));
    roundTrip(rgb, width, true);
}
for (let width = 1; width <= 1024; width++) {
    const image = Buffer.alloc(width * 4 * Math.min(128, Math.floor(3072 / width)), 255);
    for (let i = 1; i < image.length; i += 4) image[i] = (i / 4 / width) | 0;
    for (const skip of [true, false]) {
        if (width < 3) assert.equal(planar(image, width, scratch, row, skip), 0);
        else roundTrip(image, width, skip);
    }
}
for (const [pixels, w, target, line] of [[sample, 4, Buffer.alloc(31), row],
        [sample, 4, scratch, Buffer.alloc(3)], [sample, 3, scratch, row],
        [sample, 0, scratch, row], [Buffer.alloc(12292), 1, scratch, row]]) {
    assert.throws(() => planar(pixels, w, target, line, false), /extent/);
}
assert.equal(planar(sample.subarray(0, 4), 1, scratch, row, false), 0);
for (const invalid of ['3000', '1030', '301301', '30f2', '30040303', '3004040400'])
    assert.throws(() => unplanar(Buffer.from(invalid, 'hex'), 4, 1, true));

async function frame() {
    const rgb = Buffer.alloc(1024 * height * 3, 0x59);
    const panel = Buffer.alloc(1024 * 48 * 3, 0xee);
    let seed = 73;
    for (let i = 0; i < 1024 * 3 * 3; ++i) {
        seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0;
        rgb[i] = seed >>> 24;
    }
    rgb[rgb.length - 1] = 0;
    const raw = Buffer.alloc(12288);
    for (const extra of [0, 1, 0x400, 0x401]) {
        for (const skipAlpha of [false, true]) {
            const output = {fast: !!(extra & 1), compact: !!(extra & 0x400), skipAlpha};
            const packets = [...updates(rgb, null, 32, scratch, raw, 0, output),
                ...updates(panel, null, 32, scratch, raw, height, output)];
            assert.ok(packets.every(packet => packet.length < 16384));
            raw.fill(0);
            scratch.fill(0);
            const stream = {read: () => packets.shift(), readableEnded: true};
            const display = new Display(stream, 32, height + 48, false, extra, skipAlpha);
            await display.full();
            assert.equal(packets.length, 0);
            assert.equal(display.compressed, (height + 48) / 3);
            assert.deepEqual(display.frame.subarray(16), rgb);
            assert.deepEqual(display.strip, panel);
            const changed = Buffer.from(rgb);
            changed[changed.length - 2] ^= 128;
            packets.push(...updates(changed, rgb, 32, null, raw, 0, output));
            assert.deepEqual(await display.update(), [{x: 1016, y: height - 3, w: 8, h: 3}]);
            assert.equal(packets.length, 0);
            assert.deepEqual(display.frame.subarray(16), changed);
        }
    }
    console.log('RDP 32 bpp, 65536 byte pairs, 1024 widths, 8 complete frames at 1024x' + (height + 48));
}
process.exitCode = 1;
frame().then(() => { process.exitCode = 0; });
