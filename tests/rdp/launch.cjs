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
const kit = process.argv[2] === '--kit';
const launcher = kit ? 'tools/rdp-start' : 'tools/rdp-notes';
const {profiles, exercise, resume} = require('./workspaces.cjs');
const profile = process.argv[3] || 'notes';
assert.ok(Object.hasOwn(profiles, profile));
const {suite, owner, check, first, again, after = check} = profiles[profile];
const frames = {};
const path = root + '/tests/' + suite + '/frames.sha256';
for (const line of fs.readFileSync(path, 'ascii').trim().split('\n')) {
    const [, hash, app, name] = line.match(/^([a-f0-9]{64})  (\w+)-(\w+)\.ppm$/);
    assert.equal(app, suite);
    frames[name] = hash;
}
if (profile === 'courier') assert.equal(frames.cleared, frames.editing);
let volume, previous, fingerprint;
const ctrl = key => [scan(29), scan(key), scan(key, 0x8000), scan(29, 0x8000)];
// The standard Windows client commonly sends scan codes only. Exercise
// conversion inside the guest's focused EDIT even without Unicode events.
async function japanese(screen) {
    const stroke = code => [scan(code), scan(code, 0x8000)];
    const confirmed = 'f971d72afbdd57ac21140a5c50fd5a9c7b5f84c1ebc0be66f1339c705463568a';
    screen.input(...ctrl(30), ...[...'日本語'].map(c => unicode(c.charCodeAt(0))));
    await screen.expect(confirmed);
    screen.input(...ctrl(30), scan(41), scan(41, 0x4000), scan(41, 0x8000),
        ...[49, 23, 35, 24, 49, 34, 24].flatMap(stroke)); // nihongo
    await screen.expect('521c5095de2d1330322ee974560aba1e7af8c95f46a1b79af54af7e48e33789c');
    screen.input(...stroke(57)); // Space
    await screen.expect('89d1dc5ccc30b61e909c53a14820a88f8792f6f1c96183d9dc809fd91eec9a41');
    screen.input(...stroke(28)); // Enter must commit the edit, without saving it.
    await screen.expect(confirmed);
    screen.input(...stroke(41));
    console.log('RDP JIS scan codes composed hiragana, converted and committed the matching Unicode text');
}

async function station(start) {
    const args = start ? (profile === 'notes' ? ['new'] : ['new', profile]) : ['resume', volume];
    const server = spawn(launcher, args, {stdio: ['pipe', 'pipe', 'inherit']});
    const done = once(server, 'exit');
    let session, secret, socket, pin, stream, screen;
    async function disconnect() {
        const closing = once(stream, 'close');
        stream.end();
        stream.resume();
        await closing;
    }
    async function connect(name) {
        if (stream) await disconnect();
        const cert = fs.readFileSync(socket + '.crt');
        const leaf = new X509Certificate(cert);
        assert.equal(leaf.fingerprint256, pin);
        assert.notEqual(fingerprint, pin);
        assert.ok(!leaf.ca && leaf.checkIP('127.0.0.1') && leaf.checkHost('localhost'));
        stream = await open(socket, cert);
        stream.setTimeout(12000, () => stream.destroy());
        await handshake(stream, 24);
        screen = new Display(stream, 24);
        await screen.full();
        if (previous) {
            screen.input(...keyboard(previous), scan(28));
            await screen.update();
        }
        screen.input(...keyboard(secret), scan(28));
        await expect(name);
    }
    async function expect(name, ...input) {
        assert.ok(frames[name], 'missing frame ' + name);
        if (input.length) screen.input(...input);
        try { await screen.expect(frames[name]); }
        catch (error) {
            console.error('Waiting for ' + suite + ' frame ' + name);
            throw error;
        }
    }
    try {
        const lines = createInterface({input: server.stdout});
        for await (const line of lines) {
            if (line.startsWith('RESUME ' + launcher + ' resume ')) session = line.split(' ')[3];
            if (line.startsWith('RDP /')) socket = line.slice(4);
            if (line.startsWith('TLS SHA-256 ')) pin = line.slice(12);
            if (line.startsWith('CODE ')) { secret = line.slice(5); break; }
        }
        assert.ok(session?.startsWith('build/' + profile + '.'));
        assert.match(session, /^build\/[a-z]+\.[a-zA-Z0-9]{8}$/);
        if (start) volume = session;
        assert.equal(volume, session);
        assert.ok(/^[a-f0-9]{32}$/.test(secret) && secret !== previous);
        assert.ok(socket?.startsWith(process.cwd() + '/build/rdp.'));
        assert.ok(!fs.existsSync(socket.slice(0, -3) + 'transport'));
        await connect(start ? first : again);
        if (profile === 'notes') {
            await expect(start ? 'open' : 'again', ...ctrl(24));
            if (start) {
                await japanese(screen);
                await expect('draft', ...ctrl(30), ...[...'駅前で十時に集合'].map(c => unicode(c.charCodeAt(0))));
                await expect('saved', ...ctrl(31));
            }
        } else if (start) {
            await exercise(profile, expect, connect, ctrl);
        } else {
            await resume(profile, expect, ctrl);
        }
        previous = secret;
        fingerprint = pin;
        await disconnect();
        server.stdin.end('\n');
        const [status] = await done;
        assert.equal(status, 0);
        assert.ok(!fs.existsSync(socket.slice(0, -4)));
        if (check) {
            const scope = owner + '/' + Buffer.from(volume.slice(-8), 'ascii').toString('hex');
            execFileSync(root + '/build/dirunit', ['--state-scope', scope, start ? check : after, volume + '/session']);
        }
        console.log('RDP ' + profile + (start ? ' operation passed' :
            ' restart passed, rotated certificate and code, rejected previous code'));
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
        if (again) await station(false);
    } finally {
        if (volume) fs.rmSync(volume, {recursive: true});
    }
})().then(() => { process.exitCode = 0; }).catch(error => { console.error(error); process.exitCode = 1; });
