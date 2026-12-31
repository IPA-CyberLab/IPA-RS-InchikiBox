// Client interoperability experiment on a disposable, licensed Windows runner.
// Test only the transport and first GCC settings packet. Never send an attach
// confirmation, request credentials, start a desktop or act on a dialog.
'use strict';
const fs = require('node:fs');
const {createHash, X509Certificate} = require('node:crypto');
const tls = require('node:tls');
const net = require('node:net');
const {once} = require('node:events');
const {spawn} = require('node:child_process');
const {Connection} = require('../../rdp/connection.cjs');
const {check, readPackets, connectInitial, Cursor, dataHeader} = require('../../rdp/wire.cjs');
const {issue, issueLoopbackControl} = require('../../rdp/certificate.cjs');

// Use the operator's CRLF settings verbatim except for an ephemeral local
// port assigned to this observer. No client can reach another machine.
function settings(port, tall) {
    check(port > 0 && port < 65536 && Number.isInteger(port), 'local port');
    const source = fs.readFileSync('deploy/InchikiBox.rdp', 'utf8').replace(/\r?\n/g, '\r\n');
    const digest = createHash('sha256').update(source).digest('hex');
    check(digest === 'e8ef2b243ac383d7e348cf4f9dc42cf91de76cc4dd098d217d429890eca22a60', 'client settings');
    const selected = tall ? source.replace('desktopheight:i:432', 'desktopheight:i:768') : source;
    if (tall) check(createHash('sha256').update(selected).digest('hex') ===
        '45e552c219851b3c3eac415183af0c711c862d05dcde63f2a4b0cb46fcaad61c', 'tall client settings');
    return selected.replace('127.0.0.1:13389', '127.0.0.1:' + port);
}

function assertOrder(marks) {
    const phases = ['tcp', 'x224', 'tls', 'gcc', 'closed'];
    check(marks.length === phases.length, 'incomplete stage timing');
    let last = 0;
    for (const [i, mark] of marks.entries()) {
        const [phase, time] = mark.split('=');
        check(phase === phases[i] && /^[0-9]+$/.test(time) && Number(time) >= last, 'stage timing');
        last = Number(time);
    }
}

// A child-process or stdin error can precede the first TCP event.
// Neither event has a socket sequence number. Keep only short codes.
function probeError(error) {
    return typeof error?.code === 'string' && /^[A-Z0-9_]{1,48}$/.test(error.code) ?
        error.code : 'unknown';
}
function probeExit(child) {
    if (Number.isInteger(child.exitCode)) return String(child.exitCode);
    return typeof child.signalCode === 'string' && /^SIG[A-Z0-9]{1,12}$/.test(child.signalCode) ?
        child.signalCode : 'unavailable';
}

// Never include COM strings, localized errors or unexpected child output.
const controlLimit = 256;
function controlResult(raw) {
    if (raw.length > controlLimit || !raw.endsWith('\n')) return 'unavailable=output';
    const line = raw.slice(0, -1).replace(/\r$/, '');
    const fields = /^connecting=[01] connected=[01] reason=-?\d{1,10} extended=-?\d{1,10} fatal=-?\d{1,10} prior=-?\d{1,10} state=0,[012],[012] warning=(?:none|-?\d{1,10}) logon=(?:none|-?\d{1,10}) displayed=[01] dismissed=[01]$/;
    const failure = /^unavailable=(guard|compile|control|events|settings|verify|connect|observe|result) hresult=-?\d{1,10}$/;
    if (!/[\r\n]/.test(line) && (fields.test(line) || failure.test(line))) return line;
    return 'unavailable=output';
}

// Compare each observer's exact public leaf. These four checks are
// separate from the client's own connection and certificate decisions.
const comparisons = [];
async function compareLeaves(self) {
    check(comparisons.map(item => item.label).join() ===
        'public/TLSv1.3,public/TLSv1.2,public768/TLSv1.3,ipcn/TLSv1.3', 'comparison order');
    const encoded = comparisons.map(({leaf}, i) => {
        const other = comparisons[(i + 1) % comparisons.length].leaf;
        check(!leaf.ca && leaf.checkIP('127.0.0.1') && leaf.checkHost('localhost') &&
            !leaf.checkHost('unrelated.invalid') && leaf.verify(leaf.publicKey) &&
            !leaf.verify(other.publicKey) && leaf.keyUsage.join() === '1.3.6.1.5.5.7.3.1',
            'unexpected comparison leaf');
        const line = leaf.raw.toString('base64');
        check(line.length <= 4096 && /^[A-Za-z0-9+/]+={0,2}$/.test(line), 'certificate length');
        return line;
    });
    if (self) {
        console.log('RDP loopback names and four distinct public leaves checked');
        return;
    }
    const child = spawn(process.argv[4], ['-NoLogo', '-NoProfile', '-NonInteractive', '-File',
        'tests/rdp-chain.ps1'], {stdio: ['pipe', 'inherit', 'inherit'], timeout: 30000});
    const exit = once(child, 'close');
    child.stdin.on('error', () => {});
    child.stdin.end(encoded.join('\n') + '\n');
    const [code] = await exit;
    check(code === 0, 'Windows certificate comparison failed');
}

async function run(self, mode, maxVersion) {
    const tall = mode === 'file768' || mode === 'public768';
    const literal = mode === 'ipcn';
    const {key, cert} = literal ? issueLoopbackControl() : issue();
    const leaf = new X509Certificate(cert);
    check(leaf.subject === (literal ? 'CN=127.0.0.1' : 'CN=localhost') &&
        leaf.checkIP('127.0.0.1') && leaf.checkHost('localhost') && !leaf.ca,
        'unexpected comparison identity');
    if (['public', 'public768', 'ipcn'].includes(mode))
        comparisons.push({label: mode + '/' + maxVersion, leaf});
    const context = tls.createSecureContext({key, cert, minVersion: 'TLSv1.2', maxVersion});
    let requested = 0;
    let status = 'none', security = 'none', depth = 0, failure = 'none', timeLimit = false;
    let clock, interval, closed = false, stoppedByTest = false;
    let launch = 'pending', input = 'pending';
    const marks = [];
    const elapsed = () => Math.round(performance.now() - clock);
    function mark(phase) {
        if (phase === 'closed') closed = true;
        else status = phase;
        marks.push(phase + '=' + elapsed());
    }
    const note = (sequence, e) => {
        if (sequence !== accepted || closed) return;
        if (typeof e.code === 'string' && /^[A-Z0-9_]{1,80}$/.test(e.code)) failure = e.code;
    };
    class Observer extends Connection {
        upgrade(payload) {
            super.upgrade(payload);
            if (this.where === 'TLS') mark('x224');
        }
        encrypted(stream, protocols) {
            requested = protocols;
            stream.prependListener('error', note.bind(null, accepted));
            security = stream.getProtocol();
            mark('tls');
            readPackets(stream, packet => {
                const data = new Cursor(packet);
                data.match(dataHeader);
                const settings = connectInitial(data);
                depth = settings.depth;
                if (self || mode === 'schannel')
                    check(settings.columns === 1024 && settings.rows === (tall ? 768 : 432), 'synthetic client size');
                mark('gcc');
                this.close();
                return false;
            }, error => this.fail(error.message), {once: true});
        }
    }
    // Some clients may close the TLS probe and try again. Observe up to
    // three sequential connections for the same disposable client. The
    // absolute trial deadline, leaf, socket and GCC stopping point stay fixed.
    const reconnect = self ? mode === 'retry' : mode !== 'schannel' && mode !== 'activex';
    let finish, attempt, child, port, idle, afterClose;
    let done = false, quiet = false, accepted = 0, busy = 0;
    const prior = [];
    const complete = new Promise(resolve => {
        finish = () => { done = true; resolve(); };
    });
    const server = net.createServer({pauseOnConnect: true}, socket => {
        if (done || attempt || accepted >= 3) {
            busy++;
            return socket.destroy();
        }
        clearTimeout(idle);
        if (accepted) {
            prior.push({status, security, failure, requested, marks: marks.splice(0)});
            closed = false;
            requested = depth = 0;
            security = failure = 'none';
        }
        accepted++;
        socket.prependListener('error', note.bind(null, accepted));
        mark('tcp');
        attempt = new Observer(socket, {
            context, log: msg => console.log('transport ' + msg),
            closed() {
                mark('closed');
                attempt = null;
                if (done || !reconnect || status === 'gcc' || accepted === 3) return finish();
                if (self) return afterClose();
                idle = setTimeout(() => { quiet = true; finish(); }, 2500);
            }
        });
    });
    const local = 'build/tmp/rdp-compare-' + process.pid;
    if (self) server.listen({path: local});
    else server.listen({host: '127.0.0.1', port: 0, exclusive: true});
    await once(server, 'listening');
    clock = performance.now();
    const timer = setTimeout(() => { timeLimit = true; finish(); }, self ? 8000 : 15000);
    let file, control = Buffer.alloc(0);
    try {
        if (self) {
            const {open, initial} = require('./client.cjs');
            const checkFile = settings(49152, tall);
            check(checkFile.startsWith('full address:s:127.0.0.1:49152\r\n') && !checkFile.includes('13389'),
                'settings override');
            if (mode === 'retry') {
                for (let i = 0; i < 2; ++i) {
                    const reset = new Promise(resolve => { afterClose = resolve; });
                    const probe = await open(local, cert, maxVersion);
                    if (!i) {
                        const extra = net.connect(local);
                        extra.resume();
                        await once(extra, 'close');
                    }
                    probe.end();
                    probe.resume();
                    await Promise.race([reset, complete]);
                    check(!done && closed && status === 'tls', 'retry preflight');
                }
            }
            const stream = await open(local, cert, maxVersion);
            stream.write(initial(24, 1, tall ? 768 : 432));
            stream.resume();
        } else {
            port = server.address().port;
            let args = ['/public', '/w:1024', tall ? '/h:768' : '/h:432', '/v:127.0.0.1:' + port];
            if (mode === 'file' || mode === 'file768') {
                const path = local + '.rdp';
                fs.writeFileSync(path, settings(port, tall), {flag: 'wx'});
                file = fs.realpathSync(path);
                args = [file, '/public'];
            }
            if (mode === 'activex') {
                const probe = ['-NoLogo', '-NoProfile', '-STA', '-NonInteractive',
                    '-File', 'tests/rdp-activex.ps1', '-Port', String(port)];
                child = spawn(process.argv[5], probe, {stdio: ['ignore', 'pipe', 'ignore'], timeout: 18000});
                child.stdout.on('data', chunk => {
                    if (control.length <= controlLimit) {
                        const remaining = controlLimit + 1 - control.length;
                        control = Buffer.concat([control, chunk.subarray(0, remaining)]);
                    }
                });
            } else if (mode === 'schannel') {
                const {initial} = require('./client.cjs');
                const probe = ['-NoProfile', '-NonInteractive', '-File', 'tests/rdp-schannel.ps1',
                    '-Port', String(port), '-Protocol', maxVersion === 'TLSv1.3' ? 'Tls13' : 'Tls12'];
                child = spawn(process.argv[4], probe, {stdio: ['pipe', 'inherit', 'inherit'], timeout: 18000});
                child.once('spawn', () => { launch = 'started'; });
                child.once('error', error => { launch = probeError(error); });
                child.stdin.once('finish', () => { if (input === 'pending') input = 'sent'; });
                child.stdin.on('error', error => { input = probeError(error); });
                child.stdin.end(new X509Certificate(cert).raw.toString('base64') + '\n' +
                    initial(24, 1, 432).toString('base64') + '\n');
            } else {
                child = spawn(process.argv[3], args, {stdio: 'ignore', timeout: 20000});
                // The parent samples window state only for our comparison
                // process. Do not read text, drive or dismiss any dialogs.
                const sample = () => {
                    if (child.pid && child.exitCode === null && child.signalCode === null)
                        console.log('mstsc sample mode=' + mode + ' max=' + maxVersion + ' process=' +
                            child.pid + ' phase=' + (closed ? 'closed' : status) + ' ms=' + elapsed());
                };
                child.once('spawn', sample);
                interval = setInterval(sample, 400);
            }
            child.once('error', () => { status = 'spawn-error'; finish(); });
            child.once('close', finish);
        }
        await complete;
    } finally {
        done = true;
        clearTimeout(timer);
        clearTimeout(idle);
        if (child?.pid && child.exitCode === null && child.signalCode === null) {
            const ended = once(child, 'close');
            // A reset can precede the client's error event. Give the
            // disposable client a bounded opportunity to finish logging.
            // No UI is driven and no certificate error is acknowledged.
            if (!timeLimit && !quiet && status !== 'spawn-error') {
                let grace;
                await Promise.race([ended, new Promise(resolve => { grace = setTimeout(resolve, 2500); })]);
                clearTimeout(grace);
            }
            if (child.exitCode === null && child.signalCode === null) {
                stoppedByTest = true;
                child.kill();
            }
            await ended;
        }
        clearInterval(interval);
        if (file) fs.unlinkSync(file);
        attempt?.close();
        server.close();
    }
    if (mode === 'activex') {
        console.log('ActiveX strict ' + controlResult(control.toString('utf8')));
    } else if (mode !== 'schannel' && child?.pid) {
        const result = stoppedByTest ? 'stopped' :
            Number.isInteger(child.exitCode) ? String(child.exitCode) : 'unavailable';
        console.log('mstsc completion mode=' + mode + ' max=' + maxVersion + ' exit=' + result);
        console.log('mstsc comparison mode=' + mode + ' max=' + maxVersion + ' process=' + child.pid);
    }
    const label = self ? 'self' : mode === 'activex' ? 'ActiveX' : mode === 'schannel' ? 'Schannel' : 'mstsc';
    if (reconnect) {
        console.log(label + ' connections mode=' + mode + ' max=' + maxVersion +
            ' accepted=' + accepted + ' rejected=' + busy);
        for (const [i, previous] of prior.entries()) {
            console.log(label + ' prior mode=' + mode + ' max=' + maxVersion + ' number=' + (i + 1) +
                ' transport=' + previous.status + ' security=' + previous.security +
                ' error=' + previous.failure + ' requested=' + previous.requested + ' ' +
                previous.marks.join(' '));
        }
        if (self) check(accepted === 3 && busy === 1 && prior.length === 2 &&
            prior.every(p => p.status === 'tls' && p.security === maxVersion && p.requested === 11 &&
                p.marks.map(s => s.split('=')[0]).join() === 'tcp,x224,tls,closed'),
            'retry accounting');
    }
    console.log(label + ' elapsed_ms mode=' + mode + ' max=' + maxVersion + ' ' + marks.join(' ') +
        ' total=' + elapsed() + ' stoppedByTest=' + stoppedByTest);
    if (self) assertOrder(marks);
    console.log(label + ' transport=' + status + ' security=' + security +
        ' depth=' + depth + ' desktop=untested mode=' + mode + ' max=' + maxVersion +
        ' error=' + failure + ' timeout=' + timeLimit + ' requested=' + requested);
    if (mode === 'schannel') {
        console.log('Schannel process max=' + maxVersion + ' launch=' + launch +
            ' stdin=' + input + ' exit=' + probeExit(child) + ' accepted=' + accepted);
        return status === 'gcc' && depth === 24 && child.exitCode === 0 &&
            launch === 'started' && input === 'sent';
    }
    check(status !== 'spawn-error', 'could not launch mstsc');
    if (self) check(status === 'gcc' && depth === 24 && !fs.existsSync(local), 'transport check');
}
const self = process.argv[2] === '--self';
check((self && process.platform === 'linux' && process.argv.length === 3) ||
    (process.argv[2] === '--windows' && process.platform === 'win32' && process.argv.length === 6 &&
        process.env.GITHUB_ACTIONS === 'true' && process.env.GITHUB_EVENT_NAME === 'push'),
    'requires an isolated Windows comparison job');
process.exitCode = 1;
(async () => {
    check(probeError({code: 'EPIPE'}) === 'EPIPE' && probeError({code: 'ERR_X extra'}) === 'unknown' &&
        probeError({code: 'E'.repeat(49)}) === 'unknown' && probeExit({exitCode: 1}) === '1' &&
        probeExit({signalCode: 'SIGTERM'}) === 'SIGTERM' &&
        probeExit({signalCode: 'SIGTERM extra'}) === 'unavailable', 'process diagnostics');
    const example = 'connecting=1 connected=0 reason=50331656 extended=0 fatal=-1' +
        ' prior=1 state=0,2,0 warning=none logon=-1 displayed=1 dismissed=0';
    const skipped = 'unavailable=settings hresult=-2147467259';
    check(controlResult(example + '\r\n') === example && controlResult(skipped + '\n') === skipped,
        'control diagnostic');
    for (const bad of ['', example, example + ' user\n', example + '\n\n', example + '\n' + skipped + '\n',
        'unavailable=arbitrary hresult=-1\n', 'x'.repeat(controlLimit + 1) + '\n',
        example.replace('0,2,0', '0,3,0') + '\n', example.replace('none', 'address') + '\n',
        example.replace('logon=-1', 'logon=-12345678901') + '\n', example.replace('prior=1', 'prior=\r1') + '\n'])
        check(controlResult(bad) === 'unavailable=output', 'control filter');
    await run(self, 'public', 'TLSv1.3');
    await run(self, 'public', 'TLSv1.2');
    await run(self, 'public768', 'TLSv1.3');
    await run(self, 'ipcn', 'TLSv1.3');
    await compareLeaves(self);
    if (self) {
        await run(true, 'retry', 'TLSv1.3');
        await run(true, 'retry', 'TLSv1.2');
    }
    if (!self) {
        await run(false, 'file', 'TLSv1.3');
        await run(false, 'file768', 'TLSv1.3');
        if (fs.existsSync(process.argv[5])) await run(false, 'activex', 'TLSv1.3');
        else console.log('ActiveX comparison unavailable');
        const v13 = await run(false, 'schannel', 'TLSv1.3');
        const v12 = await run(false, 'schannel', 'TLSv1.2');
        check(v13 && v12, 'Windows transport comparison failed');
    }
})().then(() => { process.exitCode = 0; }).catch(error => { console.error(error.message); process.exitCode = 1; });
