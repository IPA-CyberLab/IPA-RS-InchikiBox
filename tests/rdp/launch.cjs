// Drive the same CLI and private volume as the operator. Keep codes in memory.
'use strict';
const fs = require('node:fs');
const {once} = require('node:events');
const {spawn, spawnSync, execFileSync} = require('node:child_process');
const {X509Certificate, createHash} = require('node:crypto');
const {createInterface} = require('node:readline');
const assert = require('node:assert/strict');
const {open, tlsProbe, refusalProbe, handshake, keyboard, scan, unicode, pointer, Display, request, data} = require('./client.cjs');

const root = require('node:path').resolve(__dirname, '../..');
const kit = process.argv[2] === '--kit';
const managed = process.argv[4] === '--managed';
const launcher = kit ? 'tools/rdp-start' : 'tools/rdp-notes';
const {profiles, exercise, resume, readMemo, readService} = require('./workspaces.cjs');
const profile = process.argv[3] || 'notes';
assert.ok(Object.hasOwn(profiles, profile));
const {suite, owner, child: installed, ui, check, first, again, after = check} = profiles[profile];
const frames = {};
const tall = profile === 'desk720';
const path = root + '/tests/' + suite + (tall ? '/frames720.sha256' : '/frames.sha256');
for (const line of fs.readFileSync(path, 'ascii').trim().split('\n')) {
    if (installed || ui) {
        const [, hash, app, child, name] = line.match(/^([a-f0-9]{64})  (\w+)-(x86_64|aarch64)-([a-z0-9]+)\.ppm$/);
        assert.equal(app, suite);
        if (child === (installed || ui)) frames[name] = hash;
        continue;
    }
    if (profile === 'journal') {
        const [, hash, left, name] = line.match(/^([a-f0-9]{64})  (x86_64|aarch64)-([a-z-]+)\.ppm$/);
        if (left === 'x86_64') frames[name] = hash;
        continue;
    }
    const [, hash, app, name] = line.match(/^([a-f0-9]{64})  (\w+)-(\w+)\.ppm$/);
    assert.equal(app, suite);
    frames[name] = hash;
}
// RDP retains the original Home ISA after restart.
if (profile === 'paper') {
    const rows = fs.readFileSync(root + '/tests/msipaper/pod.sha256', 'ascii');
    frames.reloaded = rows.match(/^([a-f0-9]{64})  msipaper-eastreopened\.ppm$/m)[1];
} else if (profile === 'notebook') {
    const rows = fs.readFileSync(root + '/tests/msiiconapp/remote.sha256', 'ascii');
    frames.reloaded = rows.match(/^([a-f0-9]{64})  msiiconapp-x86_64-reloaded\.ppm$/m)[1];
}
if (profile === 'courier') assert.equal(frames.cleared, frames.editing);
let volume, previous, fingerprint, selectedDay, computer, savedMemo;
const ctrl = key => [scan(29), scan(key), scan(key, 0x8000), scan(29, 0x8000)];
// The standard Windows client commonly sends scan codes only. Exercise
// conversion inside the guest's focused EDIT even without Unicode events.
async function japanese(screen) {
    const stroke = code => [scan(code), scan(code, 0x8000)];
    const confirmed = '091bb7cc287ad770c12e67b96b83c3f85b921164acd3a3e1f58ad1013ce239db';
    // Before the first EN_CHANGE the status still says 編集できます.
    // Compose in that pristine document using only the gateway toggle.
    const toggle = [pointer(0x9000, 942, 408), pointer(0x1000, 942, 408)];
    screen.input(...ctrl(30), ...toggle, ...[49, 23, 35, 24, 49, 34, 24].flatMap(stroke));
    await screen.expect('4c6c2d92cccb318c7af42ed0353eac68cd7880ab0a795841bd36255ba282ceb8');
    screen.input(...stroke(57));
    await screen.expect('74b630d3b9e24d9acc735164a8aeba8a5581dbe8fc59de2d656d889b8bc9bd24');
    screen.input(...stroke(28));
    await screen.expect(confirmed);
    screen.input(...toggle);
    // Direct Unicode must match the committed text. The subsequent
    // composition should keep 編集中 until the document is saved.
    screen.input(...ctrl(30), ...[...'日本語'].map(c => unicode(c.charCodeAt(0))));
    await screen.expect(confirmed);
    screen.input(...ctrl(30), scan(41), scan(41, 0x4000), scan(41, 0x8000),
        ...[49, 23, 35, 24, 49, 34, 24].flatMap(stroke)); // nihongo
    await screen.expect('f425bfd9d0e107377859715289983a919e30dffb3b1b776c86aca90b02e280c4');
    screen.input(...stroke(57)); // Space
    await screen.expect('8ae56d0da61673c04118f557199bffb93ea96acaa135a242bf6443b80a94b4b7');
    screen.input(...stroke(28)); // Enter must commit the edit, without saving it.
    await screen.expect(confirmed);
    screen.input(...stroke(41));
    console.log('RDP JIS scan codes composed hiragana, converted and committed the matching Unicode text');
}

async function station(phase) {
    const start = phase === 'new';
    const removing = phase === 'remove';
    const empty = phase === 'empty';
    const args = start ? (profile === 'notes' ? ['new'] : ['new', profile]) : ['resume', volume];
    if (managed) args.unshift('managed');
    const prefix = 'RESUME ' + launcher + (managed ? ' managed resume ' : ' resume ');
    const server = spawn(launcher, args, {stdio: ['pipe', 'pipe', 'inherit']});
    const done = once(server, 'exit');
    let session, secret, socket, pin, stream, screen;
    let step = 0, last;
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
        const trust = managed ? fs.readFileSync('build/rdp-identity/test-root.crt') : cert;
        if (managed) {
            const identity = new X509Certificate(fs.readFileSync('build/rdp-identity/station.crt'));
            assert.equal(pin, identity.fingerprint256);
            if (!start) assert.equal(fingerprint, pin);
        } else assert.notEqual(fingerprint, pin);
        assert.ok(!leaf.ca && leaf.checkIP('127.0.0.1') && leaf.checkHost('localhost'));
        if (!stream && (tall || profile === 'notes')) {
            await tlsProbe(socket, trust, pin);
            await refusalProbe(socket);
            console.log('RDP launcher TLS pin and TLS-required endpoint checked before login');
        }
        stream = await open(socket, trust);
        assert.equal(stream.getPeerX509Certificate().fingerprint256, pin);
        stream.setTimeout(12000, () => stream.destroy());
        const rows = tall ? 768 : 432, fast = tall && !previous, flags = fast ? 0x401 : 0;
        await handshake(stream, 24, false, 1, rows, 1024, flags, rows - 48);
        last = 'login';
        screen = new Display(stream, 24, rows, fast, flags);
        await screen.full();
        await screen.expectStrip(false);
        if (profile === 'notes' && !previous) {
            const blank = Buffer.from(screen.image);
            // A disabled strip click, suppress-output, refresh request,
            // then enable output on the entire 1024 x 432 surface.
            screen.input(pointer(0x9000, 942, 408), pointer(0x1000, 942, 408));
            const rectangle = Buffer.from([1, 0, 0, 0, 0, 0, 0, 0, 255, 3, 175, 1]);
            stream.write(request(Buffer.concat([data(35, Buffer.alloc(4)),
                data(33, rectangle), data(35, rectangle)])));
            await screen.full();
            assert.deepEqual(screen.image, blank);
        }
        if (previous) {
            screen.input(...keyboard(previous), scan(28));
            await screen.update();
        }
        if (tall) {
            screen.input(...keyboard(secret), pointer(0x9000, 850, 470), pointer(0x1000, 850, 470));
        } else screen.input(...keyboard(secret), scan(28));
        // Whichever process showed its top-level window last is active.
        // Establish focus using only ordinary remote pointer events.
        if (profile === 'journal' && name === 'left') {
            let active;
            for (let n = 0; n < 800; n++) {
                await screen.update();
                const hash = createHash('sha256').update(screen.frame).digest('hex');
                if (hash === frames['start-left']) { active = 'left'; break; }
                if (hash === frames['start-right']) { active = 'right'; break; }
            }
            assert.ok(active, 'both journal windows');
            if (active === 'left') {
                await expect('right', pointer(0x9000, 610, 137), pointer(0x1000, 610, 137));
            }
            await expect('left', pointer(0x9000, 96, 136), pointer(0x1000, 96, 136));
        } else await expect(name);
        await screen.expectStrip(true);
        if (profile === 'notes' && !previous) {
            const current = Buffer.from(screen.image);
            stream.write(request(data(33, Buffer.from([1, 0, 0, 0, 0, 0, 0, 0, 255, 3, 175, 1]))));
            await screen.full();
            assert.deepEqual(screen.image, current);
            console.log('RDP 1024x432 locked and active refresh passed');
        }
        assert.equal(createHash('sha256').update(screen.frame).digest('hex'), frames[name]);
    }
    async function expect(name, ...input) {
        assert.ok(frames[name], 'missing frame ' + name);
        const before = screen.packets;
        step++;
        if (input.length) screen.input(...input);
        // An unchanged scene produces no bitmap delta.
        if (profile === 'notebook' && name === 'f5') {
            assert.equal(frames.f5, frames.start);
            stream.write(request(data(33, Buffer.from([1, 0, 0, 0, 0, 0, 0, 0, 255, 3, 175, 1]))));
            await screen.full();
            assert.equal(createHash('sha256').update(screen.frame).digest('hex'), frames.f5);
            last = name;
            return;
        }
        let refreshing = false;
        try {
            await screen.expect(frames[name]);
            if (profile === 'sticky' && name === 'stacked') {
                // A complete redraw must agree with the accumulated deltas
                // before we send any more input to an overlapping window.
                refreshing = true;
                stream.write(request(data(33, Buffer.from([1, 0, 0, 0, 0, 0, 0, 0, 255, 3, 175, 1]))));
                await screen.full();
                assert.equal(createHash('sha256').update(screen.frame).digest('hex'), frames[name]);
                await screen.expectStrip(true);
            }
            last = name;
        } catch (error) {
            // Only this private test fixture is hashed. Never log any
            // client data, raster bytes or session identifiers.
            const digest = createHash('sha256').update(screen.frame).digest('hex');
            const seen = Object.keys(frames).filter(key => frames[key] === digest);
            console.error('Waiting for ' + suite + ' frame ' + name +
                ', phase ' + phase + ', step ' + step + ', after ' + last +
                ', redraw ' + refreshing + ', packets ' + (screen.packets - before) +
                ', last fixture ' + (seen.join(',') || 'unmatched') + ' sha256 ' + digest);
            throw error;
        }
    }
    try {
        const lines = createInterface({input: server.stdout});
        let messages = 0, size = 0;
        for await (const line of lines) {
            size += Buffer.byteLength(line) + 1;
            assert.ok(++messages <= 4 && size <= 512 && /^[ -~]+$/.test(line), 'startup framing');
            assert.ok(line.startsWith(['RESUME ', 'TLS SHA-256 ', 'RDP ', 'CODE '][messages - 1]),
                'unexpected startup record');
            if (line.startsWith(prefix)) session = line.slice(prefix.length);
            if (line.startsWith('RDP /')) socket = line.slice(4);
            if (line.startsWith('TLS SHA-256 ')) pin = line.slice(12);
            if (line.startsWith('CODE ')) { secret = line.slice(5); break; }
        }
        assert.ok(messages === 4 && /^(?:[A-F0-9]{2}:){31}[A-F0-9]{2}$/.test(pin));
        assert.ok(session?.startsWith('build/' + profile + '.'));
        assert.match(session, /^build\/(?:[a-z]+|desk720)\.[a-zA-Z0-9]{8}$/);
        if (start) volume = session;
        assert.equal(volume, session);
        assert.ok(/^[a-f0-9]{32}$/.test(secret) && secret !== previous);
        assert.ok(socket?.startsWith(process.cwd() + '/build/rdp.'));
        assert.ok(/^\/build\/rdp\.[a-zA-Z0-9]{8}\/rdp$/.test(socket.slice(process.cwd().length)));
        assert.ok(!fs.existsSync(socket.slice(0, -3) + 'transport'));
        await connect(start || empty ? first : again);
        if (profile === 'notes') {
            await expect(start ? 'open' : 'again', ...ctrl(24));
            if (start) {
                await japanese(screen);
                await expect('draft', ...ctrl(30), ...[...'駅前で十時に集合'].map(c => unicode(c.charCodeAt(0))));
                await expect('saved', ...ctrl(31));
            }
        } else if (profile === 'desk' || tall) {
            const {operate, operateTall} = require('./appdesk.cjs');
            selectedDay = await (tall ? operateTall : operate)(() => screen, expect, connect, ctrl, selectedDay);
        } else if (start) {
            await exercise(profile, expect, connect, ctrl);
        } else {
            await resume(profile, expect, ctrl, phase);
        }
        previous = secret;
        fingerprint = pin;
        await disconnect();
        server.stdin.end('\n');
        const [status] = await done;
        assert.equal(status, 0);
        assert.ok(!fs.existsSync(socket.slice(0, -4)));
        // The guest name is stable on disk. Neither its value nor state
        // contents go into the reference log or the four-line SSH record.
        if (managed) {
            const down = spawnSync(launcher, ['resume', volume],
                {encoding: 'ascii', timeout: 15000});
            assert.ok(down.status > 0 && !down.stdout && down.stderr.includes('Reopen this desktop with managed TLS'));
        }
        if (kit || tall || installed || ui) {
            const state = volume + '/session';
            const before = createHash('sha256').update(fs.readFileSync(state)).digest('hex');
            const id = execFileSync('tools/rdp-hostname', [volume], {encoding: 'ascii', timeout: 10000});
            assert.match(id, /^IB-[A-F0-9]{12}\n$/);
            if (installed || ui) {
                if (removing) {
                    assert.equal(suite, 'inventory');
                    assert.notEqual(before, savedMemo, 'confirmed deletion must change the volume');
                }
                if (start || removing) savedMemo = before;
                assert.equal(before, savedMemo, 'reopen changed the saved volume');
            }
            if (start) computer = id;
            assert.ok(id === computer, 'guest name changed after restart');
            assert.ok(before === createHash('sha256').update(fs.readFileSync(state)).digest('hex'));
        }
        if (installed) {
            const scope = owner + '/' + Buffer.from(volume.slice(-8), 'ascii').toString('hex');
            if (suite === 'msipanel') {
                // A separate, approved query PE runs only in the test harness.
                const state = volume + '/session';
                assert.equal(readService(root, volume, scope, installed), 'IBoxTest-F64A19D5 state 1\n');
                assert.equal(createHash('sha256').update(fs.readFileSync(state)).digest('hex'), savedMemo);
            } else {
                assert.equal(readMemo(root, volume, scope), 'matches=1 installed=1 service-error=1060 bytes=42 sha256=' +
                    '752a8b846ec3ef63b2a83b239ee111923e0d016f81901b11a02fd9f68c47df20');
            }
        }
        if (check) {
            const scope = owner + '/' + Buffer.from(volume.slice(-8), 'ascii').toString('hex');
            const record = execFileSync(root + '/build/dirunit',
                ['--state-scope', scope, start || (suite === 'inventory' && phase === 'resume') ?
                    check : after, volume + '/session']);
            if (profile === 'desk' || tall) assert.equal(record.toString('ascii'), selectedDay);
        }
        if (managed) console.log('RDP ' + profile + (start ? ' managed operation passed' :
            ' managed restart passed, checked issuer and fresh code, rejected previous code and downgrade'));
        else console.log('RDP ' + profile + (start ? ' operation passed' :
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
        await station('new');
        if (again) await station('resume');
        if (suite === 'inventory') {
            await station('remove');
            await station('empty');
            console.log('RDP ' + profile + ' cancelled without a write, removed and reopened empty');
        }
    } finally {
        if (volume) fs.rmSync(volume, {recursive: true});
    }
})().then(() => { process.exitCode = 0; }).catch(error => { console.error(error); process.exitCode = 1; });
