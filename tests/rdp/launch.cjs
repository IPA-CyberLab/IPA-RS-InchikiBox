// Drive the same CLI and private volume as the operator. Keep codes in memory.
'use strict';
const fs = require('node:fs');
const {once} = require('node:events');
const {spawn, execFileSync} = require('node:child_process');
const {X509Certificate} = require('node:crypto');
const {createInterface} = require('node:readline');
const assert = require('node:assert/strict');
const {open, handshake, keyboard, scan, unicode, Display} = require('./client.cjs');

const root = require('node:path').resolve(__dirname, '../..');
const launcher = process.argv[2] === '--kit' ? 'tools/rdp-start' : 'tools/rdp-notes';
const frames = {};
for (const line of fs.readFileSync(root + '/tests/inkpad/frames.sha256', 'ascii').trim().split('\n')) {
    const [, hash, name] = line.match(/^([a-f0-9]{64})  inkpad-(\w+)\.ppm$/);
    frames[name] = hash;
}
let volume, previous, fingerprint;
const ctrl = key => [scan(29), scan(key), scan(key, 0x8000), scan(29, 0x8000)];
async function station(start) {
    const server = spawn(launcher, start ? ['new'] : ['resume', volume],
        {stdio: ['pipe', 'pipe', 'inherit']});
    const done = once(server, 'exit');
    let session, secret, socket, pin, stream;
    try {
        const lines = createInterface({input: server.stdout});
        for await (const line of lines) {
            if (line.startsWith('RESUME tools/rdp-notes resume ')) session = line.split(' ')[3];
            if (line.startsWith('RDP /')) socket = line.slice(4);
            if (line.startsWith('TLS SHA-256 ')) pin = line.slice(12);
            if (line.startsWith('CODE ')) { secret = line.slice(5); break; }
        }
        assert.ok(/^build\/notes\.[a-zA-Z0-9]{8}$/.test(session));
        if (start) volume = session;
        assert.equal(volume, session);
        assert.ok(/^[a-f0-9]{32}$/.test(secret) && secret !== previous);
        assert.ok(socket?.startsWith(process.cwd() + '/build/rdp.'));
        assert.ok(!fs.existsSync(socket.slice(0, -3) + 'transport'));
        const cert = fs.readFileSync(socket + '.crt');
        const leaf = new X509Certificate(cert);
        assert.equal(leaf.fingerprint256, pin);
        assert.notEqual(fingerprint, pin);
        assert.ok(!leaf.ca && leaf.checkIP('127.0.0.1') && leaf.checkHost('localhost'));
        stream = await open(socket, cert);
        await handshake(stream, 24);
        const screen = new Display(stream, 24);
        await screen.full();
        if (previous) {
            screen.input(...keyboard(previous), scan(28));
            await screen.update();
        }
        screen.input(...keyboard(secret), scan(28));
        await screen.expect(start ? frames.initial : frames.restart);
        screen.input(...ctrl(24)); // Ctrl+O
        await screen.expect(start ? frames.open : frames.again);
        if (start) {
            screen.input(...ctrl(30), ...[...'駅前で十時に集合'].map(c => unicode(c.charCodeAt(0))));
            await screen.expect(frames.draft);
            screen.input(...ctrl(31));
            await screen.expect(frames.saved);
        }
        previous = secret;
        fingerprint = pin;
        const closing = once(stream, 'close');
        stream.end();
        stream.resume();
        await closing;
        server.stdin.end('\n');
        const [status] = await done;
        assert.equal(status, 0);
        assert.ok(!fs.existsSync(socket.slice(0, -4)));
        const scope = 'rdp/' + Buffer.from(volume.slice(-8), 'ascii').toString('hex');
        execFileSync(root + '/build/dirunit', ['--state-scope', scope, 'InkInstalledEast', volume + '/session']);
        console.log('CLI ' + (start ? 'installed, opened, edited, saved' :
            'restarted, rotated certificate and code, refused old code, reopened saved text'));
    } finally {
        stream?.destroy();
        if (server.exitCode === null) server.kill();
        await done;
    }
}
process.exitCode = 1;
(async () => {
    try {
        await station(true);
        await station(false);
    } finally {
        if (volume) fs.rmSync(volume, {recursive: true});
    }
})().then(() => { process.exitCode = 0; }).catch(error => { console.error(error); process.exitCode = 1; });
