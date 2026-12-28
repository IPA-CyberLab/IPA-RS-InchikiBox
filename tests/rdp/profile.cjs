// Measure the complete private station, not the test client. No production
// listener is added. The client reconstructs every bitmap before accepting
// a save. The two reference frame buffers are populated by untimed writes.
'use strict';
const fs = require('node:fs');
const {once} = require('node:events');
const {spawn, execFileSync} = require('node:child_process');
const {X509Certificate} = require('node:crypto');
const {createInterface} = require('node:readline');
const {setTimeout: delay} = require('node:timers/promises');
const assert = require('node:assert/strict');
const {open, handshake, keyboard, scan, unicode, Display} = require('./client.cjs');
const [commit, host] = process.argv.slice(2);
// Linux AT_CLKTCK for both of the supported little-endian 64-bit hosts.
function clockTicks() {
    const auxv = fs.readFileSync('/proc/self/auxv');
    for (let i = 0; i + 16 <= auxv.length; i += 16) {
        const key = auxv.readBigUInt64LE(i);
        if (!key) break;
        if (key === 17n) return Number(auxv.readBigUInt64LE(i + 8));
    }
    throw new Error('missing AT_CLKTCK');
}
const hz = clockTicks();
assert.match(commit, /^[0-9a-f]{40}$/);
assert.match(host, /^(x86_64|aarch64)$/);
assert.ok(Number.isSafeInteger(hz) && hz > 0);
const now = () => process.hrtime.bigint();
const frames = {};
for (const line of fs.readFileSync('tests/inkpad/frames.sha256', 'ascii').trim().split('\n')) {
    const [, hash, name] = line.match(/^([a-f0-9]{64})  inkpad-(\w+)\.ppm$/);
    frames[name] = hash;
}
const ctrl = key => [scan(29), scan(key), scan(key, 0x8000), scan(29, 0x8000)];
const inputs = ['駅前で十時に集合', '会議は十時に変更'].map(s =>
    [...ctrl(30), ...[...s].map(c => unicode(c.charCodeAt(0))), ...ctrl(31)]);
const rounds = 32;
function sample(stations, memory) {
    const ids = new Set();
    let ticks = 0, rss = 0, pss = 0;
    function read(pid, path, optional = false) {
        try { return fs.readFileSync('/proc/' + pid + '/' + path, 'ascii'); }
        catch (e) {
            if (optional && ['EACCES', 'ENOENT', 'EPERM'].includes(e.code)) return '';
            throw e;
        }
    }
    function visit(pid) {
        // Some sandbox procfs implementations list sibling thread IDs
        // (V8 workers in particular) among children. Count each mm once.
        const status = read(pid, 'status');
        const tgid = status.match(/^Tgid:\s+(\d+)$/m);
        assert.ok(tgid, 'missing process leader');
        if (tgid[1] !== String(pid)) return;
        const stat = read(pid, 'stat');
        const fields = stat.slice(stat.lastIndexOf(')') + 2).split(' ');
        const id = pid + '/' + fields[19];
        assert.ok(!ids.has(id) && ids.size < 32 && fields[0] !== 'Z');
        ids.add(id);
        ticks += Number(fields[11]) + Number(fields[12]);
        if (memory) {
            const details = read(pid, 'smaps_rollup', true) || read(pid, 'smaps', true);
            const sum = re => [...details.matchAll(re)].reduce((n, m) => n + Number(m[1]), 0);
            if (/^Rss:/m.test(details)) rss += sum(/^Rss:\s+(\d+) kB/gm);
            else {
                const match = status.match(/^VmRSS:\s+(\d+) kB/m);
                rss += match ? Number(match[1]) : NaN;
            }
            pss += /^Pss:/m.test(details) ? sum(/^Pss:\s+(\d+) kB/gm) : NaN;
        }
        // All our forks originate on the main thread. A session consists
        // of the launcher, RDP adapter, seat, broker, two PE workers and
        // (only when attached) the adapter's seat connection.
        const children = read(pid, 'task/' + pid + '/children').trim();
        if (children) for (const child of children.split(/\s+/)) visit(child);
    }
    for (const s of stations) visit(s.child.pid);
    assert.ok(Number.isSafeInteger(ticks));
    return {ids, ticks, rss: Number.isFinite(rss) ? rss : '', pss: Number.isFinite(pss) ? pss : ''};
}
const reports = [];
function record(n, phase, duration, before, after, times = [], bytes = '') {
    times.sort((a, b) => a < b ? -1 : a > b ? 1 : 0);
    if (before) assert.deepEqual(before.ids, after.ids, 'worker changed during measurement');
    const value = p => times.length ? times[Math.ceil(times.length * p) - 1] : '';
    reports.push([commit, host, n, 'rdp-' + phase, duration, before ? after.ticks - before.ticks : '',
        hz, after.ids.size, after.rss, after.pss, times.length, value(.5), value(.95), value(1), bytes].join('\t'));
}
class Station {
    async start() {
        this.child = spawn('tools/rdp-notes', ['new'], {stdio: ['pipe', 'pipe', 'inherit']});
        this.done = once(this.child, 'exit');
        for await (const line of createInterface({input: this.child.stdout})) {
            if (line.startsWith('RESUME tools/rdp-notes resume ')) this.volume = line.split(' ')[3];
            if (line.startsWith('RDP /')) this.socket = line.slice(4);
            if (line.startsWith('TLS SHA-256 ')) this.pin = line.slice(12);
            if (line.startsWith('CODE ')) { this.code = line.slice(5); break; }
        }
        assert.match(this.volume, /^build\/notes\.[a-zA-Z0-9]{8}$/);
        assert.ok(this.socket?.startsWith(process.cwd() + '/build/rdp.'));
        assert.ok(/^[a-f0-9]{32}$/.test(this.code));
        this.cert = fs.readFileSync(this.socket + '.crt');
        assert.equal(new X509Certificate(this.cert).fingerprint256, this.pin);
        await this.connect(true);
    }
    async connect(first) {
        this.stream = await open(this.socket, this.cert);
        this.stream.on('error', () => {});
        await handshake(this.stream, 24, false, 1, 432);
        const display = this.display = new Display(this.stream, 24, 432);
        await display.full();
        await display.expectStrip(false);
        display.input(...keyboard(this.code), scan(28));
        await display.expect(frames[first ? 'initial' : 'saved']);
        await display.expectStrip(true);
        if (first) {
            display.input(...ctrl(24));
            await display.expect(frames.open);
        }
    }
    async warm() {
        this.expected = [];
        for (const i of [1, 0]) {
            this.display.input(...inputs[i]);
            await this.display.expect(frames[i ? 'written' : 'saved']);
            this.expected[i] = Buffer.from(this.display.frame);
        }
    }
    async save(i) {
        const begin = now();
        this.display.input(...inputs[i]);
        for (let n = 0; n < 800; n++) {
            await this.display.update();
            if (this.expected[i].equals(this.display.frame)) return now() - begin;
        }
        throw new Error('no complete saved frame');
    }
    async disconnect() {
        const closed = once(this.stream, 'close');
        this.stream.end();
        this.stream.resume();
        await closed;
        this.stream = null;
    }
    async cleanup(good) {
        try {
            this.stream?.destroy();
            if (!this.child) return;
            if (this.child.exitCode === null && this.child.signalCode === null) this.child.stdin.end('\n');
            const [status] = await this.done;
            if (good) {
                assert.equal(status, 0);
                const scope = 'rdp/' + Buffer.from(this.volume.slice(-8), 'ascii').toString('hex');
                execFileSync('build/dirunit', ['--state-scope', scope, 'InkInstalledEast', this.volume + '/session']);
            }
        } finally {
            if (/^build\/notes\.[a-zA-Z0-9]{8}$/.test(this.volume))
                fs.rmSync(this.volume, {recursive: true, force: true});
        }
    }
}
async function run(n) {
    const stations = Array.from({length: n}, () => new Station());
    const all = async fn => {
        const results = await Promise.allSettled(stations.map(fn));
        for (const result of results) if (result.status === 'rejected') throw result.reason;
        return results.map(r => r.value);
    };
    async function idle(attached) {
        const expected = (attached ? 7 : 6) * n;
        let before;
        for (let i = 0; i < 120; i++) {
            await delay(25);
            before = sample(stations, false);
            if (before.ids.size === expected) break;
        }
        assert.equal(before.ids.size, expected);
        const begin = now();
        await delay(500);
        record(n, attached ? 'connected' : 'disconnected', now() - begin, before, sample(stations, true));
    }
    let good = false;
    try {
        let begin = now();
        await all(s => s.start());
        record(n, 'startup', now() - begin, null, sample(stations, true));
        await all(s => s.warm());
        await idle(true);
        const before = sample(stations, false);
        const received = () => stations.reduce((v, s) => v + s.display.received, 0);
        const startBytes = received(), times = [];
        begin = now();
        for (let i = 1; i <= rounds; i++) times.push(...await all(s => s.save(i & 1)));
        record(n, 'interactive', now() - begin, before, sample(stations, true), times, received() - startBytes);
        await all(s => s.disconnect());
        await idle(false);
        begin = now();
        await all(s => s.connect(false));
        record(n, 'reconnect', now() - begin, null, sample(stations, true));
        await all(s => s.disconnect());
        good = true;
    } finally { await all(s => s.cleanup(good)); }
}
process.exitCode = 1;
(async () => {
    await run(1);
    await run(2);
    console.log('commit\thost\tsessions\tphase\twall_ns\tcpu_ticks\thz\tprocesses\trss_kib\tpss_kib\tinputs\tp50_ns\tp95_ns\tmax_ns\tbitmap_bytes');
    console.log(reports.join('\n'));
})().then(() => { process.exitCode = 0; }).catch(e => { console.error(e); process.exitCode = 1; });
