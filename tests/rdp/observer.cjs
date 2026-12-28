// Client interoperability experiment on a disposable, licensed Windows runner.
// Test only the transport and first GCC settings packet. Never send an attach
// confirmation, request credentials, start a desktop or act on a dialog.
'use strict';
const fs = require('node:fs');
const tls = require('node:tls');
const net = require('node:net');
const {once} = require('node:events');
const {spawn} = require('node:child_process');
const {Connection} = require('../../rdp/connection.cjs');
const {check, readPackets, connectInitial, Cursor, dataHeader} = require('../../rdp/wire.cjs');
const {issue} = require('../../rdp/certificate.cjs');

async function run(self) {
    const {key, cert} = issue();
    const context = tls.createSecureContext({key, cert, minVersion: 'TLSv1.2', maxVersion: 'TLSv1.3'});
    let status = 'none', security = 'none', depth = 0;
    class Observer extends Connection {
        upgrade(payload) {
            super.upgrade(payload);
            if (this.where === 'TLS') status = 'x224';
        }
        encrypted(stream) {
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
        status = 'tcp';
        attempt = new Observer(socket, {context, log: msg => console.log('transport ' + msg), closed: finish});
    });
    const local = 'build/tmp/rdp-compare-' + process.pid;
    if (self) server.listen({path: local});
    else server.listen({host: '127.0.0.1', port: 0, exclusive: true});
    await once(server, 'listening');
    const timer = setTimeout(finish, self ? 8000 : 15000);
    try {
        if (self) {
            const {open, initial} = require('./client.cjs');
            const stream = await open(local, cert);
            stream.write(initial(24));
            stream.resume();
        } else {
            port = server.address().port;
            child = spawn(process.argv[3], ['/public', '/w:1024', '/h:384', '/v:127.0.0.1:' + port],
                {stdio: 'ignore', timeout: 20000});
            child.once('error', () => { status = 'spawn-error'; finish(); });
            child.once('exit', finish);
        }
        await complete;
    } finally {
        clearTimeout(timer);
        if (child?.pid && child.exitCode === null) child.kill();
        attempt?.close();
        server.close();
    }
    console.log((self ? 'self' : 'mstsc') + ' transport=' + status + ' security=' + security +
        ' depth=' + depth + ' desktop=untested');
    check(status !== 'spawn-error', 'could not launch mstsc');
    if (self) check(status === 'gcc' && depth === 24 && !fs.existsSync(local), 'transport check');
}
const self = process.argv[2] === '--self';
check((self && process.platform === 'linux' && process.argv.length === 3) ||
    (process.argv[2] === '--windows' && process.platform === 'win32' && process.argv.length === 4 &&
        process.env.GITHUB_ACTIONS === 'true' && process.env.GITHUB_EVENT_NAME === 'push'),
    'requires an isolated Windows comparison job');
process.exitCode = 1;
run(self).then(() => { process.exitCode = 0; }).catch(error => { console.error(error.message); process.exitCode = 1; });
