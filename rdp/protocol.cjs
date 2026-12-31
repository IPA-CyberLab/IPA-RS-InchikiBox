// MS-RDPBCGR 2.2.1, 2.2.7 and 2.2.8. A private, single-user terminal.
// No CredSSP, Standard RDP Security, file redirection or virtual channels.
'use strict';
const {check, bytes, cat, words, longs, be, Cursor, dataHeader, transport, connectInitial,
    connectResponse, indication, request, user, server, io} = require('./wire.cjs');
// Fixed by the validated local launch mode before accepting any connection.
// Desktop size from GCC selects only whether to show the control strip.
const width = 1024, height = ['ephemeral720', 'managed720'].includes(process.argv[3]) ? 720 : 384;
const stripHeight = 48, loginOffset = (height - 384) / 2, share = 0x10000 + server;
function control(type, payload) {
    return indication(cat(words(payload.length + 6, type | 16, server), payload));
}
function shareData(type, payload) {
    return control(7, cat(longs(share), bytes(0, 2), words(18 + payload.length),
        bytes(type, 0, 0, 0), payload));
}
function capability(type, payload) {
    return cat(words(type, payload.length + 4), payload);
}
// TS_GENERAL_CAPABILITYSET.extraFlags, negotiated independently.
const fastOutput = 0x0001, compactBitmap = 0x0400;
function demandActive(depth, strip) {
    const order = Buffer.alloc(84);
    order.writeUInt16LE(1, 20);
    order.writeUInt16LE(20, 22);
    order.writeUInt16LE(1, 26);
    order.writeUInt16LE(0x22, 30); // negotiate no drawing orders, send bitmaps
    const input = Buffer.alloc(84);
    input.writeUInt16LE(0x31); // scancodes, Unicode, INPUT_FLAG_FASTPATH_INPUT2
    const caps = [
        capability(1, cat(words(4, 7, 0x200, 0, 0, fastOutput | compactBitmap, 0, 0, 0), bytes(1, 1))),
        capability(2, words(depth, 1, 1, 1, width, height + (strip ? stripHeight : 0), 0, 1, 1, 0, 1, 0)),
        capability(3, order),
        capability(8, words(1, 20, 20)),
        capability(13, input),
        capability(20, longs(0)),
        capability(9, words(server, 0)),
        capability(10, words(6, 0)),
        capability(14, words(1, 0))
    ];
    const combined = cat(words(caps.length, 0), ...caps);
    const name = Buffer.from('RDP\0', 'ascii');
    return control(1, cat(longs(share), words(name.length, combined.length), name,
        combined, longs(0)));
}
// MS-RDPELE 2.2.2.8. This independent personal terminal does not issue
// licenses, query any licensing service, or accept a Windows license.
function personalTerminal() {
    return indication(cat(words(0x80, 0), bytes(0xff, 3), words(16), longs(7, 2), words(4, 0)));
}
function info(data) {
    const c = new Cursor(data);
    check(c.u16() === 0x40 && c.u16() === 0, 'expected TLS client info');
    c.u32(); // code page
    const flags = c.u32();
    const lengths = [c.u16(), c.u16(), c.u16(), c.u16(), c.u16()];
    check((flags & 16) && !(flags & 8) && lengths[2] === 0, 'Windows logon is not supported');
    check(!lengths[3] && !lengths[4], 'remote program selection disabled');
    for (const size of lengths) {
        check(!(size & 1) && size <= 2048, 'client info string length');
        c.take(size);
        check(!c.u16(), 'client info terminator');
    }
    // Extended info (including client address) is not forwarded or logged.
}
function confirm(c, depth) {
    check(c.u32() === share && c.u16() === server, 'wrong share');
    const source = c.u16(), size = c.u16();
    c.take(source);
    check(size === c.left, 'capability extent');
    const count = c.u16();
    check(count <= 64, 'capability count');
    c.take(2);
    let hasBitmap = false, extra, compression = 0, skipAlpha = false;
    for (let i = 0; i < count; i++) {
        const type = c.u16();
        const body = c.take(c.u16() - 4);
        if (type === 1) {
            check(extra === undefined && body.length >= 20, 'invalid general capabilities');
            extra = body.readUInt16LE(10);
        }
        if (type === 2) {
            check(!hasBitmap && body.length >= 24 && body.readUInt16LE(0) === depth,
                'requested bitmap depth unavailable');
            compression = body.readUInt16LE(16);
            check(compression <= 1, 'invalid bitmap compression capability');
            // TS_BITMAP_CAPABILITYSET.drawingFlags. This terminal only
            // emits opaque pixels and never selects a lossy colour mode.
            skipAlpha = depth === 32 && !!(body[19] & 8);
            hasBitmap = true;
        }
    }
    check(hasBitmap && extra !== undefined, 'missing bitmap or general capabilities');
    return {compress: compression === 1, skipAlpha, fast: !!(extra & fastOutput),
        compact: compression === 1 && !!(extra & compactBitmap)};
}
class Protocol {
    constructor(protocols, terminal) {
        this.protocols = protocols;
        this.sink = terminal;
        this.stage = 'connect';
        this.joined = new Set();
    }
    // MS-RDPBCGR 2.2.8.1.2. Validate the entire batch before dispatch:
    // a truncated final event must not type a valid prefix into the seat.
    fastInput(count, packet) {
        check(this.stage === 'active', 'fast-path input before activation');
        const first = count ? 0 : 1;
        if (!count) count = packet[0];
        check(count > 0 && count <= 255, 'fast-path event count');
        let at = first;
        for (let i = 0; i < count; i++) {
            check(at < packet.length, 'truncated fast-path event');
            const tag = packet[at++], flags = tag & 31;
            switch (tag >> 5) {
                case 0: check(!(flags & ~7), 'fast-path key flags'); at++; break;
                case 1: check(!flags, 'fast-path mouse flags'); at += 6; break;
                case 3: check(!(flags & ~15), 'fast-path sync flags'); break;
                case 4: check(!(flags & ~1), 'fast-path Unicode flags'); at += 2; break;
                default: throw new Error('unsupported fast-path event');
            }
        }
        check(at === packet.length, 'fast-path input extent');
        const c = new Cursor(packet);
        c.take(first);
        for (let i = 0; i < count; i++) {
            const tag = c.u8(), flags = tag & 31;
            const release = (flags & 1) << 15;
            switch (tag >> 5) {
                case 0: this.sink.event(4, release | ((flags & 6) << 7), c.u8(), 0); break;
                case 1: this.sink.event(0x8001, c.u16(), c.u16(), c.u16()); break;
                case 3: this.sink.event(0, 0, flags, 0); break;
                case 4: this.sink.event(5, release, c.u16(), 0); break;
            }
        }
    }
    packet(packet) {
        const c = new Cursor(packet);
        c.match(dataHeader);
        const send = b => this.sink.send(b);
        if (this.stage === 'connect') {
            const {layout, depth, columns, rows} = connectInitial(c);
            // A request for exactly 48 extra rows selects the gateway controls.
            // Never allocate surfaces based on untrusted client dimensions.
            this.strip = columns === width && rows === height + stripHeight;
            this.depth = depth;
            this.layout = layout;
            this.stage = 'erect';
            send(connectResponse(this.protocols));
            return;
        }
        // DisconnectProviderUltimatum carries no commands for the guest.
        if (c.left === 2 && (c.data[c.offset] >> 2) === 8) {
            this.sink.close();
            return false;
        }
        if (this.stage === 'erect') {
            check(c.u8() === 4, 'MCS erect domain');
            for (let i = 0; i < 2; i++) {
                const n = c.per();
                check(n >= 1 && n <= 4, 'domain parameters');
                c.take(n);
            }
            c.end();
            this.stage = 'attach';
            return;
        }
        if (this.stage === 'attach') {
            check(c.u8() === 0x28, 'MCS attach user');
            c.end();
            this.stage = 'join';
            send(transport(cat(bytes(0x2e, 0), be(user - 1001))));
            return;
        }
        if (this.stage === 'join') {
            check(c.u8() === 0x38 && c.be() === user - 1001, 'MCS join');
            const id = c.be();
            c.end();
            check((id === io || id === user) && !this.joined.has(id), 'unavailable channel');
            this.joined.add(id);
            if (this.joined.size === 2) this.stage = 'info';
            send(transport(cat(bytes(0x3e, 0), be(user - 1001), be(id), be(id))));
            return;
        }
        const data = request(c);
        if (this.stage === 'info') {
            try { info(data); } finally { data.fill(0); }
            this.stage = 'confirm';
            send(personalTerminal());
            send(demandActive(this.depth, this.strip));
            return;
        }
        // One MCS request may contain more than one share-control PDU.
        const messages = new Cursor(data);
        let total = 0;
        while (messages.left) {
            check(++total <= 64, 'too many share messages');
            const pdu = new Cursor(messages.take(messages.u16() - 2));
            const type = pdu.u16(), sender = pdu.u16();
            check(sender === user, 'unexpected share source');
            if (type === 0x13 && this.stage === 'confirm') {
                this.output = confirm(pdu, this.depth);
                this.stage = 'sync';
                send(shareData(31, words(1, user)));
                send(shareData(20, cat(words(4, 0), longs(0))));
            } else {
                check(type === 0x17 && pdu.u32() === share, 'expected share data');
                pdu.take(4); // padding, stream and the redundant uncompressed length
                const kind = pdu.u8();
                check(!pdu.u8() && !pdu.u16(), 'compressed client data unsupported');
                this.receive(kind, pdu);
            }
            pdu.end();
        }
    }
    receive(kind, c) {
        if (this.stage === 'sync' && kind === 31) {
            check(c.u16() === 1, 'client synchronization');
            c.u16();
            this.stage = 'cooperate';
        } else if (this.stage === 'cooperate' && kind === 20) {
            check(c.u16() === 4, 'cooperate action');
            c.take(6);
            this.stage = 'request';
        } else if (this.stage === 'request' && kind === 20) {
            check(c.u16() === 1, 'request control action');
            c.take(6);
            this.stage = 'fonts';
            this.sink.send(shareData(20, cat(words(2, user), longs(server))));
        } else if (this.stage === 'fonts' && kind === 39) {
            check(!c.u16() && !c.u16(), 'nonempty font list unsupported');
            const flags = c.u16();
            c.u16();
            check(flags > 0 && flags <= 3, 'font list flags');
            if (flags & 2) {
                this.stage = 'active';
                this.sink.send(shareData(40, words(0, 0, 3, 4)));
                this.sink.ready(this.depth, this.layout, this.output, this.strip);
            }
        } else if (this.stage === 'active' && kind === 28) {
            const n = c.u16();
            c.take(2);
            check(n > 0 && n <= 128 && c.left === 12 * n, 'input count');
            for (let i = 0; i < n; i++) {
                c.take(4); // time
                this.sink.event(c.u16(), c.u16(), c.u16(), c.u16());
            }
        } else if (this.stage === 'active' && kind === 33) {
            const n = c.u8();
            c.take(3);
            check(n > 0 && c.left === 8 * n, 'refresh rectangle count');
            c.take(c.left);
            this.sink.refresh();
        } else if (this.stage === 'active' && kind === 35) {
            const visible = c.u8();
            check(visible <= 1, 'output mode');
            c.take(3 + (visible ? 8 : 0));
            this.sink.visible(!!visible);
        } else if (this.stage === 'active' && kind === 36) {
            this.sink.send(shareData(37, Buffer.alloc(0)));
        } else {
            throw new Error('unexpected PDU ' + kind + ' in ' + this.stage);
        }
    }
}
module.exports = {Protocol, shareData, width, height, stripHeight, loginOffset};
