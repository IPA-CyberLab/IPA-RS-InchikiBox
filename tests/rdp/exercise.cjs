'use strict';
const fs = require('node:fs');
const net = require('node:net');
const {once} = require('node:events');
const {spawn, execFileSync} = require('node:child_process');
const {createHash} = require('node:crypto');
const {createInterface} = require('node:readline');
const assert = require('node:assert/strict');
const {setTimeout: delay} = require('node:timers/promises');
const {open, hello, packet, handshake, clientInfo, initial, keyboard, scan, unicode,
    pointer, event, fast, Display} = require('./client.cjs');

const dir = process.argv[2], socket = dir + '/rdp';
const cert = fs.readFileSync(dir + '/transport/station.crt');
const goldens = Object.fromEntries(fs.readFileSync('tests/inkpad/frames.sha256', 'ascii').trim()
    .split('\n').map(line => {
        const [, hash, name] = line.match(/^([a-f0-9]{64})  inkpad-(\w+)\.ppm$/);
        return [name, hash];
    }));
const digest = data => createHash('sha256').update(data).digest('hex');
async function closed(stream) {
    if (!stream.destroyed) {
        stream.resume();
        await once(stream, 'close');
    }
    await delay(70);
}
async function run(server) {
    const input = createInterface({input: server.stdout});
    let secret;
    for await (const line of input) {
        if (line.startsWith('CODE ')) { secret = line.slice(5); break; }
    }
    assert.ok(/^[a-f0-9]{32}$/.test(secret));
    assert.equal(fs.lstatSync(socket).mode & 511, 0o600);
    const reject = net.connect(socket);
    await once(reject, 'connect');
    reject.write(hello(0));
    const reply = await packet(reject);
    assert.equal(reply[7], 3);
    assert.equal(reply.readUInt32LE(11), 1);
    await closed(reject);
    // A clean TLS disconnect before GCC must leave the endpoint reusable.
    const early = await open(socket, cert);
    early.end();
    await closed(early);
    // Fast-path framing is only available after TLS and activation.
    const premature = await open(socket, cert);
    premature.write(fast(scan(28)));
    await closed(premature);
    const malformed = await open(socket, cert);
    await handshake(malformed, 24);
    await new Display(malformed, 24).full();
    // A valid login followed by an unknown event in one packet must
    // never attach the seat, even transiently (counted below).
    const batch = fast(...keyboard(secret), scan(28), scan(28));
    batch[batch.length - 2] = 0xe0;
    malformed.write(batch);
    await closed(malformed);
    // A near match or a different width must not select the larger surface.
    for (const [w, h] of [[1024, 431], [800, 432]]) {
        const classic = await open(socket, cert);
        await handshake(classic, 24, false, 1, h, w);
        const locked = new Display(classic, 24);
        await locked.full();
        classic.end();
        await closed(classic);
    }
    const bad = await open(socket, cert);
    bad.write(initial(24, 0));
    await closed(bad);
    const invalid = await open(socket, cert);
    await assert.rejects(handshake(invalid, 24, false, 2), /closed stream/);
    await closed(invalid);
    const logon = await open(socket, cert);
    await handshake(logon, 24, true);
    logon.write(clientInfo(true)); // synthetic one-unit field, never a password
    await closed(logon);
    console.log('TLS-only, negotiated protocol check and Windows logon rejection passed');

    const ctrl = key => [scan(29), scan(key), scan(key, 0x8000), scan(29, 0x8000)];
    const s = await open(socket, cert);
    await handshake(s, 24, false, 1, 384, 1024, 0x401);
    console.log('RDP demand/confirm, channel joins, synchronization and control passed');
    const display = new Display(s, 24, 384, false, 0x401);
    await display.full();
    const prompt = digest(display.frame);
    assert.ok(display.compressed && display.received < display.rawBytes);
    assert.ok(display.packets < 96);
    console.log('RDP login bitmap payloads, raw=' + display.rawBytes + ' encoded=' + display.received +
        ' packets=' + display.packets);
    assert.notEqual(prompt, goldens.initial);
    const busy = net.connect(socket);
    await once(busy, 'connect');
    await closed(busy);
    s.write(fast(...keyboard(secret.slice(1)), scan(28)));
    await display.update();
    // The actual desktop is still available for a local viewer as no
    // attachment can have been started by an invalid login.
    const fresh = execFileSync('build/seat', ['--workspace', 'snapshot', dir],
        {maxBuffer: 2 * 1024 * 1024, timeout: 7000});
    assert.equal(digest(fresh), goldens.initial);
    console.log('Wrong code left guest unattached, second RDP client rejected');
    const auth = fast(...keyboard(secret), scan(28));
    // Split the extended length between records. Send the smallest
    // legal (three-byte) sync PDU and the start of the login together.
    s.write(Buffer.concat([fast(event(0, 0, 0)), auth.subarray(0, 2)]));
    await delay(5);
    s.write(auth.subarray(2));
    await display.expect(goldens.initial);
    s.write(fast(pointer(0x9000, 382, 298), pointer(0x1000, 382, 298)));
    await display.expect(goldens.open);
    const start = display.received;
    s.write(fast(...ctrl(30), ...[...'駅前で十時に集合'].flatMap(c =>
        [unicode(c.charCodeAt(0)), event(5, 0x8000, c.charCodeAt(0))])));
    await display.expect(goldens.draft);
    console.log('Matched original 24-bit launch, click, Unicode draft, update bytes=' +
        (display.received - start));
    s.end();
    await closed(s);
    const again = await open(socket, cert, 'TLSv1.2');
    await handshake(again, 24, false, 0, 384, 1024, 1);
    const resumed = new Display(again, 24, 384, false, 1);
    await resumed.full();
    assert.equal(digest(resumed.frame), prompt);
    assert.equal(resumed.compressed, 0);
    assert.equal(resumed.packets, 96);
    assert.equal(resumed.received, 96 * (22 + 4 * 1024 * 3));
    resumed.input(...keyboard(secret), scan(28));
    await resumed.expect(goldens.resume);
    // Switch from slow-path code entry to fast-path shortcuts over TLS 1.2.
    again.write(fast(...ctrl(31)));
    await resumed.expect(goldens.saved);
    fs.writeFileSync('build/rdp-saved.ppm', resumed.frame);
    console.log('TLS reconnect required code, draft survived, Ctrl+S matched saved frame');
    again.end();
    await closed(again);
    const low = await open(socket, cert);
    await handshake(low, 16, false, 1, 384, 1024, 0x400);
    const reduced = new Display(low, 16, 384, false, 0x400);
    await reduced.full();
    assert.ok(reduced.compressed && reduced.received < reduced.rawBytes);
    const expected = Buffer.from(resumed.frame);
    for (let i = 16; i < expected.length; i++) expected[i] &= (i - 16) % 3 === 1 ? 252 : 248;
    reduced.input(...keyboard(secret), scan(28));
    await reduced.expect(digest(expected));
    console.log('16-bit RGB565 reconnect matched the complete saved desktop');
    reduced.input(scan(1));
    await closed(low);
}
const child = spawn('tools/rdp', ['serve', dir], {stdio: ['pipe', 'pipe', 'pipe']});
const exit = once(child, 'close');
let diagnostics = '';
child.stderr.on('data', chunk => {
    diagnostics += chunk.toString();
    process.stderr.write(chunk);
});
process.exitCode = 1;
run(child).then(async () => {
    child.stdin.end('\n');
    const [status] = await exit;
    assert.equal(status, 0);
    assert.match(diagnostics, /RDP TLSv1\.[23] established, waiting for client settings/);
    assert.match(diagnostics, /RDP connect: client closed before attachment/);
    assert.match(diagnostics, /RDP client settings received/);
    assert.match(diagnostics, /RDP connect: fast-path input before activation/);
    assert.match(diagnostics, /RDP active: unsupported fast-path event/);
    assert.equal((diagnostics.match(/RDP fast-path input received/g) || []).length, 2);
    assert.equal((diagnostics.match(/RDP fast-path bitmap output selected/g) || []).length, 2);
    assert.equal((diagnostics.match(/RDP short RLE rectangles selected/g) || []).length, 2);
    assert.equal((diagnostics.match(/RDP seat attached/g) || []).length, 3);
    assert.equal((diagnostics.match(/RDP first desktop update queued/g) || []).length, 3);
    assert.ok(!fs.existsSync(socket));
    process.exitCode = 0;
}).catch(error => {
    child.kill();
    console.error(error);
    process.exitCode = 1;
});
