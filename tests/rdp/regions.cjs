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
// Build private seat records without using the production encoder. Test
// copy-only frames, same-colour literals, both sides of a row boundary,
// a multi-row fill and two changes very far apart on one line.
function spans() {
    const {Frames} = require('../../rdp/frames.cjs');
    const count = 1024 * height, live = new Set();
    const f = new Frames(buf => live.has(buf));
    function feed(kind, data) {
        const head = Buffer.alloc(12);
        head.set([73, 66, height === 720 ? 3 : 2, kind]);
        head.writeUInt32LE(data.length, 4);
        head.writeUInt32LE(f.serial, 8);
        f.header(head);
        return f.decode(data);
    }
    function delta(records) {
        const parts = [];
        let pos = 0;
        function run(kind, n, value) {
            assert.ok(n > 0 && n <= 16384);
            const tag = Buffer.alloc(2);
            tag.writeUInt16LE((kind << 14) | (n - 1));
            parts.push(tag);
            if (value) parts.push(Buffer.from(value));
            pos += n;
        }
        function copy(end) {
            assert.ok(pos <= end);
            while (pos < end) run(2, Math.min(16384, end - pos));
        }
        for (const [x, n, value] of records) {
            copy(x);
            run(n === 1 ? 0 : 1, n, value);
        }
        copy(count);
        return feed(2, Buffer.concat(parts));
    }
    const old = feed(0, Buffer.alloc(count * 3));
    assert.equal(f.changes, null);
    live.add(old);
    const a = [248, 80, 16], b = [8, 4, 0];
    const mid = delta([[0, 1, a], [7, 1, b], [991, 2, a], [1023, 5, b],
        [8731, 1, [0, 0, 0]], [16121, 3601, a], [count - 1, 1, a]]);
    const first = f.changes;
    live.add(mid);
    const next = delta([[35007, 1, a], [35008, 1, b]]);
    const second = f.changes;
    live.add(next);
    const copy = delta([]);
    const third = f.changes;
    assert.equal(second.left[34], 191);
    assert.equal(second.right[34], 193);
    assert.equal(first.left[1], 0);
    assert.equal(first.right[1], 4);
    let checked = 0;
    for (const depth of [16, 24, 32]) {
        for (const mode of [{}, {fast: true, compact: true, skipAlpha: true}]) {
            function bytes(t, base, hints) {
                const work = Buffer.alloc(12288);
                return [...updates(t, base, depth, work, Buffer.alloc(12288), 0, mode, hints)];
            }
            for (const [t, base, hints] of [[mid, old, first], [next, mid, second],
                [copy, next, third], [next, old, second], [copy, old, third], [copy, mid, second],
                [next, null, second]]) {
                const slow = bytes(t, base);
                const fast = bytes(t, base, hints);
                assert.ok(fast.length === slow.length && fast.every((p, i) => p.equals(slow[i])));
                ++checked;
            }
        }
    }
    // Count the input bytes requested by the diff, independent of the
    // timing, Node's vector width or the contents of a matching prefix.
    function work(hints) {
        let compared = 0;
        next.compare = function(other, start, end, a, b) {
            compared += b - a;
            return Buffer.prototype.compare.call(this, other, start, end, a, b);
        };
        try {
            assert.equal([...updates(next, mid, 24, null, Buffer.alloc(12288), 0, {}, hints)].length, 1);
        } finally {
            delete next.compare;
        }
        return compared;
    }
    const full = work(), bounded = work(second);
    assert.ok(full >= count * 3 && bounded > 0 && bounded <= 2 * 4 * 16 * 3);
    console.log('RDP row bounds', height, 'wire comparisons', checked, 'sparse diff bytes', full, bounded);
}
async function edges() {
    spans();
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
