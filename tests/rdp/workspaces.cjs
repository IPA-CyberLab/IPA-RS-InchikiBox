// Reuse the published RGB digests of the broker's direct desktop tests.
// Every input here travels over RDP. No window handles or seat commands.
'use strict';
const {pointer, scan, unicode} = require('./client.cjs');

const profiles = {
    notes: {suite: 'inkpad', owner: 'rdp', check: 'InkInstalledEast', first: 'initial', again: 'restart'},
    paper: {suite: 'msipaper', owner: 'rdp-paper', child: 'aarch64', first: 'start', again: 'start'},
    notebook: {suite: 'msiiconapp', owner: 'rdp-notebook', child: 'x86_64', first: 'start', again: 'start'},
    meter: {suite: 'devmeter', ui: 'aarch64', first: 'start', again: 'resumed'},
    meterarm: {suite: 'devmeter', ui: 'x86_64', first: 'start', again: 'resumed'},
    inventory: {suite: 'inventory', ui: 'aarch64', first: 'blank', again: 'loaded',
        owner: 'rdp-inventory', check: 'Node42', after: 'NodeEmpty'},
    inventoryarm: {suite: 'inventory', ui: 'x86_64', first: 'blank', again: 'loaded',
        owner: 'rdp-inventoryarm', check: 'Node42', after: 'NodeEmpty'},
    panel: {suite: 'msipanel', owner: 'rdp-panel', child: 'x86_64', first: 'start', again: 'start'},
    panelarm: {suite: 'msipanel', owner: 'rdp-panelarm', child: 'aarch64', first: 'start', again: 'start'},
    desk: {suite: 'appdesk', owner: 'rdp-desk', check: 'AppDate', after: 'AppResume',
        first: 'start', again: 'start'},
    desk720: {suite: 'appdesk', owner: 'rdp-desk720', check: 'DeskTallDate', after: 'DeskTallResume',
        first: 'start', again: 'start'},
    worklog: {suite: 'worklog', owner: 'rdp-worklog', check: 'Worklog', first: 'start', again: 'start'},
    iconarea: {suite: 'iconarea', first: 'start', again: 'start'},
    journal: {suite: 'journal', first: 'left', again: 'left'},
    calendar: {suite: 'almanac', first: 'start'},
    diary: {suite: 'daybook', owner: 'rdp-diary', check: 'Daybook', first: 'start', again: 'start'},
    sticky: {suite: 'sticky', owner: 'rdp-sticky', check: 'Sticky', first: 'empty', again: 'restored'},
    traffic: {suite: 'traffic', first: 'empty', again: 'restart'},
    stamp: {suite: 'stamp', owner: 'rdp-stamp', check: 'Stamps', first: 'empty', again: 'restart'},
    courier: {suite: 'courier', owner: 'rdp-courier', check: 'Courier', after: 'CourierNext',
        first: 'empty', again: 'restart'},
    tray: {suite: 'tray', first: 'empty', again: 'restart'}
};
const press = (x, y) => pointer(0x9000, x, y);
const release = (x, y) => pointer(0x1000, x, y);
const drag = (x, y) => pointer(0x0800, x, y);
const click = (x, y) => [press(x, y), release(x, y)];
const stroke = (key, flags = 0) => [scan(key, flags), scan(key, flags | 0x8000)];
const alt = (...keys) => [scan(56), ...keys, scan(56, 0x8000)];
const shift = (...keys) => [scan(42), ...keys, scan(42, 0x8000)];
const text = s => [...s].map(c => unicode(c.charCodeAt(0)));
async function exercise(profile, expect, connect, ctrl) {
    if (profiles[profile].suite === 'inventory') {
        await expect('noinput', ...stroke(60));
        await expect('root', ...click(225, 136));
        await expect('readonly', ...stroke(7));
        await expect('child', ...click(212, 179));
        await expect('digit', ...stroke(5));
        await expect('draft', ...stroke(3));
        await expect('save', ...click(460, 274));
        await connect('save');
        await expect('plus', ...click(636, 207));
        await expect('loaded', ...stroke(63));
    } else if (profiles[profile].suite === 'devmeter') {
        await expect('absent', ...stroke(61));
        await expect('changed', ...click(348, 292));
        await expect('saved', ...stroke(60));
        await connect('saved');
        await expect('lower', ...click(245, 292));
        await expect('restored', ...stroke(61));
        await expect('checked', ...stroke(63));
    } else if (profiles[profile].suite === 'msipanel') {
        await expect('first', ...stroke(63));
        await connect('first');
        await expect('details', ...click(344, 319));
        await expect('second', ...click(640, 320));
    } else if (profile === 'paper' || profile === 'notebook') {
        if (profile === 'notebook') await expect('f5', ...stroke(63));
        await expect('open', ...stroke(28));
        await expect('written', ...text('一日の予定'), ...stroke(28), ...text('九時に集合'));
        await expect('save', ...ctrl(31));
        await connect('resumed');
        await expect('closed', ...ctrl(17));
        await expect('again', ...click(92, 302));
    } else if (profile === 'iconarea') {
        const right = (x, y) => [pointer(0xa000, x, y), pointer(0x2000, x, y)];
        await expect('inbox', drag(1002, 362));
        await expect('one', ...click(1002, 362));
        await expect('memo', press(1002, 362), drag(974, 362), release(974, 362));
        await expect('both', ...click(974, 362));
        await expect('away', drag(400, 301));
        await expect('hidden', ...click(111, 242));
        await expect('second', ...click(1002, 362));
        await expect('reset', ...right(1002, 362));
        await expect('shown', ...click(111, 242));
        await expect('clear', ...right(1002, 362));
        await expect('removed', ...click(877, 242));
        await expect('restored', ...click(877, 242));
        await expect('pressed', press(1002, 362));
        await connect('reconnected');
        await expect('clearagain', drag(1002, 362));
        await expect('final', ...click(1002, 362));
        const trayKeys = [scan(91, 0x100), ...stroke(48), scan(91, 0x8100)];
        await expect('key', ...trayKeys);
        await expect('keyselect', ...stroke(57));
        await expect('keymenu', ...shift(...stroke(68)));
        await expect('keyleft', ...stroke(75, 0x100));
        await expect('keylegacy', ...stroke(28));
        await expect('keyagain', ...trayKeys);
        await expect('keyescape', ...stroke(1));
        await expect('keybefore', ...trayKeys);
        await connect('keyafter');
        await expect('info', ...click(281, 63));
        await expect('queued', ...click(781, 63));
        await expect('next', press(836, 304), drag(498, 321), release(498, 321), ...click(836, 304));
        await expect('opened', ...click(836, 304));
        await expect('resend', ...click(281, 63));
        await expect('cancelinfo', ...click(281, 63));
    } else if (profile === 'worklog') {
        const enter = stroke(28), next = stroke(60), filter = stroke(61);
        await expect('missing', ...enter);
        await expect('draft', ...text('東京行きの準備'));
        await expect('first', ...enter);
        await expect('second', ...next, ...text('雨のため予定を変更'), ...click(181, 224));
        await expect('copied', ...click(742, 176), ...ctrl(46));
        await expect('pasted', ...click(211, 181), ...ctrl(47));
        await expect('third', ...text('完了'), ...click(120, 108), ...enter);
        await expect('timeline', ...next, ...next, ...text('強風で運休'), ...enter, ...next,
            ...text('バスに乗車'), ...enter, ...text('東京駅に到着'), ...enter);
        await expect('filtered', ...click(675, 109));
        await expect('errors', ...filter);
        await expect('scrolled', ...filter, ...Array.from({length: 5}, () => stroke(80, 0x100)).flat());
        await expect('previous', ...stroke(72, 0x100));
        await connect('previous');
        await expect('saved', ...filter, ...ctrl(31));
    } else if (profile === 'journal') {
        await expect('draft', ...text('会議の予定'), ...stroke(28), ...text('東京'),
            ...stroke(28), ...stroke(28), ...text('午後三時'));
        await connect('draft');
        await expect('save', ...ctrl(31));
        await expect('saved', ...stroke(28));
        await expect('opened', ...click(610, 279));
        await expect('selected', ...click(335, 92));
        await expect('read', ...stroke(28));
        // Operator shutdown must close both clean, independent guests.
    } else if (profile === 'calendar') {
        await expect('fullscreen', ...click(572, 408));
        await expect('start', ...click(687, 408));
        await expect('fullscreen', ...click(572, 408));
        await expect('zoommenu', ...click(802, 408));
        await expect('start', ...stroke(19));
        await expect('menu', ...click(41, 38));
        await expect('maximize', drag(113, 177));
        await expect('fullscreen', ...click(113, 177));
        await expect('zoommenu', ...alt(...stroke(57)));
        await expect('start', ...stroke(19));
        await expect('context', pointer(0xa000, 173, 37), pointer(0x2000, 173, 37));
        await connect('start');
        await expect('december', ...click(198, 137));
        await expect('january', ...click(883, 137));
        await expect('overlap', press(656, 38), drag(387, 53), release(387, 53));
        await expect('shared', ...click(370, 186));
        await expect('dragging', press(358, 53), drag(140, 1));
        await connect('shared');
        await expect('smaller', press(727, 376), drag(512, 228), release(512, 228));
        await expect('larger', press(544, 52), drag(504, 110), release(504, 110), ...click(515, 52));
        await expect('smaller', ...click(970, 10));
        await expect('parked', ...click(479, 52));
        await expect('smaller', ...alt(...stroke(15)));
        await expect('parked', ...click(466, 408));
        await expect('smaller', ...click(338, 408));
        await expect('parked', ...click(466, 408));
        // Leave no window eligible for keyboard input at operator shutdown.
        await expect('tucked', ...click(466, 408));
    } else if (profile === 'diary') {
        const next = click(338, 408);
        await expect('january', ...next);
        await expect('dec', ...next);
        await expect('first', ...text('大掃除'));
        await expect('second', ...stroke(28), ...text('台所の片付け'));
        await expect('save', ...ctrl(31));
        await expect('select', ...ctrl(30), ...ctrl(46));
        await expect('jan', ...next);
        await expect('paste', ...ctrl(47));
        await expect('later', ...stroke(65));
        await expect('more', ...text('書き初め'), ...ctrl(31));
        await expect('wide', ...click(572, 408));
        await expect('restore', ...click(687, 408));
        await expect('back', ...stroke(64));
        await expect('decagain', ...click(230, 408));
        await expect('click', ...click(70, 192));
        await expect('edit', ...text('買い物'));
        await connect('edit');
        await expect('finish', ...click(407, 300));
    } else if (profile === 'sticky') {
        const next = alt(...stroke(15));
        await expect('first', ...text('便せんと切手'), ...stroke(28), ...text('青い封筒'), ...ctrl(31));
        await expect('stacked', ...ctrl(49));
        // Undo the layout change before editing a different process.
        // All four original windows must be visible again.
        await expect('first', ...ctrl(49));
        await expect('stacked', ...ctrl(49));
        await expect('hidden', ...next, ...ctrl(32), ...text('明日１０時に電話'));
        await connect('hidden');
        await expect('second', ...ctrl(31));
        await expect('third', ...next, ...text('午後に図書館へ'), ...stroke(28), ...text('予約の本を返す'), ...ctrl(31));
        await expect('fourth', ...next, ...text('雨の日は早めに'), ...ctrl(31));
        await expect('stacked', ...next);
        // Check the selected foreground independently, then repeat the
        // same transition with the command in the very same input PDU.
        await expect('fourth', ...click(230, 408));
        await expect('stacked', ...next);
        await expect('spread', ...click(230, 408), ...ctrl(49));
    } else if (profile === 'traffic') {
        await expect('small', ...click(258, 152));
        await expect('ipv6', ...click(619, 152));
        await expect('large', ...click(930, 152));
        await expect('middle', ...click(352, 152));
        await connect('reattach');
        await expect('ipv4', ...click(566, 152));
        await expect('return', ...click(752, 152));
    } else if (profile === 'stamp') {
        await expect('yellow', ...click(195, 299));
        await expect('sun', press(92, 92));
        await expect('short', drag(108, 92));
        await expect('stripe', drag(124, 92), release(124, 92));
        await expect('undo', ...click(81, 334));
        await expect('sun', ...click(92, 92));
        await expect('saved', ...ctrl(31));
        await expect('sent', ...click(268, 334));
        await connect('reconnect');
        await expect('imported', ...click(909, 334));
        await expect('mint', ...click(664, 299));
        await expect('corner', ...click(564, 92));
        await expect('stored', ...click(670, 334));
        await expect('reply', ...click(769, 334));
    } else if (profile === 'courier') {
        await expect('draft', ...text('明日の打ち合わせ'));
        await expect('saved', ...ctrl(31));
        await expect('focus', ...click(645, 119));
        await expect('answer', ...text('午前十時です'));
        await expect('delivered', ...click(431, 163));
        await connect('reconnect');
        await expect('confirmed', ...click(908, 244));
        await expect('reply', ...click(925, 162));
        await expect('seen', ...click(422, 245));
    } else if (profile === 'tray') {
        await expect('missing', ...click(396, 320));
        await expect('all', ...click(86, 320));
        await expect('clear', ...click(156, 320));
        await expect('first', ...click(100, 129));
        await expect('end', ...stroke(79, 0x100));
        await expect('pair', ...shift(...stroke(72, 0x100)));
        await expect('stored', ...stroke(28));
        await expect('preview', ...click(655, 129));
        await connect('preview');
        await expect('drag', press(123, 128), drag(123, 184));
        await expect('three', release(123, 184));
        await expect('batch', ...click(394, 319));
        await expect('delivery', ...click(655, 156));
        await expect('returned', ...click(889, 321));
        await expect('reload', ...click(236, 319));
        await expect('picked', ...click(118, 185));
        await expect('reloaded', ...stroke(63));
    } else throw new Error('unexpected application');
}
async function resume(profile, expect, ctrl, phase) {
    if (profiles[profile].suite === 'inventory') {
        if (phase === 'empty') {
            await expect('absent', ...click(776, 274));
        } else {
            await expect('confirm', ...click(776, 274));
            if (phase === 'remove') await expect('deleted', ...click(776, 274));
            else await expect('loaded', ...click(616, 274));
        }
    } else if (profiles[profile].suite === 'devmeter') {
        await expect('restored', ...click(577, 292));
        await expect('checked', ...click(730, 292));
    } else if (profiles[profile].suite === 'msipanel') {
        await expect('details', ...stroke(60));
        await expect('first', ...stroke(28));
    } else if (profile === 'paper' || profile === 'notebook') {
        await expect('reloaded', ...click(92, 302));
    } else if (profile === 'iconarea') {
        // Notification registrations and the counters belong to live windows.
        await expect('one', ...click(1002, 362));
        await expect('both', ...click(974, 362));
    } else if (profile === 'worklog') {
        await expect('opened', ...click(642, 309));
        await expect('preserved', ...click(195, 177), ...text('新しい旅'), ...stroke(28));
        await expect('latest', ...click(918, 308));
        await expect('reopened', ...ctrl(24));
    } else if (profile === 'journal') {
        await expect('browse', ...click(610, 279));
        await expect('pick', ...click(335, 92));
        await expect('loaded', ...stroke(28));
        await expect('alone', ...click(934, 279));
    } else if (profile === 'diary') {
        const next = click(338, 408);
        await expect('january', ...next);
        await expect('redec', ...next);
        await expect('reone', ...click(69, 121));
        await expect('rejan', ...next);
        await expect('repaste', ...stroke(64));
    } else if (profile === 'traffic') {
        await expect('small', ...click(258, 152));
    } else if (profile === 'stamp') {
        await expect('resend', ...click(269, 334));
        await expect('returned', ...click(772, 334));
    } else if (profile === 'courier') {
        await expect('cleared', ...click(176, 158));
        // Setting focus leaves exactly the same pixels as 'cleared'.
        // An RDP delta is due only after the next text is rendered.
        await expect('updated', ...click(102, 118), ...text('了解しました'));
        await expect('second', ...ctrl(28));
    }
}
// Only the private, newly created fixture volume is used for inspection.
function inspectVolume(volume, scope, reader, args, expectedExit) {
    const fs = require('node:fs');
    const {spawnSync} = require('node:child_process');
    const assert = require('node:assert/strict');
    // Node child pipes can be socket pairs. Use private files accepted by the broker.
    const out = volume + '/inspection', err = volume + '/inspection.log';
    const result = fs.openSync(out, 'wx', 0o600);
    const log = fs.openSync(err, 'wx', 0o600);
    try {
        const proc = spawnSync('build/inchiki',
            ['--package-mib', '4', '--state-scope', scope, '--inspect-state', volume + '/session',
                '--args', args, reader], {timeout: 10000, stdio: ['ignore', result, log]});
        if (proc.error) throw proc.error;
        const diagnostic = fs.readFileSync(err, 'utf8');
        assert.equal(proc.status, expectedExit, diagnostic);
        assert.equal(diagnostic, '');
        return fs.readFileSync(out, 'ascii');
    } finally {
        fs.closeSync(result);
        fs.closeSync(log);
        fs.unlinkSync(out);
        fs.unlinkSync(err);
    }
}
function readMemo(root, volume, scope) {
    return inspectVolume(volume, scope, root + '/tests/installstate/x86_64.exe',
        '"メモ帳" IBoxTest-F64A19D5 "GuestApp\\机のメモ.txt"', 0).trimEnd();
}
function readService(root, volume, scope, service) {
    const cpu = service === 'x86_64' ? 'aarch64' : 'x86_64';
    return inspectVolume(volume, scope, root + '/tests/scquery/' + cpu + '.exe', 'IBoxTest-F64A19D5', 1);
}
module.exports = {profiles, exercise, resume, readMemo, readService};
