// Test-only PKI. Generate a root, an intermediate and the identity in
// this process. The CA keys never leave memory or enter a trust store.
'use strict';
const crypto = require('node:crypto');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const {spawnSync} = require('node:child_process');
const {issue, checkManaged, encoding} = require('../../rdp/certificate.cjs');
const {der, seq, oid, extension, time} = encoding;
const keypair = () => crypto.generateKeyPairSync('ec', {namedCurve: 'prime256v1'});
const pkcs8 = pair => Buffer.from(pair.privateKey.export({format: 'pem', type: 'pkcs8'}));
const name = text => seq(der(49, seq(oid(85, 4, 3), der(12, Buffer.from(text)))));
const algorithm = seq(oid(42, 134, 72, 206, 61, 4, 3, 2));
function identity(label, pair, parent, options = {}) {
    const ca = !options.server;
    const extensions = [extension(19, true, ca ? seq(der(1, Buffer.of(255))) : seq()),
        extension(15, true, der(3, ca ? Buffer.of(2, 4) : Buffer.of(7, 128)))];
    if (!ca) {
        extensions.push(extension(37, false, seq(oid(43, 6, 1, 5, 5, 7, 3, options.eku || 1))));
        extensions.push(extension(17, false, seq(der(130, Buffer.from('localhost')),
            der(135, Buffer.of(127, 0, 0, options.ip || 1)))));
    }
    const subject = name(label);
    const serial = crypto.randomBytes(16);
    serial[0] = 64;
    const now = Date.now() + (options.offset || 0);
    const payload = seq(der(160, der(2, Buffer.of(2))), der(2, serial), algorithm,
        parent ? parent.subject : subject, seq(time(now - 300000), time(now + 86400000)), subject,
        pair.publicKey.export({type: 'spki', format: 'der'}), der(163, seq(...extensions)));
    const signature = crypto.sign('sha256', payload, parent ? parent.pair.privateKey : pair.privateKey);
    const cert = new crypto.X509Certificate(seq(payload, algorithm, der(3, Buffer.of(0), signature)));
    return {subject, pair, pem: cert.toString(), cert};
}
const root = identity('IB test root', keypair());
const issuer = identity('IB test intermediate', keypair(), root);
const wrong = identity('IB test intermediate', keypair(), root);
const pair = keypair();
const leaf = options => identity('localhost', pair, issuer, {server: true, ...options});
const good = leaf();
const chain = Buffer.from(good.pem + issuer.pem);
const key = pkcs8(pair);
const check = (text, material = key) => checkManaged(Buffer.from(text), material);
assert.equal(check(chain).fingerprint256, good.cert.fingerprint256);
assert.equal(check(good.pem).fingerprint256, good.cert.fingerprint256);
assert.equal(check(chain.toString().replace(/\n/g, '\r\n')).fingerprint256, good.cert.fingerprint256);
assert.ok(good.cert.checkIssued(issuer.cert) && good.cert.verify(issuer.pair.publicKey));
assert.ok(issuer.cert.checkIssued(root.cert) && issuer.cert.verify(root.pair.publicKey));
const self = issue();
assert.throws(() => check(self.cert, Buffer.from(self.key)));
assert.throws(() => check(chain, Buffer.concat([key, Buffer.from('trailing')])));
for (const text of [issuer.pem, root.pem, good.pem + root.pem, good.pem + wrong.pem,
    good.pem + issuer.pem + root.pem, good.pem + issuer.pem.repeat(2), good.pem + 'extra',
    good.pem + good.pem, key, leaf({ip: 2}).pem, leaf({eku: 2}).pem,
    leaf({offset: -172800000}).pem, leaf({offset: 172800000}).pem]) {
    assert.throws(() => check(text));
}
assert.throws(() => check(chain, pkcs8(keypair())));
assert.throws(() => check(chain, Buffer.concat([key, key])));
assert.throws(() => check(chain, Buffer.from('invalid')));
console.log('RDP managed identity checked IP, usage, period, private key and intermediate chain');
const kind = process.argv[2];
assert.ok(['--self', '--kit', '--source'].includes(kind));
if (kind !== '--self') {
    const directory = 'build/rdp-identity';
    const launcher = kind === '--kit' ? 'tools/rdp-start' : 'tools/rdp-notes';
    const crt = directory + '/station.crt', privatePath = directory + '/station.key';
    const write = (file, bytes) => fs.writeFileSync(file, bytes, {flag: 'wx', mode: 0o600});
    fs.mkdirSync(directory, {mode: 0o700});
    try {
        write(crt, chain);
        write(privatePath, key);
        write(directory + '/test-root.crt', root.pem);
        for (const profile of ['desk', 'desk720']) {
            const trial = spawnSync(process.execPath, ['--no-addons', '--no-global-search-paths',
                path.resolve(__dirname, 'launch.cjs'), kind, profile, '--managed'],
            {stdio: 'inherit', timeout: 105000});
            assert.equal(trial.status, 0, 'managed session failed');
        }
        // Reuse the same failed volume for all file checks. None of them
        // should publish a fingerprint, socket path or connection code.
        fs.chmodSync(privatePath, 0o644);
        const saved = new Set(fs.readdirSync('build'));
        let volume = '';
        function refuse() {
            const args = volume ? ['managed', 'resume', volume] : ['managed', 'new', 'desk'];
            // The guest launcher rejects a socket on standard error.
            // Node's default capture would create a socketpair there.
            const log = directory + '/failure';
            const fd = fs.openSync(log, 'wx+', 0o600);
            let child;
            try {
                child = spawnSync(launcher, args, {stdio: ['ignore', 'pipe', fd],
                    timeout: 25000, encoding: 'ascii'});
                assert.ok(child.status > 0 && fs.readFileSync(log, 'ascii')
                    .includes('managed TLS identity unavailable or invalid'));
            } finally {
                fs.closeSync(fd);
                fs.unlinkSync(log);
            }
            const prefix = 'RESUME ' + launcher + ' managed resume ';
            assert.ok(child.stdout.startsWith(prefix));
            const chosen = child.stdout.slice(prefix.length);
            assert.ok(/^build\/desk\.[A-Za-z0-9]{8}\n$/.test(chosen));
            if (!volume) {
                assert.ok(!saved.has(chosen.trim().slice(6)));
                volume = chosen.trim();
            }
            assert.equal(chosen.trim(), volume);
        }
        try {
            refuse();
            fs.chmodSync(privatePath, 0o600);
            fs.linkSync(privatePath, directory + '/extra');
            refuse();
            fs.unlinkSync(directory + '/extra');
            fs.renameSync(privatePath, directory + '/extra');
            fs.symlinkSync('extra', privatePath);
            refuse();
            fs.unlinkSync(privatePath);
            refuse();
            write(privatePath, pkcs8(keypair()));
            refuse();
            fs.unlinkSync(privatePath);
            fs.renameSync(directory + '/extra', privatePath);
            assert.equal(fs.statSync(privatePath).nlink, 1);
            fs.unlinkSync(crt);
            write(crt, good.pem + wrong.pem);
            refuse();
        } finally {
            if (volume) fs.rmSync(volume, {recursive: true});
        }
        console.log('RDP managed TLS rejected permissive, aliased, missing, mismatched keys and wrong issuer');
    } finally {
        fs.rmSync(directory, {recursive: true});
    }
}
key.fill(0);
