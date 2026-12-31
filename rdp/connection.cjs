// The only transition that can create an attachment is a successful code
// comparison inside an encrypted session. No RDP data selects an executable.
'use strict';
const {TLSSocket} = require('node:tls');
const {timingSafeEqual} = require('node:crypto');
const {check, readPackets, negotiation} = require('./wire.cjs');
const {Protocol, height, stripHeight} = require('./protocol.cjs');
const {Input} = require('./input.cjs');
const {Login, strip, updates} = require('./screen.cjs');
const {Frames} = require('./frames.cjs');

class Connection {
    constructor(socket, options) {
        this.socket = socket;
        this.options = options;
        this.typed = Buffer.alloc(32);
        this.digits = 0;
        this.unlocked = this.stopped = this.blocked = this.suppressed = false;
        this.timeout = setTimeout(() => this.fail('connection timeout'), 15000);
        this.where = 'negotiation';
        socket.on('error', () => this.fail('transport error'));
        socket.once('close', () => this.close());
        readPackets(socket, payload => this.upgrade(payload), e => this.fail(e.message), {once: true});
    }
    upgrade(payload) {
        const {protocols, reply} = negotiation(payload);
        if (!protocols) {
            // No TLS or seat can follow this response. Release the single
            // connection after sending it, even if the rejected peer never
            // closes its write side. close() also cancels the timer.
            this.socket.end(reply, () => this.close());
            return;
        }
        this.where = 'TLS';
        // Allow time for the operator to compare the leaf fingerprint.
        clearTimeout(this.timeout);
        this.timeout = setTimeout(() => this.fail('TLS or activation timeout'), 120000);
        this.socket.write(reply, () => {
            if (this.stopped) return;
            const tls = new TLSSocket(this.socket, {
                isServer: true, secureContext: this.options.context,
                requestCert: false, allowHalfOpen: false
            });
            this.stream = tls;
            tls.on('error', () => this.fail('TLS transport error'));
            tls.once('end', () => this.close());
            tls.once('close', () => this.close());
            tls.on('drain', () => this.guarded(() => {
                this.blocked = false;
                this.flush();
            }));
            tls.once('secure', () => this.guarded(() => {
                check(['TLSv1.2', 'TLSv1.3'].includes(tls.getProtocol()), 'TLS version');
                this.encrypted(tls, protocols);
            }));
        });
    }
    encrypted(tls, protocols) {
        this.protocol = new Protocol(protocols, this);
        this.options.log(tls.getProtocol() + ' established, waiting for client settings');
        readPackets(tls, (packet, events) => {
            if (this.stopped) return false;
            if (events >= 0) {
                this.protocol.fastInput(events, packet);
                if (!this.stopped && !this.fastKeys) {
                    this.fastKeys = true;
                    this.options.log('fast-path input received');
                }
                return !this.stopped;
            }
            const stage = this.protocol.stage;
            const result = this.protocol.packet(packet);
            if (stage === 'connect' && this.protocol.stage === 'erect')
                this.options.log('client settings received');
            return result;
        }, e => this.fail(e.message), {fastInput: true});
    }
    guarded(action) {
        if (!this.stopped) {
            try { action(); } catch (e) { this.fail(e.message); }
        }
    }
    fail(message) {
        if (this.stopped) return;
        this.reported = true;
        this.options.log((this.protocol?.stage || this.where) + ': ' + message);
        this.close();
    }
    close() {
        if (this.stopped) return;
        this.stopped = true;
        if (!this.reported && this.protocol && !this.unlocked)
            this.options.log(this.protocol.stage + ': client closed before attachment');
        this.login = null;
        this.typed.fill(0);
        clearTimeout(this.timeout);
        clearTimeout(this.timer);
        this.stream?.destroy();
        this.socket.destroy();
        this.device?.close();
        this.options.closed();
    }
    send(packet) {
        if (this.stopped) return;
        check(this.stream.writableLength < 131072, 'client output limit');
        if (!this.stream.write(packet)) this.blocked = true;
    }
    ready(depth, layout, output, extended) {
        this.output = output;
        clearTimeout(this.timeout);
        this.timeout = setTimeout(() => this.fail('code timeout'), 120000);
        this.depth = depth;
        // Only staging buffers are reused. A queued packet has its own copy.
        this.pixels = Buffer.alloc(12288);
        this.scratch = output.compress ? Buffer.alloc(12288) : null;
        this.input = new Input(layout, this);
        this.options.log('TLS ready, waiting for session code (' + depth + ' bits, ' +
            (output.compress ? 'RLE' : 'raw') + ', 1024x' + (height + (extended ? stripHeight : 0)) + ')');
        if (output.fast) this.options.log('fast-path bitmap output selected');
        if (output.compact) this.options.log('short RLE rectangles selected');
        if (extended) this.panel = strip(this.options.font, false);
        this.login = new Login(this.options.font);
        this.display(this.login.render(0));
    }
    event(...args) {
        if (this.stopped) return;
        // Bound input volume independently of the client's packet batching.
        const now = performance.now();
        if (!this.period || now - this.period >= 1000) {
            this.period = now;
            this.events = 0;
        }
        check(++this.events <= 2048, 'input rate');
        this.input.event(...args);
    }
    code(cp) {
        if (cp === 13) {
            const valid = timingSafeEqual(this.typed, this.options.secret) && this.digits === 32;
            this.typed.fill(0);
            this.digits = 0;
            if (valid) {
                this.unlocked = true;
                this.login = null;
                clearTimeout(this.timeout);
                this.timeout = setTimeout(() => this.fail('display timeout'), 10000);
                this.input = new Input(this.protocol.layout, this);
                this.device = this.options.open((rgb, changes) => this.guarded(() => {
                    clearTimeout(this.timeout);
                    if (this.panel && !this.hasGuestFrame) {
                        this.panel = strip(this.options.font, true);
                        this.controls = true;
                    }
                    this.hasGuestFrame = true;
                    this.display(rgb, changes);
                }), reason => typeof reason === 'string' ? this.fail(reason) : this.close(), frame => frame === this.current ||
                    frame === this.target || frame === this.previous);
                this.options.log('seat attached');
                return;
            }
            if (!this.options.retry()) return this.fail('login limit');
            this.failed = true;
        } else if (cp === 8 && this.digits) {
            this.typed[--this.digits] = 0;
        } else if (cp === 27) {
            this.typed.fill(0);
            this.digits = 0;
        } else {
            if (cp >= 65 && cp <= 70) cp += 32;
            if (this.digits === 32 || !(cp >= 48 && cp <= 57 || cp >= 97 && cp <= 102)) return;
            this.typed[this.digits++] = cp;
            this.failed = false;
        }
        // Coalesce rapid login keystrokes. No input bytes reach a worker.
        if (!this.timer) this.timer = setTimeout(() => this.guarded(() => {
            this.timer = null;
            if (!this.unlocked)
                this.display(this.login.render(this.digits, this.failed, this.previous, this.target));
        }), 35);
    }
    write(record) {
        check(this.unlocked && this.device, 'locked station');
        this.device.write(record);
    }
    display(rgb, changes) {
        this.changes = changes;
        this.current = rgb;
        this.flush();
    }
    visible(on) {
        this.suppressed = !on;
        if (on) this.refresh();
    }
    refresh() {
        this.full = true;
        this.flush();
    }
    *render(force, panel, changes) {
        yield* updates(this.target, force ? null : this.previous, this.depth, this.scratch, this.pixels, 0, this.output, changes);
        if (panel && (force || panel !== this.shownPanel)) {
            yield* updates(panel, null, this.depth, this.scratch, this.pixels, height, this.output);
            this.shownPanel = panel;
        }
    }
    // At most one sequence in flight and the most recent replacement.
    // Never splice a partial bitmap with the following frame.
    flush() {
        while (!this.stopped && !this.blocked && !this.suppressed && this.current) {
            if (!this.batch) {
                if (this.current === this.previous && !this.full) return;
                this.target = this.current;
                this.guestBatch = this.hasGuestFrame;
                this.batch = this.render(this.full, this.panel, this.changes);
                this.full = false;
            }
            const {value, done} = this.batch.next();
            if (done) {
                if (this.guestBatch && !this.queued) {
                    // Queued for the TLS writer. The client may still be drawing.
                    this.queued = true;
                    this.options.log('first desktop update queued');
                }
                this.previous = this.target;
                this.batch = null;
            } else this.send(value);
        }
    }
}

// Keep the native seat endpoint checks, peer credentials and input
// validation. This adapter has no pathname input from an RDP connection.
function seat(executable, onFrame, onEnd, retained) {
    const {spawn} = require('node:child_process');
    const child = spawn(executable, [height === 720 ? '--workspace-720' : '--workspace', 'export', '.'],
        {stdio: ['pipe', 'pipe', 'inherit'], env: {}});
    let closed = false;
    child.on('error', onEnd);
    child.once('exit', onEnd);
    child.stdin.on('error', onEnd);
    child.stdout.on('error', onEnd);
    const frames = new Frames(retained);
    child.stdout.on('readable', () => {
        let image;
        try {
            while (!closed && (image = frames.read(child.stdout))) onFrame(image, frames.changes);
        } catch (e) {
            onEnd(e.message);
        }
    });
    return {
        write(record) {
            check(!closed && child.stdin.writableLength < 512, 'seat input limit');
            child.stdin.write(record);
        },
        close() {
            closed = true;
            child.stdin.end();
            child.stdout.destroy();
            if (child.exitCode === null) child.kill();
        }
    };
}
module.exports = {Connection, seat};
