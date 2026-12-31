// A maximized window can change all 180 four-row bands at once, with
// many short runs. Bound the rectangle count independently of byte size.
'use strict';
const assert = require('node:assert/strict');
const {updates, Login} = require('../../rdp/screen.cjs');
const {Display} = require('./client.cjs');
const {Frames} = require('../../rdp/frames.cjs');
const {Input} = require('../../rdp/input.cjs');
const bytes = 1024 * 720 * 3;
const image = Buffer.alloc(bytes);
const frame = new Frames(() => false);
const header = Buffer.from([73, 66, 2, 0, 0, 0, 0, 0, 1, 0, 0, 0]);
header.writeUInt32LE(bytes, 4);
assert.throws(() => frame.header(header), /display/);
header[2] = 3;
assert.equal(frame.header(header), bytes);
assert.deepEqual(frame.decode(image), image);
const events = [];
const sink = {unlocked: false, controls: true, code: key => events.push(key),
    write: data => events.push([...data])};
const input = new Input(0x411, sink);
input.mouse(0x1000, 880, 302);
assert.deepEqual(events, []);
input.mouse(0x1000, 880, 470);
assert.deepEqual(events, [13]);
sink.unlocked = true;
input.mouse(0x9000, 1023, 719);
input.mouse(0x1000, 565, 741);
assert.deepEqual(events.slice(1), [[129, 0x92, 255, 207], [129, 0x83, 53, 207]]);
const gateway = new Login(require('node:fs').readFileSync('fonts/IB16.ibf'));
const login = gateway.render(1);
assert.equal(login.length, bytes);
assert.equal(login.readUIntBE((1024 * 391 + 364) * 3, 3), 0x00665a);
assert.equal(login.readUIntBE((1024 * 470 + 781) * 3, 3), 0x00665a);
async function check() {
    for (const depth of [16, 24]) {
        for (const extra of [0, 0x400, 1, 0x401]) {
            const output = {fast: !!(extra & 1), compact: !!(extra & 0x400)};
            const raw = Buffer.alloc(12288), work = Buffer.alloc(12288);
            const wire = [...updates(image, null, depth, work, raw, 0, output)];
            assert.equal(wire.length, 2);
            const stream = {read: () => wire.shift(), readableEnded: true};
            const display = new Display(stream, depth, 720, false, extra);
            const first = await display.update(), last = await display.update();
            assert.equal(first.length, 96);
            assert.equal(last.length, 84);
            assert.equal(first[0].y, 0);
            assert.equal(first[95].y, 380);
            assert.equal(last[0].y, 384);
            assert.equal(last[83].y, 716);
            const changed = Buffer.from(image);
            changed.fill(255, bytes - 3);
            wire.push(...updates(changed, image, depth, work, raw, 0, output));
            assert.deepEqual(await display.update(), [{x: 1016, y: 716, w: 8, h: 4}]);
            if (depth === 16) changed.set([248, 252, 248], bytes - 3);
            assert.deepEqual(display.frame.subarray(16), changed);
            assert.equal(wire.length, 0);
        }
    }
    console.log('RDP 720 rows: bounded 96+84 rectangle batches, bottom-right RGB, login and pointer clipping passed');
}
check().catch(error => { console.error(error); process.exitCode = 1; });
