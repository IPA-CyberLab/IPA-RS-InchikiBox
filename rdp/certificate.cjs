// RFC 5280 sections 4.1 and 4.2. One short-lived, self-signed TLS leaf for the
// loopback end of the SSH tunnel. No caller-controlled names, issuer or key.
// Node's OpenSSL provider owns all key generation, signing and verification.
'use strict';
const crypto = require('node:crypto');
const fs = require('node:fs');
const {check, bytes, cat, be} = require('./wire.cjs');

function der(tag, ...fields) {
    const data = cat(...fields), n = data.length;
    return cat(bytes(tag), n < 128 ? bytes(n) : n < 256 ? bytes(129, n) : cat(bytes(130), be(n)), data);
}
const seq = (...fields) => der(48, ...fields);
const oid = (...fields) => der(6, bytes(...fields));
function time(ms) {
    const value = new Date(ms).toISOString();
    check(value.startsWith('20') && value < '2050', 'certificate time outside UTCTime range');
    return der(23, Buffer.from(value.slice(2, 19).replace(/[-T:]/g, '') + 'Z', 'ascii'));
}
function extension(number, critical, value) {
    return seq(oid(85, 29, number), critical ? bytes(1, 1, 255) : Buffer.alloc(0), der(4, value));
}
function makeLeaf(ipSubject) {
    const {publicKey, privateKey} = crypto.generateKeyPairSync('rsa', {modulusLength: 2048});
    const algorithm = seq(oid(42, 134, 72, 134, 247, 13, 1, 1, 11), der(5)); // RFC 8017
    const localhost = Buffer.from('localhost', 'ascii');
    const commonName = ipSubject ? Buffer.from('127.0.0.1', 'ascii') : localhost;
    const name = seq(der(49, seq(oid(85, 4, 3), der(12, commonName))));
    const usage = extension(15, true, der(3, bytes(7, 128))); // digitalSignature
    const server = extension(37, false, seq(oid(43, 6, 1, 5, 5, 7, 3, 1)));
    const san = extension(17, false, seq(der(130, localhost), der(135, bytes(127, 0, 0, 1))));
    const serial = crypto.randomBytes(16);
    serial[0] = (serial[0] & 63) | 64;
    const now = Date.now();
    const tbs = seq(der(160, der(2, bytes(2))), der(2, serial), algorithm, name,
        seq(time(now - 60000), time(now + 3 * 86400000)), name, publicKey.export({type: 'spki', format: 'der'}),
        der(163, seq(extension(19, true, seq()), usage, server, san)));
    const signature = crypto.sign('sha256', tbs, privateKey);
    const leaf = new crypto.X509Certificate(seq(tbs, algorithm, der(3, bytes(0), signature)));
    check(!leaf.ca && leaf.verify(publicKey) && leaf.checkPrivateKey(privateKey) &&
        leaf.checkIP('127.0.0.1') && leaf.checkHost('localhost') &&
        leaf.keyUsage.join() === '1.3.6.1.5.5.7.3.1' &&
        leaf.validFromDate <= now && leaf.validToDate > now, 'invalid local certificate');
    return {key: privateKey.export({type: 'pkcs8', format: 'pem'}), cert: leaf.toString()};
}
function issue() { return makeLeaf(false); }
// Fixed loopback-only control for tests/rdp/observer.cjs. No production
// option, user-controlled subject or change to the SAN and key usage.
function issueLoopbackControl() { return makeLeaf(true); }
if (require.main === module) {
    check(process.argv.length === 3, 'expected a new private certificate directory');
    const {key, cert} = issue();
    const options = {flag: 'wx', mode: 0o600};
    fs.writeFileSync(process.argv[2] + '/station.key', key, options);
    fs.writeFileSync(process.argv[2] + '/station.crt', cert, options);
}
module.exports = {issue, issueLoopbackControl};
