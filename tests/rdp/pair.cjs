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
const diary = process.argv[4] === 'diary';
const tall = process.argv[4] === 'desk720';
const apps = tall || process.argv[4] === 'desk';
const panel = process.argv[4] === 'panel';
const notebook = process.argv[4] === 'notebook';
const paper = notebook || process.argv[4] === 'paper';
const meter = process.argv[4] === 'meter';
const inventory = process.argv[4] === 'inventory';
const hardware = meter || inventory;
const traffic = process.argv[4] === 'traffic';
const bar = diary || apps || paper || panel || hardware || traffic;
assert.equal(process.argv.length, bar ? 5 : 4);
const suite = traffic ? 'traffic' : panel ? 'msipanel' : notebook ? 'msiiconapp' :
    paper ? 'msipaper' : apps ? 'appdesk' : diary ? 'daybook' : 'inkpad';
const basis = paper ? 'pod' : tall ? 'frames720' : 'frames';
const ui = fresh ? 'aarch64' : 'x86_64';
const frames = hardware ? require('./meter.cjs')(ui, inventory) : {};
const list = hardware ? [] : fs.readFileSync('tests/' + suite + '/' + basis + '.sha256', 'ascii').trim().split('\n');
for (const line of list) {
    if (panel) {
        const [, hash, cpu, state] = line.match(/^([a-f0-9]{64})  msipanel-(aarch64|x86_64)-(\w+)\.ppm$/);
        frames[cpu + state] = hash;
        continue;
    }
    const [, hash, app, name] = line.match(/^([a-f0-9]{64})  (\w+)-(\w+)\.ppm$/);
    assert.equal(app, suite);
    frames[name] = hash;
}
const hash = b => createHash('sha256').update(b).digest('hex');
const ctrl = key => [scan(29), scan(key), scan(key, 0x8000), scan(29, 0x8000)];
const next = [scan(56), scan(15), scan(15, 0x8000), scan(56, 0x8000)];
const pair = traffic ? [
    {name: 'east', saved: 'middle', restart: 'empty'},
    {name: 'west', saved: 'small', restart: 'empty'}
] : inventory ? ['east', 'west'].map((name, i) => ({
    name, value: 42 + i,
    saved: (fresh ? 'save' : 'confirm') + (42 + i),
    restart: fresh ? 'blank' : 'loaded' + (42 + i)
})) : meter ? ['east', 'west'].map((name, i) => ({
    name, value: 18 + i,
    saved: (fresh ? 'saved' : 'restored') + (18 + i),
    restart: fresh ? 'start' : 'resumed' + (18 + i)
})) : panel ? [
    {name: 'east', service: 'aarch64', saved: 'aarch64first', restart: 'aarch64start'},
    {name: 'west', service: 'x86_64', saved: 'x86_64second', restart: 'x86_64start'}
] : paper ? [
    {name: 'east', first: '一日の予定', text: '九時に集合', saved: 'eastsave', restart: 'eaststart'},
    {name: 'west', first: '十時の予定', text: '西口に集合', saved: 'westsave', restart: 'weststart'}
] : apps ? [
    {name: 'east', text: '東の計算', math: '123+45=', saved: 'eastsaved', restart: 'restart'},
    {name: 'west', text: '西の計算', math: '777-10=', saved: 'westsaved', restart: 'restart'}
] : diary ? [
    {name: 'east', text: '東の予定', saved: 'eastsaved'},
    {name: 'west', text: '西の予定', saved: 'westsaved'}
] : [
    {name: 'east', text: '駅前で十時に集合', saved: 'saved', restart: 'restart', reopen: 'again'},
    {name: 'west', text: '会議は十時に変更', saved: 'written', restart: 'final', reopen: 'reopened'}
];
async function setup(desk) {
    const dir = fs.readFileSync(base + '/' + desk.name + '/link', 'utf8').trim();
    assert.match(dir, /^build\/link\.[a-zA-Z0-9]{8}$/);
    desk.dir = dir;
    const server = spawn('tools/rdp-link', [tall ? 'serve720' : 'serve', dir], {stdio: ['pipe', 'pipe', 'inherit']});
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
    const height = tall ? 768 : bar ? 432 : 384;
    const extra = apps && i === 0 ? 0x401 : 0;
    await handshake(stream, 24, false, 1, height, 1024, extra, tall ? 720 : 384);
    const display = desk.display = new Display(stream, 24, height, apps && i === 0, extra);
    await display.full();
    if (bar) await display.expectStrip(false);
    const first = (paper || panel || hardware || traffic) ? desk.restart : bar ? 'start' : 'initial';
    const expected = frames[resume ? desk.saved : (fresh || diary) ? first : desk.restart];
    assert.match(expected, /^[0-9a-f]{64}$/);
    assert.notEqual(hash(display.frame), expected);
    display.input(...keyboard(pair[1 - i].secret), scan(28));
    await display.update();
    const check = execFileSync('build/seat', [tall ? '--workspace-720' : '--workspace', 'snapshot', desk.dir],
        {maxBuffer: tall ? 2211856 : 1179664, timeout: 6000});
    assert.equal(hash(check), expected);
    display.input(...keyboard(desk.secret), scan(28));
    await display.expect(expected);
    if (bar) await display.expectStrip(true);
}
async function openDocument(desk) {
    const screen = desk.display;
    if (paper) {
        screen.input(scan(28), scan(28, 0x8000));
        await screen.expect(frames[desk.name + (fresh ? 'open' : 'reopened')]);
        return;
    }
    if (apps) {
        if (fresh && tall) {
            screen.input(scan(2), scan(2, 0x8000));
            await screen.expect(frames.paper);
        } else if (fresh) {
            await require('./appdesk.cjs').calendar(screen, scan(4), scan(4, 0x8000));
            screen.input(...ctrl(17));
            await screen.expect(frames.dock);
            screen.input(pointer(0x9000, 117, 120), pointer(0x1000, 117, 120));
            await screen.expect(frames.paper);
        } else {
            screen.input(scan(2), scan(2, 0x8000));
            await screen.expect(frames[desk.name + 'reopen']);
        }
        return;
    }
    if (diary) {
        screen.input(pointer(0x9000, 338, 408), pointer(0x1000, 338, 408));
        await screen.expect(frames.january);
        screen.input(pointer(0x9000, 338, 408), pointer(0x1000, 338, 408));
        await screen.expect(fresh ? frames.dec : frames[desk.name + 'first']);
        if (!fresh) {
            screen.input(pointer(0x9000, 338, 408), pointer(0x1000, 338, 408));
            await screen.expect(frames[desk.name + 'reopen']);
        }
        return;
    }
    screen.input(pointer(0x9000, 382, 298), pointer(0x1000, 382, 298));
    await screen.expect(frames[fresh ? 'open' : desk.reopen]);
}
async function copy(desk) {
    if (paper) {
        const text = s => [...s].map(c => unicode(c.charCodeAt(0)));
        desk.display.input(...text(desk.first), scan(28), scan(28, 0x8000), ...text(desk.text));
        await desk.display.expect(frames[desk.name + 'written']);
        desk.display.input(...ctrl(30), ...ctrl(46), unicode(88));
        await desk.display.update();
        return;
    }
    if (apps) {
        const text = s => [...s].map(c => unicode(c.charCodeAt(0)));
        desk.display.input(...text(desk.text), scan(28), scan(28, 0x8000));
        await desk.display.expect(frames[desk.name + 'written']);
        const y = tall ? 185 : 195;
        desk.display.input(pointer(0x9000, 117, y), pointer(0x1000, 117, y));
        await desk.display.expect(frames[desk.name + 'calc']);
        desk.display.input(...text(desk.math), ...ctrl(46));
        await desk.display.expect(frames[desk.name + 'copy']);
        return;
    }
    if (diary) {
        desk.display.input(...[...desk.text].map(c => unicode(c.charCodeAt(0))),
            ...ctrl(31), ...ctrl(30), ...ctrl(46));
        await desk.display.expect(frames[desk.name + 'copy']);
        return;
    }
    // Preserve different text in each guest clipboard, then overwrite both
    // edits. Wait for output on both screens before requesting the pastes.
    desk.display.input(...ctrl(30), ...[...desk.text].map(c => unicode(c.charCodeAt(0))),
        ...ctrl(30), ...ctrl(46), unicode(88));
    await desk.display.update();
}
async function paste(desk) {
    if (apps) {
        desk.display.input(pointer(0x9000, 117, 120), pointer(0x1000, 117, 120));
        await desk.display.expect(frames[desk.name + 'focus']);
    }
    const last = desk.name === 'east' ? '東の最終行' : '西の最終行';
    const extra = tall ? [pointer(0x9000, 690, 610), pointer(0x1000, 690, 610),
        ...[...last].map(c => unicode(c.charCodeAt(0)))] : [];
    desk.display.input(...(apps ? [] : diary ? next : ctrl(30)), ...ctrl(47), ...extra, ...ctrl(31));
    await desk.display.expect(frames[desk.saved]);
    await disconnect(desk);
}
async function disconnect(desk) {
    const gone = once(desk.stream, 'close');
    desk.stream.end();
    desk.stream.resume();
    await gone;
}
async function probe(desk, i) {
    desk.display.input(scan(63), scan(63, 0x8000));
    await desk.display.expect(frames[desk.service + 'first']);
    if (i) {
        desk.display.input(scan(28), scan(28, 0x8000));
        await desk.display.expect(frames[desk.saved]);
    }
}
async function device(desk) {
    const screen = desk.display;
    if (inventory && fresh) {
        screen.input(scan(5), scan(5, 0x8000));
        await screen.expect(frames.digit);
        const second = desk.value - 40 + 1;
        screen.input(scan(second), scan(second, 0x8000));
        await screen.expect(frames['draft' + desk.value]);
        screen.input(scan(60), scan(60, 0x8000));
    } else if (inventory) {
        screen.input(pointer(0x9000, 776, 274), pointer(0x1000, 776, 274));
    } else if (fresh) {
        for (let n = 18; n <= desk.value; ++n) {
            screen.input(scan(77, 0x100), scan(77, 0x8100));
            await screen.expect(frames['changed' + n]);
        }
        screen.input(scan(60), scan(60, 0x8000));
    } else {
        screen.input(scan(61), scan(61, 0x8000));
    }
    await screen.expect(frames[desk.saved]);
}
async function restore(desk) {
    if (inventory) {
        if (fresh) {
            desk.display.input(scan(77, 0x100), scan(77, 0x8100));
            await desk.display.expect(frames['plus' + desk.value]);
        }
        desk.display.input(scan(63), scan(63, 0x8000));
        await desk.display.expect(frames['loaded' + desk.value]);
        return;
    }
    desk.display.input(scan(75, 0x100), scan(75, 0x8100));
    await desk.display.expect(frames['lower' + desk.value]);
    desk.display.input(scan(61), scan(61, 0x8000));
    await desk.display.expect(frames['restored' + desk.value]);
}
async function transfer(desk, resume) {
    const screen = desk.display;
    const press = async (x, state) => {
        screen.input(pointer(0x9000, x, 152), pointer(0x1000, x, 152));
        await screen.expect(frames[state]);
    };
    if (!resume) await press(258, 'small');
    if ((!resume && desk.name === 'east') || (resume && desk.name === 'west')) {
        await press(619, 'ipv6');
        await press(930, 'large');
        if (!resume) await press(352, 'middle');
    } else if (resume) {
        await press(566, 'ipv4');
        await press(752, 'return');
    }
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
    const interactive = traffic || hardware || panel;
    if (interactive) {
        await Promise.all(pair.map(traffic ? d => transfer(d, false) : hardware ? device : probe));
        await Promise.all(pair.map(disconnect));
    } else {
        await Promise.all(pair.map(openDocument));
        if (fresh) {
            await Promise.all(pair.map(copy));
            await Promise.all(pair.map(paste));
        }
    }
    if (interactive || fresh) {
        await delay(120);
        await Promise.all(pair.map((d, i) => access(d, i, true)));
    }
    if (traffic) await Promise.all(pair.map(d => transfer(d, true)));
    if (hardware) await Promise.all(pair.map(restore));
    if (panel) {
        await Promise.all(pair.map(async d => {
            d.display.input(scan(60), scan(60, 0x8000));
            await d.display.expect(frames[d.service + 'details']);
        }));
    }
    if (tall) {
        const {calendar} = require('./appdesk.cjs');
        await Promise.all(pair.map(d => calendar(d.display,
            pointer(0x9000, 117, 267), pointer(0x1000, 117, 267))));
    }
    await Promise.all(pair.map(finish));
    const outcome = traffic ? 'verified independent UDP counters before and after reconnect' :
        hardware ? 'verified saved device values after reconnect' : panel ? 'verified independent replies after reconnect' :
        fresh ? 'saved independent documents, reauthenticated' : 'reopened both documents';
    console.log('RDP ' + (bar ? process.argv[4] + ' ' : '') + 'pair ' + outcome +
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
