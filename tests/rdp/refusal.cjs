// Send a non-TLS negotiation and keep our write side open after EOF.
// A rejected peer must neither retain the seat nor evict the next client.
'use strict';
const fs = require('node:fs');
const assert = require('node:assert/strict');
const {once} = require('node:events');
const net = require('node:net');
const {Connection} = require('../../rdp/connection.cjs');
const {hello, packet} = require('./client.cjs');

async function run() {
    const dir = fs.mkdtempSync('build/tmp/refusal.');
    const path = dir + '/rdp';
    fs.chmodSync(dir, 0o700);
    let active = null, freed = 0;
    const peers = [];
    const server = net.createServer({pauseOnConnect: true}, raw => {
        if (active) return raw.destroy();
        const c = new Connection(raw, {
            closed() {
                assert.equal(active, c);
                ++freed;
                active = null;
            },
            open() { assert.fail('non-TLS negotiation reached the seat'); },
            log() {}
        });
        active = c;
    });
    try {
        server.listen(path);
        await once(server, 'listening');
        for (let i = 0; i < 12; ++i) {
            const peer = net.connect({path, allowHalfOpen: true});
            peers.push(peer);
            await once(peer, 'connect');
            peer.write(hello(0));
            const reply = await packet(peer);
            assert.equal(reply[7], 3);
            assert.equal(reply.readUInt32LE(11), 1);
            const ended = once(peer, 'end');
            peer.resume();
            await ended;
            assert.equal(peer.writableEnded, false);
            assert.equal(freed, i + 1, 'a rejected RDP session retained the connection slot');
        }
        assert.equal(active, null);
        console.log('RDP TLS-required refusals released all 12 half-open peers');
    } finally {
        for (const peer of peers) peer.destroy();
        active?.close();
        server.close();
        await once(server, 'close');
        fs.rmdirSync(dir);
    }
}
run().catch(e => { console.error(e); process.exitCode = 1; });
