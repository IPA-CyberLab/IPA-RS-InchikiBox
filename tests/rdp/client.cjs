// Independent, deliberately small MS-RDPBCGR test peer. It decodes server
// packets into the same P6 frame format as the unmodified seat viewer.
'use strict';
const assert = require('node:assert/strict');
const net = require('node:net');
const tls = require('node:tls');
const {once} = require('node:events');
const crypto = require('node:crypto');

const u8 = (...values) => Buffer.from(values);
const sequence = (...values) => Buffer.concat(values);
const zeros = n => Buffer.alloc(n);
const le = (...values) => u8(...values.flatMap(n => [n, n >> 8]));
const dwords = (...values) => le(...values.flatMap(n => [n, n >>> 16]));
const big = n => u8(n >> 8, n);
const variable = n => n < 128 ? u8(n) : big(0x8000 + n);
const ber = (tag, data) => sequence(tag <= 255 ? u8(tag) : big(tag),
    data.length < 128 ? u8(data.length) : sequence(u8(130), big(data.length)), data);
const tpkt = data => sequence(u8(3, 0), big(data.length + 4), data);
const mcs = body => tpkt(sequence(u8(2, 240, 128), body));
function hello(mask = 11, flags = 0) {
    const cookie = Buffer.from('Cookie: mstshash=Tester\r\n');
    const body = sequence(u8(224), zeros(5), cookie, u8(1, flags), le(8), dwords(mask));
    return tpkt(sequence(u8(body.length), body));
}
function initial(depth, proto = 1, rows = 384, width = 1024) {
    const settings = zeros(216);
    le(0xc001, 216).copy(settings);
    dwords(0x80004).copy(settings, 4);
    le(width, rows, 0xca01, 0xaa03).copy(settings, 8);
    dwords(0x411, 26300).copy(settings, 16);
    dwords(7, 2, 12).copy(settings, 56);
    le(0xca01, 1).copy(settings, 132);
    le(depth === 32 ? 24 : depth, 0xf, depth === 32 ? 3 : 1).copy(settings, 140);
    dwords(proto).copy(settings, 212);
    const data = sequence(settings, le(0xc002, 12), zeros(8),
        le(0xc003, 20), dwords(1), Buffer.from('cliprdr\0'), dwords(0x80000000));
    const userData = sequence(u8(0, 8, 0, 16, 0, 1, 192, 0), Buffer.from('Duca'),
        variable(data.length), data);
    const gcc = sequence(u8(0, 5, 0, 20, 124, 0, 1), variable(userData.length), userData);
    const domain = (...values) => ber(48, sequence(...values.map(n =>
        ber(2, n <= 127 ? u8(n) : big(n)))));
    return mcs(ber(0x7f65, sequence(ber(4, u8(1)), ber(4, u8(1)), ber(1, u8(255)),
        domain(34, 2, 0, 1, 0, 1, 65535, 2), domain(1, 1, 1, 1, 0, 1, 1056, 2),
        domain(65535, 64535, 65535, 1, 0, 1, 65535, 2), ber(4, gcc))));
}
const request = (body, channel = 1003) => mcs(sequence(u8(100, 0, 0), big(channel), u8(112),
    variable(body.length), body));
const share = (kind, body) => sequence(le(6 + body.length, kind | 16, 1001), body);
function data(type, bytes) {
    return share(7, sequence(dwords(0x103ea), u8(0, 1), le(18 + bytes.length), u8(type, 0, 0, 0), bytes));
}
function clientInfo(credential = false) {
    return request(sequence(le(0x40, 0), dwords(0, 0x133 | (credential ? 8 : 0)),
        le(0, 0, credential ? 2 : 0, 0, 0), zeros(4), credential ? le(90) : zeros(0), zeros(6)));
}
function active(depth, compression, rows, extra, skipAlpha) {
    const general = sequence(le(1, 24, 1, 3, 512, 0, 0, extra), zeros(8));
    const bitmap = sequence(le(2, 28, depth, 1, 1, 1, 1024, rows, 0, 1, compression, skipAlpha ? 0x800 : 0, 1, 0));
    const caps = sequence(le(2, 0), general, bitmap);
    return request(share(3, sequence(dwords(0x103ea), le(1002, 4, caps.length),
        Buffer.from('MST\0'), caps)));
}
function event(kind, flags, value, other = 0) {
    return sequence(zeros(4), le(kind, flags, value, other));
}
const scan = (code, flags = 0) => event(4, flags, code);
const unicode = value => event(5, 0, value);
const pointer = (flags, x, y) => event(0x8001, flags, x, y);
// Emit either wire format from one list of test events. The server
// decoder is independent of this peer.
function fast(...events) {
    assert.ok(events.length >= 1 && events.length <= 255);
    const parts = events.length > 15 ? [u8(events.length)] : [];
    for (const e of events) {
        const flags = e.readUInt16LE(6), value = e.readUInt16LE(8);
        switch (e.readUInt16LE(4)) {
            case 0: parts.push(u8(0x60 | value)); break;
            case 4: parts.push(u8((flags >>> 15) | (flags & 0x300) >>> 7, value)); break;
            case 5: parts.push(u8(0x80 | (flags >>> 15)), le(value)); break;
            case 0x8001: parts.push(u8(0x20), e.subarray(6)); break;
            default: throw new Error('Unsupported test event');
        }
    }
    const body = sequence(...parts);
    const size = body.length + (body.length < 126 ? 2 : 3);
    return sequence(u8(events.length > 15 ? 0 : 4 * events.length), variable(size), body);
}
function keyboard(value) {
    return [...value].flatMap(c => {
        const code = '1234567890abcdef'.indexOf(c);
        assert.ok(code >= 0);
        const key = [2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 30, 48, 46, 32, 18, 33][code];
        return [scan(key), scan(key, 0x8000)];
    });
}
const pending = new WeakMap();
async function read(stream, n) {
    let buffer = pending.get(stream) || zeros(0);
    while (buffer.length < n) {
        const chunk = stream.read();
        if (chunk) {
            buffer = buffer.length ? sequence(buffer, chunk) : chunk;
        } else {
            if (stream.destroyed || stream.readableEnded) throw new Error('closed stream');
            await new Promise((ok, fail) => {
                const ready = () => { finish(); ok(); };
                const closed = () => { finish(); fail(new Error('closed stream')); };
                function finish() {
                    stream.off('readable', ready);
                    stream.off('close', closed);
                    stream.off('end', closed);
                }
                stream.once('readable', ready);
                stream.once('close', closed);
                stream.once('end', closed);
            });
        }
    }
    pending.set(stream, buffer.subarray(n));
    return buffer.subarray(0, n);
}
async function packet(s) {
    const h = await read(s, 4);
    assert.equal(h.readUInt16BE(), 0x300);
    return read(s, h.readUInt16BE(2) - 4);
}
async function response(s) {
    const p = await packet(s);
    assert.equal(p.readUIntBE(0, 3), 0x02f080);
    return p.subarray(3);
}
async function message(s) {
    const m = await response(s);
    assert.equal(m[0], 104);
    assert.equal(m.readUInt16BE(1), 1);
    assert.equal(m.readUInt16BE(3), 1003);
    assert.equal(m[5], 112);
    const long = m[6] & 128;
    const length = long ? m.readUInt16BE(6) & 32767 : m[6];
    const body = m.subarray(long ? 8 : 7);
    assert.equal(body.length, length);
    return body;
}
async function part(s, type) {
    const p = await message(s);
    assert.equal(p.readUInt16LE(), p.length);
    assert.equal(p.readUInt16LE(2), 0x17);
    assert.equal(p[14], type);
    assert.equal(p[15], 0);
    return p.subarray(18);
}
// Reproduce the two pre-mstsc checks in the Windows launcher. No desktop
// request or code is sent. A subsequent connection must still be usable.
async function tlsProbe(socket, cert, pin, mismatch = false) {
    const raw = net.connect(socket);
    let stream = raw;
    try {
        await once(raw, 'connect');
        raw.write(Buffer.from('030000130ee000000000000100080001000000', 'hex'));
        const reply = await read(raw, 19);
        assert.equal(reply.toString('hex'), '030000130ed000000000000200080001000000');
        assert.equal(pending.get(raw).length, 0);
        stream = tls.connect({socket: raw, ca: cert, servername: 'localhost',
            minVersion: 'TLSv1.2', rejectUnauthorized: true});
        await once(stream, 'secureConnect');
        assert.ok(stream.authorized);
        assert.equal(stream.getPeerX509Certificate().fingerprint256 === pin, !mismatch);
        const bye = once(stream, 'close');
        stream.end();
        for await (const chunk of stream) assert.fail('unexpected data before RDP settings: ' + chunk.length);
        await bye;
    } finally { stream.destroy(); }
}
async function refusalProbe(socket) {
    const raw = net.connect(socket);
    try {
        await once(raw, 'connect');
        raw.write(Buffer.from('030000130ee000000000000100080000000000', 'hex'));
        const reply = await read(raw, 19);
        assert.equal(reply.toString('hex'), '030000130ed000000000000300080001000000');
        assert.equal(pending.get(raw).length, 0);
        for await (const chunk of raw) assert.fail('unexpected data after refusal: ' + chunk.length);
    } finally { raw.destroy(); }
}
async function open(socket, cert, version = 'TLSv1.3') {
    const raw = net.connect(socket);
    await once(raw, 'connect');
    const h = hello();
    raw.write(h.subarray(0, 2));
    await new Promise(resolve => setTimeout(resolve, 2));
    raw.write(h.subarray(2));
    const reply = await packet(raw);
    assert.equal(reply[1], 0xd0);
    assert.equal(reply[7], 2);
    assert.equal(reply.readUInt32LE(11), 1);
    const client = tls.connect({socket: raw, ca: cert, servername: 'localhost',
        minVersion: version, maxVersion: version, rejectUnauthorized: true});
    await once(client, 'secureConnect');
    assert.ok(client.authorized);
    return client;
}
async function handshake(s, depth, untilInfo = false, compression = 1, rows = 384, width = 1024, extra = 0, base = 384, skipAlpha = false) {
    s.write(initial(depth, 1, rows, width));
    const reply = await response(s);
    assert.equal(reply.readUInt16BE(), 0x7f66);
    const gcc = reply.indexOf(Buffer.from('McDn')) + 5;
    assert.ok(gcc >= 5);
    assert.equal(reply.readUInt32LE(gcc + 8), 11);
    assert.equal(reply.readUInt16LE(gcc + 16), 1003);
    assert.equal(reply.readUInt16LE(gcc + 18), 0);
    assert.deepEqual(reply.subarray(-8), zeros(8));
    s.write(sequence(mcs(u8(4, 1, 0, 1, 0)), mcs(u8(40))));
    assert.deepEqual(await response(s), u8(46, 0, 0, 0));
    for (const channel of [1001, 1003]) {
        s.write(mcs(sequence(u8(56, 0, 0), big(channel))));
        assert.deepEqual(await response(s), sequence(u8(62, 0, 0, 0), big(channel), big(channel)));
    }
    if (untilInfo) return;
    s.write(clientInfo());
    const personal = await message(s);
    assert.equal(personal.readUInt32LE(8), 7);
    const demand = await message(s);
    assert.equal(demand.readUInt16LE(2), 17);
    assert.equal(demand.readUInt32LE(6), 0x103ea);
    assert.equal(demand.readUInt16LE(12) + 22, demand.length);
    assert.ok(base === 384 || base === 720);
    const height = width === 1024 && rows === base + 48 ? rows : base;
    const caps = 18 + demand.readUInt16LE(10);
    assert.equal(demand.readUInt16LE(caps), 1);
    assert.equal(demand.readUInt16LE(caps + 14), 0x401);
    const bitmap = caps + demand.readUInt16LE(caps + 2);
    assert.equal(demand.readUInt16LE(bitmap), 2);
    assert.equal(demand.readUInt16LE(bitmap + 4), depth);
    assert.equal(demand.readUInt16LE(bitmap + 12), 1024);
    assert.equal(demand.readUInt16LE(bitmap + 14), height);
    let found = 0;
    for (let i = caps; i < demand.length - 4;) {
        const length = demand.readUInt16LE(i + 2);
        assert.ok(length >= 4 && length <= demand.length - 4 - i);
        if (demand.readUInt16LE(i) === 13) {
            assert.equal(length, 88);
            assert.equal(demand.readUInt16LE(i + 4), 0x31);
            found++;
        }
        i += length;
    }
    assert.equal(found, 1);
    s.write(active(depth, compression, height, extra, skipAlpha));
    await part(s, 31);
    assert.equal((await part(s, 20)).readUInt16LE(), 4);
    s.write(request(sequence(data(31, le(1, 1002)), data(20, le(4, 0, 0, 0)),
        data(20, le(1, 0, 0, 0)), data(39, le(0, 0, 3, 50)))));
    assert.equal((await part(s, 20)).readUInt16LE(), 2);
    assert.equal((await part(s, 40)).readUInt16LE(4), 3);
}
// Test-side decoder for the two supported interleaved bitmap orders.
// Read the stream sequentially and build a fresh, tightly packed image.
function unpack(stream, pixels, unit) {
    const result = Buffer.alloc(pixels * unit);
    let src = 0, dst = 0;
    while (src < stream.length) {
        const tag = stream.readUInt8(src++);
        let copy, count;
        if (tag === 243 || tag === 244) {
            copy = tag === 244;
            count = stream.readUInt16LE(src);
            src += 2;
        } else {
            assert.ok(tag >= 96 && tag <= 159);
            copy = tag >= 128;
            count = tag % 32 || 32 + stream.readUInt8(src++);
        }
        const size = count * unit;
        assert.ok(count > 0 && dst + size <= result.length);
        const end = src + (copy ? size : unit);
        assert.ok(end <= stream.length);
        if (copy) stream.copy(result, dst, src, end);
        else result.fill(stream.subarray(src, end), dst, dst + size);
        dst += size;
        src = end;
    }
    assert.equal(dst, result.length);
    return result;
}
// Decode complete planes into a new BGRA image. No shared tables,
// row scratch space or control-byte parsing with the server.
function unplanar(stream, width, height, skipAlpha) {
    assert.equal(stream.readUInt8(0), skipAlpha ? 48 : 16);
    const result = Buffer.alloc(4 * width * height, 255);
    let at = 1;
    for (const offset of skipAlpha ? [2, 1, 0] : [3, 2, 1, 0]) {
        for (let y = 0; y < height; ++y) {
            let x = 0, value = 0;
            while (x < width) {
                const command = stream.readUInt8(at++);
                assert.notEqual(command, 0);
                let raw = command >>> 4, copies = command % 16;
                if (copies === 1 || copies === 2) {
                    copies = copies * 16 + raw;
                    raw = 0;
                }
                assert.ok(x + raw + copies <= width);
                for (let k = 0; k < raw + copies; ++k) {
                    if (k < raw) value = stream.readUInt8(at++);
                    const dst = offset + 4 * (width * y + x++);
                    const diff = value % 2 ? -(value + 1) / 2 : value / 2;
                    result[dst] = y ? result[dst - width * 4] + diff : value;
                }
            }
        }
    }
    assert.equal(at, stream.length);
    return result;
}
class Display {
    constructor(stream, depth, height = 384, fastInput = false, extra = 0, skipAlpha = false) {
        this.skipAlpha = skipAlpha;
        this.fastInput = fastInput;
        this.extra = extra;
        this.stream = stream;
        this.depth = depth;
        assert.ok([384, 432, 720, 768].includes(height));
        const guest = height < 720 ? 384 : 720;
        this.rows = height;
        this.image = sequence(Buffer.from('P6\n1024 ' + guest + '\n255\n'), zeros(1024 * height * 3));
        this.frame = this.image.subarray(0, 16 + 1024 * guest * 3);
        this.strip = this.image.subarray(this.frame.length);
        this.received = this.rawBytes = this.compressed = this.packets = 0;
    }
    input(...events) {
        if (this.fastInput) return this.stream.write(fast(...events));
        this.stream.write(request(data(28, sequence(le(events.length, 0), ...events))));
    }
    async update() {
        if (!(this.extra & 1)) return this.paint(await part(this.stream, 2));
        const h = await read(this.stream, 2);
        assert.equal(h[0], 0);
        let size = h[1];
        if (size & 128) {
            size = ((size & 127) * 256) + (await read(this.stream, 1))[0] - 3;
            assert.ok(size + 3 >= 128);
        } else size -= 2;
        assert.ok(size >= 7 && size <= 14339);
        const unit = await read(this.stream, size);
        assert.equal(unit[0], 1);
        assert.equal(unit.readUInt16LE(1), size - 3);
        return this.paint(unit.subarray(3));
    }
    paint(p) {
        assert.ok(p.length >= 4 && p.length <= 14336);
        assert.equal(p.readUInt16LE(), 1);
        const count = p.readUInt16LE(2);
        assert.ok(count > 0 && count <= 96);
        let pos = 4;
        const areas = [];
        for (let i = 0; i < count; i++) {
            assert.ok(pos + 18 <= p.length);
            const next = pos + 18 + p.readUInt16LE(pos + 16);
            assert.ok(next <= p.length);
            areas.push(this.rectangle(p.subarray(pos, next)));
            pos = next;
        }
        assert.equal(pos, p.length);
        this.received += p.length;
        this.packets++;
        return areas;
    }
    rectangle(p) {
        const [x, y, right, bottom, w, h, depth, flags, length] =
            Array.from({length: 9}, (_, i) => p.readUInt16LE(2 * i));
        assert.ok(right < 1024 && bottom < this.rows && h && w);
        assert.equal(right + 1, x + w);
        assert.equal(bottom + 1, y + h);
        assert.equal(depth, this.depth);
        const original = w * h * depth / 8;
        assert.equal(length + 18, p.length);
        const decode = data => depth === 32 ? unplanar(data, w, h, this.skipAlpha)
                                            : unpack(data, w * h, depth / 8);
        let raw;
        if (flags === 0x401) {
            assert.ok(this.extra & 0x400);
            assert.ok(length && length < original);
            raw = decode(p.subarray(18));
            this.compressed++;
        } else if (flags === 1) {
            assert.equal(this.extra & 0x400, 0);
            assert.ok(length > 8 && length < original);
            assert.equal(p.readUInt16LE(18), 0);
            assert.equal(p.readUInt16LE(20), length - 8);
            assert.equal(p.readUInt16LE(22), w);
            assert.equal(p.readUInt16LE(24), original);
            raw = decode(p.subarray(26));
            this.compressed++;
        } else {
            assert.equal(flags, 0);
            assert.equal(length, original);
            raw = p.subarray(18);
        }
        this.rawBytes += 22 + original;
        let at = 0;
        for (let j = bottom; j >= y; j--) {
            let i = 16 + 3 * (1024 * j + x);
            for (let k = 0; k < w; k++) {
                if (depth === 24 || depth === 32) {
                    if (depth === 32) assert.equal(raw[at + 3], 255);
                    this.image[i++] = raw[at + 2];
                    this.image[i++] = raw[at + 1];
                    this.image[i++] = raw[at];
                    at += depth / 8;
                } else {
                    const color = raw.readUInt16LE(at);
                    this.image[i++] = (color >> 8) & 248;
                    this.image[i++] = (color >> 3) & 252;
                    this.image[i++] = (color << 3) & 248;
                    at += 2;
                }
            }
        }
        return {x, y, w, h};
    }
    async full() {
        let y = 0;
        while (y < this.rows) {
            for (const area of await this.update()) {
                const h = this.depth === 32 ? 3 : 4;
                assert.deepEqual(area, {x: 0, y, w: 1024, h});
                y += h;
            }
        }
        assert.equal(y, this.rows);
    }
    async expectStrip(active) {
        assert.ok(this.rows === 432 || this.rows === 768);
        const hash = () => crypto.createHash('sha256').update(this.strip).digest('hex');
        if (!active) {
            assert.equal(hash(), '0b3da784611701604258cf487b955861baf56074776f22505bc83f6640dcecae');
            return;
        }
        const expected = '43443583d3c92a39f458a3e7a210783ddd690ea21ded893ef00a41fa0131b1af';
        for (let i = 0; i < 12 && hash() !== expected; i++) await this.update();
        assert.equal(hash(), expected);
    }
    async expect(digest) {
        for (let n = 0; n < 800; n++) {
            await this.update();
            if (crypto.createHash('sha256').update(this.frame).digest('hex') === digest) return;
        }
        throw new Error('expected fixture screen did not arrive');
    }
}
module.exports = {open, tlsProbe, refusalProbe, hello, handshake, initial, packet, request, clientInfo, data, scan, pointer,
    keyboard, unicode, unpack, unplanar, event, fast, Display};
