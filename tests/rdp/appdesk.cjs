// Test only. The launcher and all three apps run in their own Windows
// processes. Compare the P6 image received via RDP with direct snapshots.
// Check the variable date against an independent clock and the font.
'use strict';
const fs = require('node:fs');
const assert = require('node:assert/strict');
const {pointer, scan, unicode} = require('./client.cjs');
const font = fs.readFileSync('fonts/IB16.ibf');
const glyphs = new Map();
for (let at = 8; at < font.length; at += 38)
    glyphs.set(String.fromCodePoint(font.readUInt32LE(at)), at);
function label(frame, x, y, text, fg, bg, edit = false) {
    for (const ch of text) {
        const at = glyphs.get(ch);
        assert.ok(at, 'missing verification glyph');
        // Only the slash in the yyyy/mm/dd EDIT probe uses a
        // proportional advance. The calendar keeps the original IB16.
        const narrow = edit && ch === '/';
        const advance = narrow ? 4 : font.readUInt16LE(at + 4);
        for (let j = 0; j < 16; ++j) {
            let row = font.readUInt16LE(at + 6 + 2 * j);
            if (narrow) {
                // Four adjacent pairs of columns in the source glyph.
                let condensed = 0;
                for (let k = 0; k < 4; ++k) if (row & (3 << (2 * k))) condensed |= 1 << k;
                row = condensed;
            }
            for (let i = 0; i < advance; ++i) {
                const pixel = frame.readUIntBE(16 + 3 * ((y + j) * 1024 + x + i), 3);
                if (pixel !== (row & (1 << i) ? fg : bg)) return false;
            }
        }
        x += advance;
    }
    return true;
}
const today = () => new Date(Date.now() + 9 * 3600000).toISOString().slice(0, 10).replaceAll('-', '/');
const click = (x, y) => [pointer(0x9000, x, y), pointer(0x1000, x, y)];
const stroke = key => [scan(key), scan(key, 0x8000)];
const text = s => [...s].map(c => unicode(c.charCodeAt(0)));
async function receive(desktop, name, match, ...input) {
    desktop.input(...input);
    try {
        for (let n = 0; n < 550; ++n) {
            await desktop.update();
            if (match(desktop.frame)) return;
        }
    } catch (error) {
        throw new Error('Waiting for ' + name, {cause: error});
    }
    throw new Error('RDP missing ' + name);
}
// Verify the persisted Shell Link description through the RDP surface.
// Restore its initial value before the existing document and calendar flow.
async function rename(until, expect, dy) {
    const form = frame => label(frame, 537, 108 + dy, '表示名の変更', 0x183249, 0xfffdf6);
    await until('shell link editor', form, ...stroke(60));
    await until('changed link label',
        frame => label(frame, 165, 220 + dy, '予定メモ', 0x183249, 0xfffdf6),
        ...text('予定メモ'), ...stroke(28));
    await until('link editor from pointer', form, ...click(532, 313 + dy));
    await expect('start', ...text('メモ帳'), ...click(580, 250 + dy));
}
async function operate(current, expect, connect, ctrl, day) {
    const until = (...args) => receive(current(), ...args);
    const saved = frame => label(frame, 424, 61, '保存しました', 0xc5efde, 0x155650);
    const third = frame => label(frame, 302, 186, day, 0x1f2936, 0xffffff, true);
    if (day) {
        await until('saved note', frame => third(frame) &&
            label(frame, 424, 61, '読込済み', 0xc5efde, 0x155650), ...stroke(2));
        await until('restart edit', frame => label(frame, 424, 61, '未保存', 0xc5efde, 0x155650),
            ...ctrl(30), ...text('再開'));
        await until('restart save', frame => third(frame) && saved(frame), ...ctrl(31));
        return day;
    }
    await rename(until, expect, 0);
    await expect('paper', ...click(245, 167));
    await expect('written', ...text('今日の計算'), ...stroke(28));
    await expect('calc', ...click(117, 195));
    await expect('calcinput', ...text('123+45='));
    await expect('clipboard', ...ctrl(46));
    await expect('return', ...click(117, 124));
    await expect('paste', ...ctrl(47));
    await expect('dirtyread', ...stroke(63));
    await expect('save', ...ctrl(31));
    await connect('save');
    await expect('hidden', ...ctrl(17));
    await expect('again', ...click(117, 119));
    await expect('read', ...stroke(63));
    day = await calendar(current(), ...click(117, 275));
    await until('copy today', frame =>
        label(frame, 511, 332, '複写しました', 0x723550, 0xf4d5da), ...ctrl(46));
    await expect('leave', ...ctrl(17));
    await expect('paperup', ...click(117, 122));
    await expect('line', ...stroke(28));
    await until('paste today', third, ...ctrl(47));
    await until('save today', frame => third(frame) && saved(frame), ...ctrl(31));
    return day;
}
async function operateTall(current, expect, connect, ctrl, day) {
    const until = (...args) => receive(current(), ...args);
    const saved = frame => label(frame, 744, 51, '保存しました', 0xc5efde, 0x155650);
    const document = frame => label(frame, 622, 176, day, 0x1f2936, 0xffffff, true) &&
        label(frame, 622, 596, 'これは最終行です', 0x1f2936, 0xffffff);
    if (day) {
        await until('13-line note after restart', frame => document(frame) &&
            label(frame, 744, 51, '読込済み', 0xc5efde, 0x155650), ...stroke(2));
        await until('updated first line', frame =>
            label(frame, 622, 92, '再開', 0x1f2936, 0xffffff), ...ctrl(30), ...text('再開'));
        await until('saved with slow-path input', frame => document(frame) && saved(frame), ...ctrl(31));
        return day;
    }
    await rename(until, expect, 168);
    await expect('paper', ...click(245, 335));
    await expect('written', ...text('今日の計算'), ...stroke(28));
    await expect('calc', ...click(117, 185));
    await expect('summed', ...text('123+45='));
    await expect('copied', ...ctrl(46));
    await expect('return', ...click(117, 114));
    await expect('paste', ...ctrl(47));
    await expect('lower', ...click(690, 610), ...text('これは最終行です'));
    await expect('dirty', ...stroke(63));
    await expect('saved', ...click(920, 660));
    await connect('saved');
    await expect('read', ...stroke(63));
    await expect('zoom', ...click(565, 741));
    await expect('restore', ...click(662, 741));
    day = await calendar(current(), ...click(117, 267));
    await until('copy today from lower window', frame =>
        label(frame, 197, 678, '複写しました', 0x723550, 0xf4d5da), ...click(412, 685));
    await until('paste into third line', document, ...click(117, 114), ...click(663, 195), ...ctrl(47));
    await until('saved 13 lines', frame => document(frame) && saved(frame), ...click(920, 660));
    console.log('RDP 1024x768 lower controls, 13-line file, calendar and reconnect passed');
    return day;
}
async function calendar(display, ...events) {
    const x = display.rows === 768 ? 100 : 414;
    const y = display.rows === 768 ? 678 : 332;
    let day;
    // Only a midnight transition during window creation permits two days.
    const before = today();
    await receive(display, 'local calendar', frame => {
        for (const value of [before, today()]) {
            if (label(frame, x, y, value, 0x723550, 0xf4d5da) &&
                label(frame, x + 97, y, '今日', 0x723550, 0xf4d5da)) {
                day = value;
                return true;
            }
        }
        return false;
    }, ...events);
    return day;
}
module.exports = {operate, operateTall, calendar, label, click, stroke, text};
