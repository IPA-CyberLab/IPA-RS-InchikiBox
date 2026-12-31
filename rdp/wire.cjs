// MIT. TPKT, X.224, T.125 and GCC envelope for one TLS-only RDP station.
// MS-RDPBCGR 2.2.1. Keep untrusted strings and cookies out of diagnostics.
'use strict';
const check = (ok, reason) => { if (!ok) throw new Error(reason); };
const bytes = (...xs) => Buffer.from(xs);
const cat = (...pieces) => Buffer.concat(pieces);
function words(...values) {
    const data = Buffer.alloc(2 * values.length);
    values.forEach((v, i) => data.writeUInt16LE(v, i * 2));
    return data;
}
function longs(...values) {
    const data = Buffer.alloc(4 * values.length);
    values.forEach((v, i) => data.writeUInt32LE(v, i * 4));
    return data;
}
function be(v) {
    const data = Buffer.alloc(2);
    data.writeUInt16BE(v);
    return data;
}
class Cursor {
    constructor(data) { this.data = data; this.offset = 0; }
    get left() { return this.data.length - this.offset; }
    take(n) {
        check(Number.isSafeInteger(n) && n >= 0 && n <= this.left, 'invalid field length');
        const i = this.offset;
        this.offset += n;
        return this.data.subarray(i, this.offset);
    }
    u8() { return this.take(1)[0]; }
    u16() { return this.take(2).readUInt16LE(); }
    u32() { return this.take(4).readUInt32LE(); }
    be() { return this.take(2).readUInt16BE(); }
    match(b) { check(this.take(b.length).equals(b), 'protocol identifier'); }
    end() { check(!this.left, 'unexpected trailing data'); }
    per() {
        const n = this.u8();
        return (n & 128) ? ((n & 127) << 8) | this.u8() : n;
    }
    ber(type) {
        check((type > 255 ? this.be() : this.u8()) === type, 'unexpected ASN.1 type');
        let n = this.u8();
        if (n >= 128) {
            check(n === 129 || n === 130, 'indefinite or oversized ASN.1');
            n = n === 129 ? this.u8() : this.be();
        }
        return this.take(n);
    }
}
// Read one bounded packet without pulling the next header (it may be the
// TLS ClientHello). Fast-path input is allowed only on the encrypted stream.
// Even a three-byte Synchronize PDU may arrive one byte at a time.
function readPackets(stream, onPacket, onError, {once = false, fastInput = false} = {}) {
    let header = null, size = 0, events = -1;
    function consume() {
        try {
            for (;;) {
                if (!header) {
                    header = stream.read(2);
                    if (!header) break;
                    check(header.length === 2, 'incomplete packet header');
                    if (header[0] === 3) {
                        check(header[1] === 0, 'expected TPKT');
                        events = -1;
                    } else {
                        // No Standard RDP Security signatures or encryption inside TLS.
                        check(fastInput && !(header[0] & 0xc3), 'unexpected fast-path header');
                        events = header[0] >> 2;
                    }
                }
                if (!size) {
                    if (events === -1) {
                        const length = stream.read(2);
                        if (!length) break;
                        check(length.length === 2, 'incomplete TPKT size');
                        size = length.readUInt16BE() - 4;
                        check(size >= 3 && size <= 32768, 'TPKT size');
                    } else {
                        if (header[1] & 128) {
                            const low = stream.read(1);
                            if (!low) break;
                            size = ((header[1] & 127) << 8 | low[0]) - 3;
                        } else size = header[1] - 2;
                        // One-byte synchronization through seven-byte pointer events.
                        const maximum = events ? events * 7 : 1 + 255 * 7;
                        check(size >= (events || 2) && size <= maximum,
                            'fast-path size');
                    }
                }
                const payload = stream.read(size);
                if (!payload) break;
                check(payload.length === size, 'incomplete packet');
                size = 0;
                header = null;
                if (once) stream.removeListener('readable', consume);
                if (onPacket(payload, events) === false || once) {
                    stream.removeListener('readable', consume);
                    return;
                }
            }
        } catch (error) {
            stream.removeListener('readable', consume);
            onError(error);
        }
    }
    stream.on('readable', consume);
}
function tpkt(body) { return cat(bytes(3, 0), be(4 + body.length), body); }
const dataHeader = bytes(2, 0xf0, 0x80);
function transport(body) { return tpkt(cat(dataHeader, body)); }
function negotiation(payload) {
    const cr = new Cursor(payload);
    check(cr.u8() === payload.length - 1 && cr.u8() === 0xe0 && cr.be() === 0, 'X.224 request');
    const ref = cr.be();
    check(cr.u8() === 0, 'X.224 class');
    if (cr.left && payload[cr.offset] !== 1) {
        const end = payload.indexOf('\r\n', cr.offset, 'ascii');
        check(end >= cr.offset && end - cr.offset <= 224, 'routing cookie');
        cr.take(end + 2 - cr.offset);
    }
    // Refuse Standard RDP Security, restricted admin and redirected auth.
    const failure = type => tpkt(cat(bytes(14, 0xd0), be(ref), be(0), bytes(0, 3, 0), words(8), longs(type)));
    if (!cr.left) return {reply: failure(1)};
    check(cr.u8() === 1, 'negotiation request');
    const flags = cr.u8();
    check(cr.u16() === 8, 'negotiation size');
    const protocols = cr.u32();
    if (flags & 8) {
        check(cr.u8() === 6 && cr.u8() === 0 && cr.u16() === 36, 'correlation info');
        cr.take(32);
    }
    cr.end();
    if (!(protocols & 1)) return {reply: failure(1)};
    if (flags & ~8) return {reply: failure(4)};
    const reply = tpkt(cat(bytes(14, 0xd0), be(ref), be(0), bytes(0, 2, 0), words(8), longs(1)));
    return {protocols, reply};
}
const per = size => {
    check(size <= 0x7fff, 'PER size');
    return size < 128 ? bytes(size) : be(0x8000 + size);
};
function ber(type, data) {
    const n = data.length;
    return cat(type > 255 ? be(type) : bytes(type),
        n < 128 ? bytes(n) : n < 256 ? bytes(129, n) : cat(bytes(130), be(n)), data);
}
const conference = bytes(0, 5, 0, 20, 124, 0, 1); // T.124 object identifier
function connectInitial(cursor) {
    const request = new Cursor(cursor.ber(0x7f65));
    cursor.end();
    for (const type of [4, 4, 1]) check(request.ber(type).length === 1, 'domain selector');
    for (let j = 0; j < 3; j++) {
        const parameters = new Cursor(request.ber(0x30));
        for (let i = 0; i < 8; i++) {
            const integer = parameters.ber(2);
            check(integer.length > 0 && integer.length <= 4, 'MCS domain parameter');
        }
        parameters.end();
    }
    const gcc = new Cursor(request.ber(4));
    request.end();
    gcc.match(conference);
    check(gcc.per() === gcc.left, 'conference size');
    gcc.match(bytes(0, 8, 0, 16, 0, 1, 0xc0, 0));
    gcc.match(Buffer.from('Duca', 'ascii'));
    check(gcc.per() === gcc.left, 'client user data size');
    const seen = new Set();
    let layout, depth, columns, rows;
    while (gcc.left) {
        const kind = gcc.u16(), n = gcc.u16();
        check(n >= 4 && !seen.has(kind) && seen.size < 32, 'duplicate or invalid client data');
        seen.add(kind);
        const body = gcc.take(n - 4);
        if (kind === 0xc001) {
            check(n >= 216 && body.readUInt32LE(208) === 1, 'client did not confirm TLS');
            check((body.readUInt32LE(0) >>> 16) === 8, 'client RDP version');
            columns = body.readUInt16LE(4);
            rows = body.readUInt16LE(6);
            layout = body.readUInt32LE(12);
            const modes = body.readUInt16LE(138);
            const high = body.readUInt16LE(136);
            const early = body.readUInt16LE(140);
            // TS_UD_CS_CORE uses a 24-bit fallback plus a separate request.
            // Merely advertising the 32-bit mask does not request that mode.
            if (high === 24 && (early & 2) && (modes & 8)) depth = 32;
            else if (high === 24 && (modes & 1)) depth = 24;
            else if ((modes & 2) || high === 16) depth = 16;
            check(depth, '16, 24 or 32 bit client required');
        } else if (kind === 0xc002) {
            check(n === 12, 'security settings');
        } else if (kind === 0xc003) {
            const channels = new Cursor(body);
            const count = channels.u32();
            check(count <= 31 && count * 12 === channels.left, 'channel definitions');
            // No static channels are allocated. Never interpret names or open
            // a device, drive, printer or clipboard requested by a client.
        }
    }
    check(seen.has(0xc001) && seen.has(0xc002), 'required client settings');
    return {layout, depth, columns, rows};
}
const user = 1001, server = 1002, io = 1003;
function connectResponse(protocols) {
    const core = cat(words(0x0c01, 12), longs(0x00080004, protocols));
    const network = words(0x0c03, 8, io, 0);
    const security = cat(words(0x0c02, 12), longs(0, 0)); // transport is already TLS
    const settings = cat(core, network, security);
    const result = cat(bytes(0x14), be(server - 1001), bytes(1, 1, 0, 1, 0xc0, 0),
        Buffer.from('McDn', 'ascii'), per(settings.length), settings);
    const gcc = cat(conference, per(result.length), result);
    const params = [34, 3, 0, 1, 0, 1, 65528, 2].map(n =>
        ber(2, n < 128 ? bytes(n) : cat(bytes(0), be(n))));
    return transport(ber(0x7f66, cat(ber(10, bytes(0)), ber(2, bytes(0)),
        ber(0x30, cat(...params)), ber(4, gcc))));
}
function indication(data) {
    return transport(cat(bytes(0x68), be(server - 1001), be(io), bytes(0x70), per(data.length), data));
}
function request(packet) {
    check(packet.u8() === 0x64 && packet.be() === user - 1001 && packet.be() === io,
        'unexpected channel or sender');
    const format = packet.u8();
    check((format & 0x3f) === 0x30, 'segmented MCS request');
    const data = packet.take(packet.per());
    packet.end();
    return data;
}
module.exports = {check, bytes, cat, words, longs, be, Cursor, readPackets, dataHeader, transport,
    negotiation, connectInitial, connectResponse, indication, request, user, server, io};
