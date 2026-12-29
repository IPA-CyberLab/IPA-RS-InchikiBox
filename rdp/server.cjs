// A Linux host tool, separate from both the PE runtime and its OCI image.
// Bind a private Unix socket only. The remote operator owns the SSH tunnel.
'use strict';
const fs = require('node:fs');
const net = require('node:net');
const tls = require('node:tls');
const path = require('node:path');
const {randomBytes, X509Certificate} = require('node:crypto');
const {check} = require('./wire.cjs');
const {Connection, seat} = require('./connection.cjs');
const {height} = require('./protocol.cjs');
const endpoint = height === 720 ? 'display720' : 'display';

function enter(name) {
    const before = fs.lstatSync(name);
    const {O_NOFOLLOW, O_RDONLY, O_DIRECTORY} = fs.constants;
    const fd = fs.openSync(name, O_NOFOLLOW | O_RDONLY | O_DIRECTORY);
    try {
        const actual = fs.fstatSync(fd);
        check(before.isDirectory() && actual.ino === before.ino && actual.dev === before.dev &&
            actual.uid === process.geteuid() && (actual.mode & 0o7777) === 0o700,
            'need an owned private directory (0700)');
        process.chdir('/proc/self/fd/' + fd);
        return fd;
    } catch (error) {
        fs.closeSync(fd);
        throw error;
    }
}
function material(name) {
    const fd = fs.openSync(name, fs.constants.O_RDONLY | fs.constants.O_NOFOLLOW | fs.constants.O_NONBLOCK);
    try {
        const info = fs.fstatSync(fd);
        check(info.isFile() && info.uid === process.geteuid() && info.size > 0 && info.size <= 16384 &&
            info.nlink === 1 && (info.mode & 0o077) === 0, 'insecure TLS file');
        const data = Buffer.alloc(info.size);
        let used = 0;
        while (used < data.length) {
            const n = fs.readSync(fd, data, used, data.length - used);
            check(n > 0, 'truncated TLS file');
            used += n;
        }
        const after = fs.fstatSync(fd);
        check(info.size === after.size && info.ctimeMs === after.ctimeMs &&
            info.mode === after.mode && after.nlink === 1, 'TLS file changed');
        return data;
    } finally {
        fs.closeSync(fd);
    }
}
function serve(directory, mode) {
    const managed = mode === 'managed' || mode === 'managed720';
    const dynamic = mode !== 'serve';
    process.umask(0o077);
    const executable = path.resolve('build/seat');
    const font = fs.readFileSync('fonts/IB16.ibf');
    loginCheck(font);
    const identity = path.resolve('build/rdp-identity');
    const base = enter(directory);
    const source = fs.lstatSync(endpoint);
    check(source.isSocket() && source.uid === process.geteuid(), 'missing private display');
    check(!fs.existsSync('rdp'), 'existing RDP socket');
    let cert, key, leaf, context;
    try {
        if (managed) {
            fs.closeSync(enter(identity));
            cert = material('station.crt');
            key = material('station.key');
            leaf = require('./certificate.cjs').checkManaged(cert, key);
        } else if (dynamic) {
            // Store only the public leaf. The private key never reaches disk.
            ({cert, key} = require('./certificate.cjs').issue());
            key = Buffer.from(key);
        } else {
            fs.closeSync(enter('transport'));
            cert = material('station.crt');
            key = material('station.key');
        }
        leaf ??= new X509Certificate(cert);
        check(leaf.validFromDate <= new Date() && leaf.validToDate > new Date(), 'certificate date');
        context = tls.createSecureContext({cert, key, minVersion: 'TLSv1.2',
            maxVersion: 'TLSv1.3', honorCipherOrder: true});
    } catch (error) {
        if (managed) throw new Error('managed TLS identity unavailable or invalid');
        throw error;
    } finally {
        if (Buffer.isBuffer(key)) key.fill(0);
    }
    process.chdir('/proc/self/fd/' + base);
    fs.closeSync(base);
    if (dynamic) {
        fs.writeFileSync('rdp.crt', leaf.toString(), {flag: 'wx', mode: 0o600});
        process.on('exit', () => {
            try { fs.unlinkSync('rdp.crt'); } catch { process.exitCode = 1; }
        });
    }
    const secret = Buffer.from(randomBytes(16).toString('hex'), 'ascii');
    let current = null, attempts = 3, stopping = false;
    const log = msg => process.stderr.write('RDP ' + msg + '\n');
    const listener = net.createServer({pauseOnConnect: true}, socket => {
        if (current || stopping) return socket.destroy();
        current = new Connection(socket, {
            context, secret, font, log,
            open(frame, end, retained) {
                const display = fs.lstatSync(endpoint);
                check(display.dev === source.dev && display.ino === source.ino &&
                    display.uid === source.uid && display.isSocket(), 'display changed');
                attempts = 3;
                return seat(executable, frame, end, retained);
            },
            retry() { return --attempts > 0; },
            closed() {
                current = null;
                if (!attempts) shutdown(1);
            }
        });
    });
    function shutdown(status = 0) {
        if (stopping) return;
        stopping = true;
        process.exitCode = status;
        secret.fill(0);
        current?.close();
        listener.close();
        process.stdin.pause();
    }
    listener.on('error', () => { log('cannot listen on private socket'); shutdown(1); });
    listener.listen({path: 'rdp', backlog: 2}, () => {
        fs.chmodSync('rdp', 0o600);
        process.stdout.write('TLS SHA-256 ' + leaf.fingerprint256 + '\n');
        process.stdout.write('RDP ' + path.join(process.cwd(), 'rdp') + '\n');
        process.stdout.write('CODE ' + secret.toString('ascii') + '\n');
        log('Enter で接続口を閉じます。接続コードは共有しないでください。');
        process.stdin.on('data', () => shutdown());
        process.stdin.on('end', () => shutdown());
    });
    for (const event of ['SIGINT', 'SIGTERM', 'SIGHUP']) process.on(event, () => shutdown());
    process.stdout.on('error', () => shutdown(1));
}
function loginCheck(font) {
    const {Login, strip} = require('./screen.cjs');
    const screen = new Login(font);
    screen.render(0);
    screen.render(0, true);
    strip(font, true);
}
try {
    check(process.argv.length === 4 && ['serve', 'ephemeral', 'ephemeral720', 'managed', 'managed720'].includes(process.argv[3]),
        'usage: tools/rdp serve|ephemeral DIR');
    serve(process.argv[2], process.argv[3]);
} catch (error) {
    process.stderr.write('RDP startup: ' + error.message + '\n');
    process.exitCode = 1;
}
