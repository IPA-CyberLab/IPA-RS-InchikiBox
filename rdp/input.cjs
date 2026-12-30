// Convert normalized RDP input events into the existing checked workspace records.
// Only the foreground owner selected by the broker receives a key.
'use strict';
const {bytes, check} = require('./wire.cjs');
const {width, height, stripHeight, loginOffset} = require('./protocol.cjs');
// These are viewer actions from src/input.h and the existing VK_KANJI
// shortcut. No action names a process, file, window handle or socket.
const buttons = [
    {x: 176, w: 108, action: 2, label: '前の窓'},
    {x: 290, w: 108, action: 1, label: '次の窓'},
    {x: 416, w: 100, action: 3, label: '最小化'},
    {x: 522, w: 100, action: 4, label: '最大化'},
    {x: 628, w: 114, action: 5, label: '元に戻す'},
    {x: 748, w: 118, action: 6, label: 'メニュー'},
    {x: 884, w: 124, action: 25, label: 'かな切替'}
];
function controlAt(x, y) {
    if (y < height + 7 || y >= height + stripHeight - 7) return 0;
    return buttons.find(b => x >= b.x && x < b.x + b.w)?.action || 0;
}
const keys = new Map([[1, 27], [14, 8], [15, 9], [28, 13], [57, 32],
    [71, 36], [72, 38], [73, 33], [75, 37], [77, 39], [79, 35],
    [80, 40], [81, 34], [83, 46], [87, 122], [88, 123]]);
for (const [start, row] of [[2, '1234567890'], [16, 'QWERTYUIOP'], [30, 'ASDFGHJKL'], [44, 'ZXCVBNM']])
    for (let i = 0; i < row.length; i++) keys.set(start + i, row.charCodeAt(i));
for (let i = 0; i < 10; i++) keys.set(59 + i, 112 + i);
const punctuation = {
    12: '-_', 13: '=+', 26: '[{', 27: ']}', 39: ';:', 40: '\'"', 41: '`~',
    43: '\\|', 51: ',<', 52: '.>', 53: '/?'
};
const japanese = {...punctuation, 12: '-=', 13: '^~', 26: '@`', 27: '[{', 39: ';+',
    40: ':*', 41: '', 43: ']}', 115: '\\_', 125: '\\|'};
const numberPad = {71: 7, 72: 8, 73: 9, 75: 4, 76: 5, 77: 6, 79: 1, 80: 2, 81: 3, 82: 0};
function character(point) {
    check(point >= 32 && point < 127 || point >= 160 && point < 0xd800 ||
        point >= 0xe000 && point < 0xfffe, 'unsupported Unicode input');
    return bytes(0xc0, 0, point, point >> 8);
}
class Input {
    constructor(layout, sink) {
        this.jp = (layout & 0xffff) === 0x411;
        this.sink = sink;
        this.modifiers = new Set();
        this.caps = this.num = this.imeDown = false;
        this.wheel = this.held = 0;
        this.control = null;
    }
    event(kind, flags, a, b) {
        if (kind === 0) {
            this.num = !!(a & 2);
            this.caps = !!(a & 4);
            this.imeDown = false;
            this.modifiers.clear();
            return;
        }
        if (kind === 2) return; // INPUT_EVENT_UNUSED
        if (kind === 4) return this.scan(flags, a);
        if (kind === 5) {
            if (flags & 0x8000) return;
            if (!this.sink.unlocked) return this.sink.code(a);
            if ([8, 9, 13, 27].includes(a)) this.sink.write(bytes(0, a));
            else this.sink.write(character(a));
            return;
        }
        if (kind === 0x8001) return this.mouse(flags, a, b);
        throw new Error('unsupported input class');
    }
    scan(flags, scan) {
        const release = !!(flags & 0x8000), extended = !!(flags & 0x100);
        check(scan < 256, 'invalid scancode');
        if (flags & 0x200) return; // Pause sequence
        if ([29, 42, 54, 56].includes(scan) || (extended && (scan === 91 || scan === 92))) {
            const id = scan | (flags & 0x100);
            if (release) this.modifiers.delete(id);
            else this.modifiers.add(id);
            return;
        }
        if (release) {
            if (scan === 41) this.imeDown = false;
            return;
        }
        if (scan === 58) { if (!(flags & 0x4000)) this.caps = !this.caps; return; }
        if (scan === 69) { if (!(flags & 0x4000)) this.num = !this.num; return; }
        const held = v => this.modifiers.has(v) || this.modifiers.has(v | 256);
        const control = held(29), shift = held(42) || held(54), alt = held(56);
        const pad = !extended && this.num && Object.hasOwn(numberPad, scan);
        const vk = pad ? numberPad[scan] + 48 : keys.get(scan);
        // Both extended Windows keys can select this seat's tray.
        // Keep every system chord out of the login and application queues.
        if (held(91) || held(92)) {
            if (this.sink.unlocked && !alt && !shift && !control && vk === 66 && !extended &&
                !(flags & 0x4000)) this.sink.write(bytes(0xe0, 8, 0, 0));
            return;
        }
        if (!this.sink.unlocked) {
            if (vk && !alt && !control) this.sink.code(vk);
            return;
        }
        // JIS Hankaku/Zenkaku, or Alt+grave on a US keyboard. Deliver
        // one VK_KANJI to the focused session per physical press.
        if (scan === 41 && !control && !extended && (this.jp || alt)) {
            if (!this.imeDown) this.sink.write(bytes(0, 0x19));
            this.imeDown = true;
            return;
        }
        if (alt) {
            // Remote Desktop can translate its Page Up / Down shortcuts
            // to Alt+Tab / Alt+Shift+Tab before the scan codes arrive.
            // Accept either form, but never map Ctrl+Alt+Del to a menu.
            if (control) return;
            let action = 0;
            if (vk === 9) action = shift ? 2 : 1;
            else if (vk === 33 || (extended && scan === 82)) action = 1;
            else if (vk === 34) action = 2;
            else if (vk === 32 || (extended && vk === 46)) action = 6;
            if (action) this.sink.write(bytes(0xe0, action, 0, 0));
            return;
        }
        if (vk) {
            if (shift && !pad && !control && scan >= 2 && scan <= 11) {
                const symbols = this.jp ? '!"#$%&\'()' : '!@#$%^&*()';
                if (scan - 2 < symbols.length) this.sink.write(character(symbols.charCodeAt(scan - 2)));
                return;
            }
            const upper = vk >= 65 && vk <= 90 && !control ? shift !== this.caps : shift;
            const mods = (control ? 2 : 0) | (upper ? 1 : 0);
            this.sink.write(mods ? bytes(0xd0, mods, vk, 0) : bytes(0, vk));
            return;
        }
        const pair = (this.jp ? japanese : punctuation)[scan];
        if (pair && !control) this.sink.write(character(pair.charCodeAt(shift ? 1 : 0)));
    }
    mouse(flags, x, y) {
        if (!this.sink.unlocked) {
            if ((flags & 0x9000) === 0x1000 && x >= 780 && x < 924 &&
                y >= loginOffset + 282 && y < loginOffset + 322)
                this.sink.code(13);
            return;
        }
        const left = (flags & 0x3600) === 0x1000, down = !!(flags & 0x8000);
        if (this.control !== null) {
            // A press owned by the control strip never enters a guest.
            if (left && !down) {
                const action = this.control;
                this.control = null;
                if (action && action === controlAt(x, y))
                    this.sink.write(action === 25 ? bytes(0, 25) : bytes(0xe0, action, 0, 0));
            }
            return;
        }
        if (x >= width) return;
        if (y >= height) {
            if (!this.sink.controls || y >= height + stripHeight) return;
            if (!this.held) {
                if (left && down) this.control = controlAt(x, y);
                return;
            }
            // A drag started on the desktop. Let its release reach the
            // original owner at the bottom edge instead of firing a button.
            y = height - 1;
        }
        const mask = flags & 0x3000;
        if (down) this.held |= mask;
        else this.held &= ~mask;
        const emit = action => this.sink.write(bytes(128 + (x >> 9),
            action | ((x >> 8 & 1) << 4) | ((y >> 8) << 6), x, y));
        if (flags & 0x200) {
            this.wheel += (flags & 0x1ff) - (flags & 0x100 ? 512 : 0);
            while (Math.abs(this.wheel) >= 120) {
                emit(this.wheel > 0 ? 8 : 9);
                this.wheel -= Math.sign(this.wheel) * 120;
            }
        } else if (flags & 0x1000) emit(flags & 0x8000 ? 2 : 3);
        else if (flags & 0x2000) emit(flags & 0x8000 ? 4 : 5);
        else if (flags & 0x0800) emit(1);
    }
}
module.exports = {Input, buttons};
