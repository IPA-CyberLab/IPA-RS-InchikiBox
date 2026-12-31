// Only the trusted test controller sees this disposable station code.
// Reconstruct complete 24-bit frames after each actual viewer attachment.
'use strict';
const fs = require('node:fs');
const {once} = require('node:events');
const {spawn} = require('node:child_process');
const {createInterface} = require('node:readline');
const assert = require('node:assert/strict');
const {open, handshake, keyboard, scan, Display} = require('./client.cjs');
const dir = process.argv[2];
const cert = fs.readFileSync(dir + '/transport/station.crt');
const fixtures = Object.fromEntries(fs.readFileSync('tests/wtswatch/frames.sha256', 'ascii')
    .trim().split('\n').map(line => {
        const [, hash, step] = line.match(/^([a-f0-9]{64})  wts-([0-5])\.ppm$/);
        return [step, hash];
    }));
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
        await handshake(stream, 24);
        const display = new Display(stream, 24);
        await display.full();
        display.input(...keyboard(code), scan(28));
        await display.expect(fixtures[phase]);
        console.log('RDP session transition ' + phase + ' ' + fixtures[phase]);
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
