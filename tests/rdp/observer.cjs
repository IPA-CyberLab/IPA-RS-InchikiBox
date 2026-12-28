// Client interoperability experiment on a disposable, licensed Windows runner.
// Test only the transport and first GCC settings packet. Never send an attach
// confirmation, request credentials, start a desktop or act on a dialog.
'use strict';
const fs = require('node:fs');
const {createHash} = require('node:crypto');
const tls = require('node:tls');
const net = require('node:net');
const {once} = require('node:events');
const {spawn} = require('node:child_process');
const {Connection} = require('../../rdp/connection.cjs');
const {check, readPackets, connectInitial, Cursor, dataHeader} = require('../../rdp/wire.cjs');
const {issue} = require('../../rdp/certificate.cjs');

// Use the operator's CRLF settings verbatim except for an ephemeral local
// port assigned to this observer. No client can reach another machine.
function settings(port) {
    check(port > 0 && port < 65536 && Number.isInteger(port), 'local port');
    const source = fs.readFileSync('deploy/InchikiBox.rdp', 'utf8').replace(/\r?\n/g, '\r\n');
    const digest = createHash('sha256').update(source).digest('hex');
    check(digest === 'df41381ce124cf07be7acd8c1013a44041036242aac6e42fd80882c2d08cb6bb', 'client settings');
    return source.replace('127.0.0.1:13389', '127.0.0.1:' + port);
}

async function run(self, mode, maxVersion) {
    const {key, cert} = issue();
    const context = tls.createSecureContext({key, cert, minVersion: 'TLSv1.2', maxVersion});
    let status = 'none', security = 'none', depth = 0, failure = 'none', timeLimit = false;
    const note = e => {
        if (typeof e.code === 'string' && /^[A-Z0-9_]{1,80}$/.test(e.code)) failure = e.code;
    };
    class Observer extends Connection {
        upgrade(payload) {
            super.upgrade(payload);
            if (this.where === 'TLS') status = 'x224';
        }
        encrypted(stream) {
            stream.prependListener('error', note);
            security = stream.getProtocol();
            status = 'tls';
            readPackets(stream, packet => {
                const data = new Cursor(packet);
                data.match(dataHeader);
                depth = connectInitial(data).depth;
                status = 'gcc';
                this.close();
                return false;
            }, error => this.fail(error.message), true);
        }
    }
    let finish, attempt, child, port;
    const complete = new Promise(resolve => { finish = resolve; });
    const server = net.createServer({pauseOnConnect: true}, socket => {
        if (attempt) return socket.destroy();
        socket.prependListener('error', note);
        status = 'tcp';
        attempt = new Observer(socket, {context, log: msg => console.log('transport ' + msg), closed: finish});
    });
    const local = 'build/tmp/rdp-compare-' + process.pid;
    if (self) server.listen({path: local});
    else server.listen({host: '127.0.0.1', port: 0, exclusive: true});
    await once(server, 'listening');
    const timer = setTimeout(() => { timeLimit = true; finish(); }, self ? 8000 : 15000);
    let file;
    try {
        if (self) {
            const {open, initial} = require('./client.cjs');
            const checkFile = settings(49152);
            check(checkFile.startsWith('full address:s:127.0.0.1:49152\r\n') && !checkFile.includes('13389'),
                'settings override');
            const stream = await open(local, cert, maxVersion);
            stream.write(initial(24));
            stream.resume();
        } else {
            port = server.address().port;
            let args = ['/public', '/w:1024', '/h:384', '/v:127.0.0.1:' + port];
            if (mode === 'file') {
                const path = local + '.rdp';
                fs.writeFileSync(path, settings(port), {flag: 'wx'});
                file = fs.realpathSync(path);
                args = [file, '/public'];
            }
            child = spawn(process.argv[3], args,
                {stdio: 'ignore', timeout: 20000});
            child.once('error', () => { status = 'spawn-error'; finish(); });
            child.once('exit', finish);
        }
        await complete;
    } finally {
        clearTimeout(timer);
        if (child?.pid && child.exitCode === null && child.signalCode === null) {
            const ended = once(child, 'close');
            // A reset can precede the client's error event. Give the
            // disposable client a bounded opportunity to finish logging.
            // No UI is driven and no certificate error is acknowledged.
            if (!timeLimit && status !== 'spawn-error') {
                let grace;
                await Promise.race([ended, new Promise(resolve => { grace = setTimeout(resolve, 2500); })]);
                clearTimeout(grace);
            }
            if (child.exitCode === null && child.signalCode === null) child.kill();
            await ended;
        }
        if (file) fs.unlinkSync(file);
        attempt?.close();
        server.close();
    }
    if (child?.pid) console.log('mstsc comparison mode=' + mode + ' max=' + maxVersion + ' process=' + child.pid);
    console.log((self ? 'self' : 'mstsc') + ' transport=' + status + ' security=' + security +
        ' depth=' + depth + ' desktop=untested mode=' + mode + ' max=' + maxVersion +
        ' error=' + failure + ' timeout=' + timeLimit);
    check(status !== 'spawn-error', 'could not launch mstsc');
    if (self) check(status === 'gcc' && depth === 24 && !fs.existsSync(local), 'transport check');
}
const self = process.argv[2] === '--self';
check((self && process.platform === 'linux' && process.argv.length === 3) ||
    (process.argv[2] === '--windows' && process.platform === 'win32' && process.argv.length === 4 &&
        process.env.GITHUB_ACTIONS === 'true' && process.env.GITHUB_EVENT_NAME === 'push'),
    'requires an isolated Windows comparison job');
process.exitCode = 1;
(async () => {
    await run(self, 'public', 'TLSv1.3');
    await run(self, 'public', 'TLSv1.2');
    if (!self) await run(false, 'file', 'TLSv1.3');
})().then(() => { process.exitCode = 0; }).catch(error => { console.error(error.message); process.exitCode = 1; });
