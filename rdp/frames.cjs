// Decoder for seat --workspace export (src/updates.h). A complete record
// covers exactly one RGB24 surface. The display may lag the decoder while
// TLS waits for the client, so do not reuse either side of an active diff.
'use strict';
const {check} = require('./wire.cjs');
const {width, height} = require('./protocol.cjs');
const rgbBytes = width * height * 3;
const prefix = 12;
// Literal and fill records can change pixels. Copy records come from
// exactly the same offset in the immediately preceding picture. Store
// half-open column bounds for each row, including runs spanning rows.
class Changes {
    constructor(base, target) {
        this.base = base;
        this.target = target;
        this.left = new Uint16Array(height).fill(width);
        this.right = new Uint16Array(height);
    }
    include(start, end) {
        while (start < end) {
            const y = Math.floor(start / width);
            const row = y * width;
            const until = Math.min(row + width, end);
            this.left[y] = Math.min(this.left[y], start - row);
            this.right[y] = until - row; // decoder visits pixels in ascending order
            start = until;
        }
    }
}
class Frames {
    constructor(retained, trackChanges = true) {
        this.trackChanges = trackChanges;
        this.retained = retained;
        this.pool = [];
        this.serial = 1;
    }
    header(buf) {
        check(buf.length === prefix && buf[0] === 73 && buf[1] === 66 && buf[2] === (height === 720 ? 3 : 2) &&
            buf[3] <= 2 && (buf[3] !== 2 || this.latest) &&
            buf.readUInt32LE(8) === this.serial, 'display sequence');
        const size = buf.readUInt32LE(4);
        check(!this.size && (buf[3] ? size >= 2 && size < rgbBytes : size === rgbBytes),
            'display byte count');
        this.kind = buf[3];
        this.size = size;
        return size;
    }
    decode(body) {
        check(this.size && body.length === this.size, 'incomplete display update');
        let target = this.pool.find(p => p !== this.latest && !this.retained(p));
        if (!target) {
            check(this.pool.length < 4, 'display buffer limit');
            target = Buffer.alloc(rgbBytes);
            this.pool.push(target);
        }
        const changes = this.trackChanges && this.kind === 2 ? new Changes(this.latest, target) : null;
        if (!this.kind) body.copy(target);
        else {
            let at = 0, out = 0;
            while (at < body.length) {
                check(at + 2 <= body.length, 'missing display tag');
                const tag = body.readUInt16LE(at);
                at += 2;
                const mode = tag >> 14, length = 3 * ((tag & 0x3fff) + 1);
                const end = out + length;
                check(end <= rgbBytes, 'display run overflow');
                // Most sparse records contain a handful of pixels.
                // Avoid creating a view for every short fill. Keep
                // long copies and fills in the native Buffer methods.
                switch (mode) {
                    case 0:
                        check(at + length <= body.length, 'missing literal pixels');
                        if (length <= 12) {
                            for (let j = 0; j < length; ++j) target[out + j] = body[at + j];
                        } else body.copy(target, out, at, at + length);
                        at += length;
                        break;
                    case 1:
                        check(at + 3 <= body.length, 'missing repeated pixel');
                        if (length <= 96) {
                            const r = body[at], g = body[at + 1], b = body[at + 2];
                            for (let j = out; j < end; j += 3) {
                                target[j] = r;
                                target[j + 1] = g;
                                target[j + 2] = b;
                            }
                        } else target.fill(body.subarray(at, at + 3), out, end);
                        at += 3;
                        break;
                    case 2:
                        check(this.kind === 2, 'missing reference pixels');
                        if (length <= 12) {
                            for (let j = out; j < end; ++j) target[j] = this.latest[j];
                        } else this.latest.copy(target, out, out, end);
                        break;
                    default:
                        throw new Error('unknown display tag');
                }
                if (changes && mode !== 2) changes.include(out / 3, end / 3);
                out = end;
            }
            check(out === rgbBytes, 'short display');
        }
        // No consumer has a reference to target before full validation.
        this.size = 0;
        this.serial++;
        this.changes = changes;
        this.latest = target;
        return target;
    }
    read(input) {
        if (!this.size) {
            const head = input.read(prefix);
            if (!head) return;
            this.header(head);
        }
        const body = input.read(this.size);
        if (body) return this.decode(body);
    }
}
module.exports = {Frames};
