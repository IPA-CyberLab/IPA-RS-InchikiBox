// Compare decoded rectangles with independently constructed pictures. No
// socket, timing assumption, or guest-provided coordinates are involved.
'use strict';
const assert = require('node:assert/strict');
const fs = require('node:fs');
const {createHash} = require('node:crypto');
const {height} = require('../../rdp/protocol.cjs');
const {updates} = require('../../rdp/screen.cjs');
const {Display} = require('./client.cjs');

async function patch(current, previous, depth, rle, flags, expected, skipAlpha = false) {
    const scratch = rle ? Buffer.alloc(12288) : null, pixels = Buffer.alloc(12288);
    const mode = {fast: !!(flags & 1), compact: !!(flags & 0x400), skipAlpha};
    const packets = [...updates(current, previous, depth, scratch, pixels, 0, mode)];
    const stream = {read: () => packets.shift(), readableEnded: true};
    const receiver = new Display(stream, depth, height, false, flags, skipAlpha);
    previous.copy(receiver.frame, 16);
    pixels.fill(0xee);
    scratch?.fill(0xee);
    const wire = packets.reduce((sum, p) => sum + p.length, 0);
    const regions = [];
    while (packets.length) {
        assert.ok(packets[0].length < 16384);
        regions.push(...await receiver.update());
    }
    if (expected) assert.deepEqual(regions, expected);
    for (const r of regions) assert.ok(r.w * r.h <= 4096 && r.w * r.h * depth <= 12288 * 8);
    assert.deepEqual(receiver.frame.subarray(16), current);
    return [wire, regions.length, regions.reduce((sum, r) => sum + r.w * r.h, 0)];
}
async function edges() {
    // Both depths reproduce these colours exactly. Include a gap, a
    // horizontal shift, a width change and a split at the 12 KiB limit.
    const zero = Buffer.alloc(1024 * height * 3), target = Buffer.from(zero);
    function dot(x, y) {
        target.set([248, (4 * y) & 252, (8 * x) & 248], (1024 * y + x) * 3);
    }
    dot(0, 0);
    dot(7, 7);
    dot(0, 12);
    dot(8, 16);
    dot(8, 20);
    dot(16, 20);
    for (let y = 24; y < 44; y += 4) {
        dot(128, y);
        dot(383, y + 3);
    }
    dot(1023, height - 1);
    const expected = [
        {x: 0, y: 0, w: 8, h: 8}, {x: 0, y: 12, w: 8, h: 4},
        {x: 8, y: 16, w: 8, h: 4}, {x: 8, y: 20, w: 16, h: 4},
        {x: 128, y: 24, w: 256, h: 16}, {x: 128, y: 40, w: 256, h: 4},
        {x: 1016, y: height - 4, w: 8, h: 4}
    ];
    for (const depth of [16, 24]) {
        for (const flags of [0, 1, 0x400, 0x401]) {
            for (const rle of [true, false]) {
                await patch(target, zero, depth, rle, flags, expected);
                await patch(zero, target, depth, rle, flags, expected);
                await patch(target, target, depth, rle, flags, []);
            }
        }
    }
    console.log('RDP differential rectangles, 48 transitions at 1024x' + height + ' passed');
}
async function measure() {
    const sums = fs.readFileSync('tests/devmeter/frames.sha256', 'ascii').trim().split('\n');
    const pictures = ['start', 'absent', 'changed', 'saved', 'lower', 'restored', 'checked'].map(label => {
        const name = 'devmeter-aarch64-' + label + '.ppm';
        const data = fs.readFileSync('build/device-meter/' + name);
        assert.ok(sums.includes(createHash('sha256').update(data).digest('hex') + '  ' + name));
        return data.subarray(16);
    });
    for (const [depth, rle, skipAlpha] of [
        [24, true, false], [24, false, false], [32, true, false], [32, true, true], [32, false, false]
    ]) {
        const total = [0, 0, 0];
        for (let i = 1; i < pictures.length; ++i) {
            const fields = await patch(pictures[i], pictures[i - 1], depth, rle, 0x401, undefined, skipAlpha);
            fields.forEach((v, k) => { total[k] += v; });
        }
        if (depth === 24) assert.deepEqual(total, [rle ? 22666 : 116494, 29, 38624]);
        else assert.deepEqual(total, [skipAlpha ? 22802 : rle ? 23707 : 124240, 38, 30864]);
        console.log('RDP meter', depth, skipAlpha ? 'RGB' : rle ? 'RLE' : 'raw', 'wire_bytes rectangles pixels', ...total);
    }
}
process.exitCode = 1;
(process.argv[2] === '--meter' ? measure() : edges()).then(() => { process.exitCode = 0; });
