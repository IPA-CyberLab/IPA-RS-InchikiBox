// RFC 5280 sections 4.1 and 4.2. Issue a short-lived loopback leaf or
// inspect a managed identity. Only the test issuer uses the encoding
// helpers directly. Node provides all key generation and signatures.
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
// For a private PKI the operator supplies only an end-entity key and
// its public certificate chain in leaf-first order, excluding the root.
// This checks key ownership, purpose, IP and chain layout. The Windows
// client independently requires a trusted path and the SSH fingerprint.
function checkManaged(cert, key) {
    const text = cert.toString('latin1').replace(/\r\n/g, '\n').trimEnd();
    const blocks = text.split(/(?<=-----END CERTIFICATE-----)\n(?=-----BEGIN CERTIFICATE-----)/);
    check(blocks.length <= 5, 'chain length');
    const chain = blocks.map(block => {
        check(/^-----BEGIN CERTIFICATE-----\n[A-Za-z0-9+/=\n]+\n-----END CERTIFICATE-----$/.test(block),
            'expected only public certificates');
        const x = new crypto.X509Certificate(block);
        check(x.toString().trimEnd() === block &&
            x.validFromDate <= new Date() && x.validToDate > new Date() &&
            x.issuer !== x.subject && !x.verify(x.publicKey), 'invalid certificate');
        return x;
    });
    const leaf = chain[0];
    const alg = leaf.publicKey.asymmetricKeyType, params = leaf.publicKey.asymmetricKeyDetails;
    check(!leaf.ca && leaf.checkIP('127.0.0.1') && leaf.keyUsage?.includes('1.3.6.1.5.5.7.3.1') &&
        ((alg === 'rsa' && params.modulusLength >= 2048 && params.publicExponent === 65537n) ||
            (alg === 'ec' && ['prime256v1', 'secp384r1'].includes(params.namedCurve))), 'server identity');
    const ids = new Set([leaf.fingerprint256]);
    for (let i = 1; i < chain.length; i++) {
        const child = chain[i - 1], issuer = chain[i];
        check(issuer.ca && !ids.has(issuer.fingerprint256) && child.checkIssued(issuer) &&
            child.verify(issuer.publicKey), 'invalid intermediate');
        ids.add(issuer.fingerprint256);
    }
    let end = key.length;
    if (key[end - 1] === 10) end--;
    if (key[end - 1] === 13) end--;
    check(key.subarray(end - 25, end).equals(Buffer.from('-----END PRIVATE KEY-----')) &&
        key.subarray(0, 27).equals(Buffer.from('-----BEGIN PRIVATE KEY-----')) &&
        key.lastIndexOf('-----BEGIN ') === 0, 'expected one PKCS#8 key');
    const privateKey = crypto.createPrivateKey({key, format: 'pem'});
    check(leaf.checkPrivateKey(privateKey), 'key mismatch');
    return leaf;
}
if (require.main === module) {
    check(process.argv.length === 3, 'expected a new private certificate directory');
    const {key, cert} = issue();
    const options = {flag: 'wx', mode: 0o600};
    fs.writeFileSync(process.argv[2] + '/station.key', key, options);
    fs.writeFileSync(process.argv[2] + '/station.crt', cert, options);
}
module.exports = {issue, issueLoopbackControl, checkManaged,
    encoding: {der, seq, oid, extension, time}};
