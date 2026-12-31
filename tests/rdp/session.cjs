// Only the trusted test controller sees this disposable station code.
// Reconstruct complete RGB frames at both 24 and 32 bpp after each actual viewer attachment.
'use strict';
const fs = require('node:fs');
const {once} = require('node:events');
const {spawn} = require('node:child_process');
const {createInterface} = require('node:readline');
const assert = require('node:assert/strict');
const {open, handshake, keyboard, scan, Display} = require('./client.cjs');
const dir = process.argv[2], service = process.argv[3];
assert.ok(!service || ['aarch64', 'x86_64'].includes(service));
const cert = fs.readFileSync(dir + '/transport/station.crt');
const fixtures = Object.fromEntries(fs.readFileSync('tests/wtswatch/frames.sha256', 'ascii')
    .trim().split('\n').map(line => {
        const [, hash, step] = line.match(/^([a-f0-9]{64})  wts-([0-5])\.ppm$/);
        return [step, hash];
    }));
const monitor = {};
if (service) {
    for (const line of fs.readFileSync('tests/msisession/frames.sha256', 'ascii').trim().split('\n')) {
        const [, hash, arch, name] = line.match(/^([a-f0-9]{64})  session-(x86_64|aarch64)-(\w+)\.ppm$/);
        if (arch === service) monitor[name] = hash;
    }
}
const server = spawn('tools/rdp', ['serve', dir], {stdio: ['pipe', 'pipe', 'pipe']});
const exit = once(server, 'close');
let log = '';
server.stderr.on('data', data => { log += data; });
async function run() {
    let code;
    for await (const line of createInterface({input: server.stdout})) {
        if (line.startsWith('CODE ')) { code = line.slice(5); break; }
    }
    assert.ok(/^[0-9a-f]{32}$/.test(code));
    for (const phase of [1, 3, 5]) {
        const stream = await open(dir + '/rdp', cert);
        const depth = phase === 1 ? 24 : 32;
        const extra = phase === 5 ? 0x401 : 0, skipAlpha = phase === 5;
        await handshake(stream, depth, false, 1, 384, 1024, extra, 384, skipAlpha);
        const display = new Display(stream, depth, 384, false, extra, skipAlpha);
        await display.full();
        assert.ok(display.compressed > 0);
        display.input(...keyboard(code), scan(28));
        if (service) {
            const index = (phase - 1) / 2, stages = ['start', 'first', 'second', 'third'];
            await display.expect(monitor[stages[index]]);
            display.input(scan(63), scan(63, 0x8000));
            await display.expect(monitor[stages[index + 1]]);
            console.log('RDP service ' + service + ' acknowledged connection ' + (index + 1));
        } else {
            await display.expect(fixtures[phase]);
            console.log('RDP session transition ' + phase + ' ' + fixtures[phase]);
        }
        const closed = once(stream, 'close');
        if (phase === 5) display.input(scan(1));
        else stream.end();
        stream.resume();
        await closed;
    }
    server.stdin.end('\n');
    const [status] = await exit;
    assert.equal(status, 0);
    assert.equal((log.match(/RDP seat attached/g) || []).length, 3);
}
run().catch(error => {
    server.kill();
    console.error(error);
    process.exitCode = 1;
});
