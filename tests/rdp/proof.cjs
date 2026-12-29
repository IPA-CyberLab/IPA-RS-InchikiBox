// Compare the operator's optional TLS probe with a fresh self-signed leaf.
// No GCC, credential prompt or desktop is available on this endpoint.
'use strict';
const {once} = require('node:events');
const {spawn} = require('node:child_process');
const {X509Certificate} = require('node:crypto');
const net = require('node:net');
const tls = require('node:tls');
const assert = require('node:assert/strict');
const {issue} = require('../../rdp/certificate.cjs');
const {Connection} = require('../../rdp/connection.cjs');

const {tlsProbe} = require('./client.cjs');
async function windows(port, opener, shell, pin, mismatch, managed) {
    const args = ['-NoLogo', '-NoProfile', '-NonInteractive', '-File', 'tests/rdp-proof.ps1',
        '-Opener', opener, '-TestPort', String(port)];
    if (managed) args.push('-Managed');
    if (mismatch) args.push('-Mismatch');
    const child = spawn(shell, args, {stdio: ['pipe', 'inherit', 'inherit'], timeout: 15000});
    const exit = once(child, 'close');
    child.stdin.on('error', () => {});
    child.stdin.end(pin + '\n');
    const [code] = await exit;
    assert.equal(code, 0);
}

async function proof(opener, shell, mismatch, managed = false) {
    const {key, cert} = issue();
    const pin = new X509Certificate(mismatch ? issue().cert : cert).fingerprint256;
    const context = tls.createSecureContext({key, cert, minVersion: 'TLSv1.2', maxVersion: 'TLSv1.3'});
    const localPath = 'build/tmp/proof-' + process.pid;
    let active, finish, application = false, protocol = 0, attempts = 0;
    const closed = new Promise(resolve => { finish = resolve; });
    class Observer extends Connection {
        encrypted(stream, protocols) {
            protocol = protocols;
            stream.on('data', () => { application = true; this.close(); });
            stream.resume();
        }
    }
    const server = net.createServer({pauseOnConnect: true}, socket => {
        if (++attempts !== 1) return socket.destroy();
        active = new Observer(socket, {context, log() {}, closed: finish});
    });
    if (shell) server.listen({host: '127.0.0.1', port: 0, exclusive: true});
    else server.listen({path: localPath});
    await once(server, 'listening');
    let limit;
    try {
        if (shell) await windows(server.address().port, opener, shell, pin, mismatch, managed);
        else await tlsProbe(localPath, cert, pin, mismatch);
        await Promise.race([closed, new Promise((_, reject) => {
            limit = setTimeout(() => reject(new Error('probe did not disconnect')), 5000);
        })]);
        assert.equal(attempts, 1);
        assert.equal(application, false);
        if (!mismatch && !managed) assert.equal(protocol, 1);
    } finally {
        clearTimeout(limit);
        active?.close();
        const done = once(server, 'close');
        server.close();
        await done;
    }
}

async function main() {
    const [mode, opener, shell] = process.argv.slice(2);
    assert.ok((mode === '--self' && process.argv.length === 3 && process.platform === 'linux') ||
        (mode === '--windows' && process.argv.length === 5 && process.platform === 'win32' &&
            process.env.GITHUB_ACTIONS === 'true' && process.env.GITHUB_EVENT_NAME === 'push' &&
            process.env.RUNNER_ENVIRONMENT === 'github-hosted'));
    await proof(opener, shell, false);
    await proof(opener, shell, true);
    if (shell) await proof(opener, shell, false, true);
    console.log('RDP pinned transport tested with matching and different leaves, no client data');
}
process.exitCode = 1;
main().then(() => { process.exitCode = 0; }).catch(error => { console.error(error.message); });
