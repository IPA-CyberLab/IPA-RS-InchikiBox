// Measure the complete private station, not the test client. No production
// listener is added. The client reconstructs every bitmap before accepting
// a save, datagram, device operation or service reply. Warm-up data are outside the measured intervals.
'use strict';
const fs = require('node:fs');
const {once} = require('node:events');
const {spawn, execFileSync} = require('node:child_process');
const {X509Certificate, createHash} = require('node:crypto');
const {createInterface} = require('node:readline');
const {setTimeout: delay} = require('node:timers/promises');
const assert = require('node:assert/strict');
const {open, handshake, keyboard, scan, unicode, pointer, Display} = require('./client.cjs');
const [commit, host, profile] = process.argv.slice(2);
assert.ok(process.argv.length === 5 && ['notes', 'desk720', 'notebook', 'panel', 'panelarm', 'meter', 'meterarm', 'inventory', 'inventoryarm', 'traffic'].includes(profile));
const tall = profile === 'desk720';
const notebook = profile === 'notebook';
const panel = profile === 'panel' || profile === 'panelarm';
const meter = profile === 'meter' || profile === 'meterarm';
const inventory = profile === 'inventory' || profile === 'inventoryarm';
const device = meter || inventory;
const traffic = profile === 'traffic';
const deviceApp = profile.endsWith('arm') ? 'x86_64' : 'aarch64';
const service = profile === 'panelarm' ? 'aarch64' : 'x86_64';
const dirName = new RegExp('^build/' + profile + '\\.[a-zA-Z0-9]{8}$');
const rows = tall ? 768 : 432;
const fast = tall ? 0x401 : 0;
const attachedCount = tall ? 9 : 7;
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
const frames = device ? require('./meter.cjs')(deviceApp, inventory) : {};
const reference = traffic ? 'tests/traffic/frames.sha256' : panel ? 'tests/msipanel/frames.sha256' :
    notebook ? 'tests/msiiconapp/frames.sha256' : tall ? 'tests/appdesk/frames720.sha256' : 'tests/inkpad/frames.sha256';
for (const line of device ? [] : fs.readFileSync(reference, 'ascii').trim().split('\n')) {
    if (panel && !line.includes('  msipanel-' + service + '-')) continue;
    if (notebook && !line.includes('  msiiconapp-x86_64-')) continue;
    const [, hash, name] = line.match(/^([a-f0-9]{64})  (?:appdesk|inkpad|traffic|msiiconapp-x86_64|msipanel-(?:x86_64|aarch64))-(\w+)\.ppm$/);
    frames[name] = hash;
}
const ctrl = key => [scan(29), scan(key), scan(key, 0x8000), scan(29, 0x8000)];
const notes = ['駅前で十時に集合', '会議は十時に変更'].map(s =>
    [...ctrl(30), ...[...s].map(c => unicode(c.charCodeAt(0))), ...ctrl(31)]);
const rounds = 32;
const transfers = [];
if (traffic) {
    const lines = fs.readFileSync('tests/traffic/rounds.sha256', 'ascii').trim().split('\n');
    assert.equal(lines.length, rounds);
    for (const line of lines) {
        const [, digest, index] = line.match(/^([a-f0-9]{64})  traffic-round(\d+)\.ppm$/);
        assert.equal(+index, transfers.length + 1);
        transfers.push(digest);
    }
}
const click = x => [pointer(0x9000, x, 152), pointer(0x1000, x, 152)];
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
        // of the launcher, RDP adapter, seat, broker, two or four PE workers and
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
    reports.push([commit, host, n, (profile === 'notes' ? 'rdp' : profile) + '-' + phase, duration, before ? after.ticks - before.ticks : '',
        hz, after.ids.size, after.rss, after.pss, times.length, value(.5), value(.95), value(1), bytes].join('\t'));
}
class Station {
    constructor(index) {
        this.inputs = notes;
        this.check = 'InkInstalledEast';
        if (traffic) {
            this.check = 'NoFiles';
            this.inputs = [click(930), click(258)];
        }
        if (inventory) {
            this.target = 42 + index;
            this.check = 'Node' + this.target;
            this.inputs = [[scan(63), scan(63, 0x8000)], [scan(77, 0x100), scan(77, 0x8100)]];
        } else if (meter) {
            this.target = 18 + index;
            this.check = 'Meter' + this.target;
            this.inputs = [[scan(61), scan(61, 0x8000)], [scan(75, 0x100), scan(75, 0x8100)]];
        }
        if (panel) {
            this.reply = index + 1;
            this.pulse = [scan(63), scan(63, 0x8000)];
        }
        if (notebook) {
            const {text} = require('./appdesk.cjs');
            this.lines = index ? ['西の予定', '西の計算'] : ['東の予定', '東の計算'];
            this.inputs = this.lines.map(line => [...ctrl(30), ...text(line), ...ctrl(31)]);
        }
        if (tall) {
            const {text} = require('./appdesk.cjs');
            this.name = index ? 'west' : 'east';
            this.check = index ? 'TallWest' : 'TallEast';
            this.title = index ? '西の計算' : '東の計算';
            this.answer = index ? '767' : '168';
            this.math = index ? '777-10=' : '123+45=';
            this.lines = [index ? '西の最終行' : '東の最終行', this.title + '中'];
            this.inputs = this.lines.map(line => [...ctrl(30), ...text(line), ...ctrl(31)]);
        }
    }
    async start() {
        this.child = spawn('tools/rdp-notes', ['new', profile], {stdio: ['pipe', 'pipe', 'inherit']});
        this.done = once(this.child, 'exit');
        for await (const line of createInterface({input: this.child.stdout})) {
            if (line.startsWith('RESUME tools/rdp-notes resume ')) this.volume = line.split(' ')[3];
            if (line.startsWith('RDP /')) this.socket = line.slice(4);
            if (line.startsWith('TLS SHA-256 ')) this.pin = line.slice(12);
            if (line.startsWith('CODE ')) { this.code = line.slice(5); break; }
        }
        assert.match(this.volume, dirName);
        assert.ok(this.socket?.startsWith(process.cwd() + '/build/rdp.'));
        assert.ok(/^[a-f0-9]{32}$/.test(this.code));
        this.cert = fs.readFileSync(this.socket + '.crt');
        assert.equal(new X509Certificate(this.cert).fingerprint256, this.pin);
        await this.connect(true);
    }
    async connect(first) {
        this.stream = await open(this.socket, this.cert);
        this.stream.on('error', () => {});
        await handshake(this.stream, 24, false, 1, rows, 1024, fast, rows - 48);
        const display = this.display = new Display(this.stream, 24, rows, tall, fast);
        await display.full();
        await display.expectStrip(false);
        display.input(...keyboard(this.code), scan(28));
        if (traffic) {
            await display.expect(first ? frames.empty : transfers[rounds - 1]);
            await display.expectStrip(true);
            return;
        }
        if (device) {
            const initial = inventory ? frames.blank : frames.start;
            const restored = frames[(inventory ? 'loaded' : 'restored') + this.target];
            await display.expect(first ? initial : restored);
            await display.expectStrip(true);
            return;
        }
        if (panel) {
            await display.expect(first ? frames.start : this.finalReply);
            await display.expectStrip(true);
            return;
        }
        if ((tall || notebook) && !first) {
            const saved = createHash('sha256').update(this.expected[0]).digest('hex');
            await display.expect(saved);
        } else await display.expect(frames[tall || notebook ? 'start' : first ? 'initial' : 'saved']);
        await display.expectStrip(true);
        if (first && tall) await this.openApps();
        else if (first) {
            display.input(...(notebook ? [scan(28), scan(28, 0x8000)] : ctrl(24)));
            await display.expect(frames.open);
        }
    }
    async openApps() {
        const {stroke, click, calendar, text} = require('./appdesk.cjs');
        const show = async (name, ...events) => {
            this.display.input(...events);
            await this.display.expect(frames[name]);
        };
        await show('paper', ...stroke(2));
        await show(this.name + 'written', ...text(this.title), ...stroke(28));
        await show(this.name + 'calc', ...click(117, 185));
        await show(this.name + 'copy', ...text(this.math), ...ctrl(46));
        await show(this.name + 'focus', ...click(117, 120));
        this.day = await calendar(this.display, ...ctrl(47), ...click(117, 267));
    }
    async primeLine(index) {
        const {click, label} = require('./appdesk.cjs');
        this.display.input(...click(690, 610), ...this.inputs[index]);
        for (let n = 0; n < 300; n++) {
            await this.display.update();
            const frame = this.display.frame;
            const ink = (y, value) => label(frame, 622, y, value, 0x1f2936, 0xffffff);
            if (ink(99, this.title) && ink(141, this.answer) && ink(603, this.lines[index]) &&
                label(frame, 744, 51, '保存しました', 0xc5efde, 0x155650) &&
                label(frame, 100, 678, this.day, 0x723550, 0xf4d5da)) return;
        }
        throw new Error('missing four-application save');
    }
    async primeMemo(index) {
        const {label} = require('./appdesk.cjs');
        this.display.input(...this.inputs[index]);
        for (let n = 0; n < 300; n++) {
            await this.display.update();
            const frame = this.display.frame;
            if (label(frame, 302, 109, this.lines[index], 0x1f2936, 0xffffff) &&
                label(frame, 424, 61, '保存しました', 0xc5efde, 0x155650)) return;
        }
        throw new Error('missing installed memo save');
    }
    async warm() {
        if (traffic) {
            for (const [x, name] of [[258, 'small'], [619, 'ipv6'], [930, 'large'], [352, 'middle']]) {
                this.display.input(...click(x));
                await this.display.expect(frames[name]);
            }
            return;
        }
        if (panel) {
            // Different initial counts make a stale or interchanged display observable.
            for (const name of ['first', 'second'].slice(0, this.reply)) {
                this.display.input(...this.pulse);
                await this.display.expect(frames[name]);
            }
            this.baseline = Buffer.from(this.display.frame);
            return;
        }
        this.expected = [];
        if (device) {
            // Each simultaneous pair has a distinct persisted value. Check
            // the encoded screen before timing exact full-frame transitions.
            if (inventory) {
                const second = this.target % 10 + 1;
                this.display.input(scan(5), scan(5, 0x8000));
                await this.display.expect(frames.digit);
                this.display.input(scan(second), scan(second, 0x8000));
                await this.display.expect(frames['draft' + this.target]);
            } else {
                for (let n = 18; n <= this.target; ++n) {
                    this.display.input(scan(77, 0x100), scan(77, 0x8100));
                    await this.display.expect(frames['changed' + n]);
                }
            }
            this.display.input(scan(60), scan(60, 0x8000));
            await this.display.expect(frames[(inventory ? 'save' : 'saved') + this.target]);
            const steps = inventory ? ['loaded', 'plus'] : ['restored', 'lower'];
            for (const i of [1, 0]) {
                this.display.input(...this.inputs[i]);
                await this.display.expect(frames[steps[i] + this.target]);
                this.expected[i] = Buffer.from(this.display.frame);
            }
            return;
        }
        for (const i of [1, 0]) {
            if (tall) await this.primeLine(i);
            else if (notebook) await this.primeMemo(i);
            else {
                this.display.input(...this.inputs[i]);
                await this.display.expect(frames[i ? 'written' : 'saved']);
            }
            this.expected[i] = Buffer.from(this.display.frame);
        }
    }
    async probe() {
        const {label} = require('./appdesk.cjs');
        const digits = String(++this.reply).padEnd(2, ' ');
        assert.equal(digits.length, 2);
        const begin = now();
        this.display.input(...this.pulse);
        for (let i = 0; i < 128; i++) {
            await this.display.update();
            const frame = this.display.frame;
            // Each of the two independently checked glyphs is 8 by 16 pixels.
            // Outside that field the entire image must equal the known good frame.
            if (!label(frame, 639, 242, digits, 0x152a45, 0xf0f5fa)) continue;
            for (let y = 242; y < 258; ++y) {
                const start = 16 + 3 * (1024 * y + 639);
                frame.copy(this.baseline, start, start, start + 3 * 16);
            }
            if (this.baseline.equals(frame)) return now() - begin;
        }
        throw new Error('no complete service reply frame');
    }
    // Alternate a 24-byte IPv4 send from x64 with a 1 KiB IPv6 send
    // from ARM64. Both windows must show the same transfer count.
    async transfer(i) {
        const begin = now();
        this.display.input(...this.inputs[i & 1]);
        await this.display.expect(transfers[i - 1]);
        return now() - begin;
    }
    async save(i) {
        const begin = now();
        this.display.input(...this.inputs[i]);
        for (let n = 0; n < 800; n++) {
            await this.display.update();
            if (this.expected[i].equals(this.display.frame)) return now() - begin;
        }
        throw new Error('no complete operation frame');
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
                const owner = profile === 'notes' ? 'rdp' : 'rdp-' + profile;
                const scope = owner + '/' + Buffer.from(this.volume.slice(-8), 'ascii').toString('hex');
                if (panel) {
                    const {readService} = require('./workspaces.cjs');
                    assert.equal(readService(process.cwd(), this.volume, scope, service), 'IBoxTest-F64A19D5 state 1\n');
                } else if (notebook) {
                    const {readMemo} = require('./workspaces.cjs');
                    const bytes = Buffer.from('\ufeff' + this.lines[0] + '\r\n'.repeat(5), 'utf16le');
                    const digest = createHash('sha256').update(bytes).digest('hex');
                    assert.equal(readMemo(process.cwd(), this.volume, scope),
                        'matches=1 installed=1 service-error=1060 bytes=' + bytes.length + ' sha256=' + digest);
                } else execFileSync('build/dirunit', ['--state-scope', scope, this.check, this.volume + '/session']);
            }
        } finally {
            if (dirName.test(this.volume))
                fs.rmSync(this.volume, {recursive: true, force: true});
        }
    }
}
async function run(n) {
    const stations = Array.from({length: n}, (_, index) => new Station(index));
    const all = async fn => {
        const results = await Promise.allSettled(stations.map(fn));
        for (const result of results) if (result.status === 'rejected') throw result.reason;
        return results.map(r => r.value);
    };
    async function idle(attached) {
        const expected = (attached ? attachedCount : attachedCount - 1) * n;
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
        for (let i = 1; i <= rounds; i++) times.push(...await all(s => panel ? s.probe() : traffic ? s.transfer(i) : s.save(i & 1)));
        record(n, 'interactive', now() - begin, before, sample(stations, true), times, received() - startBytes);
        if (panel) for (const station of stations)
            station.finalReply = createHash('sha256').update(station.baseline).digest('hex');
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
    if (device || traffic) await run(4);
    console.log('commit\thost\tsessions\tphase\twall_ns\tcpu_ticks\thz\tprocesses\trss_kib\tpss_kib\tinputs\tp50_ns\tp95_ns\tmax_ns\tbitmap_bytes');
    console.log(reports.join('\n'));
})().then(() => { process.exitCode = 0; }).catch(e => { console.error(e); process.exitCode = 1; });
