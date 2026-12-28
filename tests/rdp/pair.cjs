// Trusted test controller only. Compare both streams concurrently. Neither
// connection gets a reference to the other workspace on the server.
'use strict';
const fs = require('node:fs');
const {once} = require('node:events');
const {spawn, execFileSync} = require('node:child_process');
const {createHash, X509Certificate} = require('node:crypto');
const {createInterface} = require('node:readline');
const {setTimeout: delay} = require('node:timers/promises');
const assert = require('node:assert/strict');
const {open, handshake, keyboard, scan, pointer, unicode, Display} = require('./client.cjs');

const base = process.argv[2], fresh = process.argv[3] === 'new';
assert.ok(fresh || process.argv[3] === 'resume');
const frames = {};
for (const line of fs.readFileSync('tests/inkpad/frames.sha256', 'ascii').trim().split('\n')) {
    const [, hash, name] = line.match(/^([a-f0-9]{64})  inkpad-(\w+)\.ppm$/);
    frames[name] = hash;
}
const hash = b => createHash('sha256').update(b).digest('hex');
const ctrl = key => [scan(29), scan(key), scan(key, 0x8000), scan(29, 0x8000)];
const pair = [
    {name: 'east', text: '駅前で十時に集合', saved: 'saved', restart: 'restart', reopen: 'again'},
    {name: 'west', text: '会議は十時に変更', saved: 'written', restart: 'final', reopen: 'reopened'}
];
async function setup(desk) {
    const dir = fs.readFileSync(base + '/' + desk.name + '/link', 'utf8').trim();
    assert.match(dir, /^build\/link\.[a-zA-Z0-9]{8}$/);
    desk.dir = dir;
    const server = spawn('tools/rdp-link', ['serve', dir], {stdio: ['pipe', 'pipe', 'inherit']});
    desk.server = server;
    desk.exit = once(server, 'exit');
    for await (const line of createInterface({input: server.stdout})) {
        if (line.startsWith('TLS SHA-256 ')) desk.pin = line.slice(12);
        if (line.startsWith('RDP /')) desk.socket = line.slice(4);
        if (line.startsWith('CODE ')) { desk.secret = line.slice(5); break; }
    }
    assert.ok(/^[a-f0-9]{32}$/.test(desk.secret));
    assert.equal(desk.socket, process.cwd() + '/' + dir + '/rdp');
    desk.cert = fs.readFileSync(desk.socket + '.crt');
    assert.equal(desk.pin, new X509Certificate(desk.cert).fingerprint256);
}
async function access(desk, i, resume) {
    const stream = await open(desk.socket, desk.cert);
    desk.stream = stream;
    stream.on('error', () => {});
    await handshake(stream, 24);
    const display = desk.display = new Display(stream, 24);
    await display.full();
    const expected = frames[resume ? desk.saved : fresh ? 'initial' : desk.restart];
    assert.notEqual(hash(display.frame), expected);
    display.input(...keyboard(pair[1 - i].secret), scan(28));
    await display.update();
    const check = execFileSync('build/seat', ['--workspace', 'snapshot', desk.dir],
        {maxBuffer: 2 * 1024 * 1024, timeout: 6000});
    assert.equal(hash(check), expected);
    display.input(...keyboard(desk.secret), scan(28));
    await display.expect(expected);
}
async function openDocument(desk) {
    const screen = desk.display;
    screen.input(pointer(0x9000, 382, 298), pointer(0x1000, 382, 298));
    await screen.expect(frames[fresh ? 'open' : desk.reopen]);
}
async function copy(desk) {
    // Preserve different text in each guest clipboard, then overwrite both
    // edits. Wait for output on both screens before requesting the pastes.
    desk.display.input(...ctrl(30), ...[...desk.text].map(c => unicode(c.charCodeAt(0))),
        ...ctrl(30), ...ctrl(46), unicode(88));
    await desk.display.update();
}
async function paste(desk) {
    desk.display.input(...ctrl(30), ...ctrl(47), ...ctrl(31));
    await desk.display.expect(frames[desk.saved]);
    const gone = once(desk.stream, 'close');
    desk.stream.end();
    desk.stream.resume();
    await gone;
}
async function finish(desk) {
    const closed = once(desk.stream, 'close');
    desk.display.input(scan(1));
    desk.stream.resume();
    await closed;
    const [code] = await desk.exit;
    assert.equal(code, 0);
    assert.ok(!fs.existsSync(desk.dir));
}
async function run() {
    await Promise.all(pair.map(setup));
    assert.ok(pair[0].pin !== pair[1].pin && pair[0].secret !== pair[1].secret);
    await Promise.all(pair.map((d, i) => access(d, i, false)));
    await Promise.all(pair.map(openDocument));
    if (fresh) {
        await Promise.all(pair.map(copy));
        await Promise.all(pair.map(paste));
        await delay(120);
        await Promise.all(pair.map((d, i) => access(d, i, true)));
    }
    await Promise.all(pair.map(finish));
    console.log('RDP pair ' + (fresh ? 'saved independent documents, reauthenticated' : 'reopened both documents') +
        ', opposite codes rejected, both relays removed');
}
// An unread TLS stream can otherwise leave a pending Promise while the
// event loop becomes empty. Only a fully verified run is successful.
process.exitCode = 1;
run().then(() => { process.exitCode = 0; }).catch(error => {
    for (const desk of pair) {
        desk.stream?.destroy();
        desk.server?.kill();
    }
    console.error(error);
    process.exitCode = 1;
});
