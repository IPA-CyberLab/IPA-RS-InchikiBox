// MIT License, Copyright (c) 2026 IPA-CyberLab. See /LICENSE.
'use strict';
(() => {
  const byId = id => document.getElementById(id);
  const canvas = byId('display');
  const context = canvas.getContext('2d', { alpha: false });
  let width = 320;
  let height = 96;
  let picture = context.createImageData(width, height);
  const headerSize = 12;
  let frame = new Uint8Array(headerSize + width * height * 3);
  let fields = new DataView(frame.buffer);
  const keys = new Map(Object.entries({
    ' ': 32, Enter: 13, Backspace: 8, Escape: 27, ',': 188, '-': 189, '.': 190,
    PageUp: 33, PageDown: 34, End: 35, Home: 36, ArrowLeft: 37, ArrowUp: 38,
    ArrowRight: 39, ArrowDown: 40, Delete: 46, F9: 120, F10: 121,
    F2: 113, F3: 114, F4: 115, F5: 116, F6: 117, F7: 118, F8: 119
  }));
  const keyCode = key => /^[a-zA-Z0-9]$/.test(key) ? key.toUpperCase().charCodeAt(0) : keys.get(key);

  let session = null;
  let slot = 0;
  let pointer = null;
  let composing = false;
  let wheelUnits = [0, 0];

  function target(number) {
    slot = number;
    byId('workspace').dataset.target = session?.floating ? 'active' : slot === 0 ? 'left' : 'right';
    for (const button of document.querySelectorAll('[data-slot]')) {
      button.setAttribute('aria-pressed', Number(button.dataset.slot) === slot);
    }
  }

  function zoom(mode) {
    byId('screen').dataset.zoom = mode;
    for (const button of document.querySelectorAll('button[data-zoom]')) {
      button.setAttribute('aria-pressed', button.dataset.zoom === mode);
    }
    if (mode !== 'both') target(mode === 'left' ? 0 : 1);
  }

  function packetSize(serial) {
    const size = fields.getUint32(4, true);
    const type = frame[3];
    const format = frame[2];
    if (format !== 1 && format !== 2) throw new Error('geometry');
    const nextWidth = format === 2 ? 1024 : 320;
    if (width !== nextWidth) {
      if (serial !== 1) throw new Error('resize');
      width = canvas.width = nextWidth;
      height = canvas.height = format === 2 ? 384 : 96;
      byId('wide-guide').hidden = format !== 2;
      byId('compact-guide').hidden = format !== 1;
      picture = context.createImageData(width, height);
      const buffer = new Uint8Array(headerSize + width * height * 3);
      buffer.set(frame.subarray(0, headerSize));
      frame = buffer;
      fields = new DataView(frame.buffer);
    }
    if (frame[0] !== 73 || frame[1] !== 66 || type > 2 ||
        (type === 2 && serial === 1) || fields.getUint32(8, true) !== serial ||
        !size || size > frame.length - headerSize ||
        (type === 0 && size !== frame.length - headerSize)) throw new Error('frame');
    return size + headerSize;
  }

  // Parse complete, ordered records only. Skips keep the previous frame's
  // pixels. The first picture of a connection must define every pixel.
  function paint(end) {
    const data = picture.data;
    let j = 0;
    for (let i = headerSize; i < end;) {
      let kind = 0;
      let count = data.length / 4;
      if (frame[3] !== 0) {
        if (i + 2 > end) throw new Error('short tag');
        const tag = fields.getUint16(i, true);
        kind = tag >>> 14;
        count = (tag & 16383) + 1;
        i += 2;
      }
      const stop = j + count * 4;
      if (stop > data.length || kind > 2) throw new Error('run');
      if (kind === 2) {
        if (frame[3] !== 2) throw new Error('missing base');
        j = stop;
        continue;
      }
      if (i + (kind === 1 ? 3 : count * 3) > end) throw new Error('short pixels');
      while (j < stop) {
        data[j++] = frame[i];
        data[j++] = frame[i + 1];
        data[j++] = frame[i + 2];
        data[j++] = 255;
        if (!kind) i += 3;
      }
      if (kind === 1) i += 3;
    }
    if (j !== data.length) throw new Error('partial image');
    context.putImageData(picture, 0, 0);
  }

  function request(s, path, body = []) {
    const headers = {
      'Content-Type': 'application/octet-stream',
      Authorization: 'Bearer ' + s.code
    };
    if (s.view) headers['X-Seat-View'] = s.view;
    return fetch('/' + path, {
      method: 'POST', credentials: 'omit', cache: 'no-store', redirect: 'error',
      mode: 'same-origin', signal: s.abort.signal, headers, body: new Uint8Array(body)
    });
  }

  function finish(s, reason) {
    if (session !== s) return;
    session = null;
    pointer = null;
    composing = false;
    wheelUnits = [0, 0];
    s.abort.abort();
    s.code = s.view = '';
    s.queue.length = 0;
    document.body.classList.remove('online');
    byId('notice').textContent = reason;
    byId('status').textContent = '未接続';
    byId('join').disabled = false;
    byId('leave').hidden = true;
    byId('workspace').hidden = true;
    byId('entry').hidden = false;
    byId('roman').value = byId('code').value = '';
    byId('text').value = byId('text-error').textContent = '';
    frame.fill(0);
    picture.data.fill(0);
    context.clearRect(0, 0, width, height);
    byId('code').focus();
  }

  async function open(s) {
    let failure = '接続できません。接続先と転送設定を確認してください。';
    try {
      const response = await request(s, 'updates');
      if (session !== s) return;
      if (response.status === 403) failure = '接続コードまたは接続先が違います。';
      if (response.status === 409) failure = '他の画面が接続中です。';
      if (!response.ok) return;
      s.view = response.headers.get('X-Seat-View');
      if (!/^[0-9a-f]{32}$/.test(s.view)) return;
      s.floating = response.headers.get('X-Seat-Layout') === 'workspace';
      byId('slot-controls').hidden = s.floating;
      byId('window-controls').hidden = !s.floating;
      target(slot);
      failure = '表示を開始できません。デスクトップの起動と他の接続を確認してください。';
      const reader = response.body.getReader();
      let have = 0;
      let need = headerSize;
      let serial = 1;
      while (session === s) {
        const { value, done } = await reader.read();
        if (done || session !== s) return;
        for (let at = 0; at < value.length;) {
          const count = Math.min(value.length - at, need - have);
          frame.set(value.subarray(at, at + count), have);
          have += count;
          at += count;
          if (have !== need) continue;
          if (need === headerSize) {
            need = packetSize(serial);
            continue;
          }
          paint(need);
          have = 0;
          need = headerSize;
          serial = (serial + 1) >>> 0;
          if (!s.ready) {
            s.ready = true;
            byId('entry').hidden = true;
            byId('workspace').hidden = false;
            document.body.classList.add('online');
            byId('status').textContent = '接続中';
            target(0);
            zoom('both');
            canvas.focus({ preventScroll: true });
            failure = '通信が終了しました。再開するには接続コードを入力してください。';
          }
        }
      }
    } catch {
      // A closed stream never replays queued input.
    } finally {
      finish(s, s.closing ? '' : failure);
    }
  }

  async function flush(s) {
    s.busy = true;
    try {
      while (session === s && !s.closing && s.queue.length) {
        const batch = [];
        while (s.queue.length && batch.length + s.queue[0].length <= 64) {
          batch.push(...s.queue.shift());
        }
        const result = await request(s, 'events', batch);
        if (result.status !== 204) throw new Error('input');
      }
    } catch {
      finish(s, '入力の送信を中止しました。再接続して画面を確認してください。');
    } finally {
      s.busy = false;
    }
  }

  function send(record) {
    const s = session;
    if (!s || !s.ready || s.closing) return;
    const last = s.queue[s.queue.length - 1];
    const motion = r => r && (r[0] === 128 || r[0] === 129) && (r[1] & 15) === 1;
    if (motion(record) && motion(last) && last[0] === record[0]) {
      s.queue.pop();
    }
    if (s.queue.length >= 48) {
      finish(s, '通信が追いつかないため入力を中止しました。再接続してください。');
      return;
    }
    s.queue.push(record);
    if (!s.busy) flush(s);
  }

  byId('login').addEventListener('submit', e => {
    e.preventDefault();
    if (session) return;
    const code = byId('code').value;
    if (!/^[0-9a-f]{32}$/.test(code)) return;
    byId('code').value = byId('notice').textContent = '';
    byId('join').disabled = true;
    byId('leave').hidden = false;
    byId('status').textContent = '接続しています';
    session = { code, view: '', abort: new AbortController(), queue: [] };
    open(session);
  });

  byId('leave').addEventListener('click', async () => {
    const s = session;
    if (!s || s.closing) return;
    s.closing = true;
    const timer = setTimeout(() => finish(s, ''), 2000);
    try {
      if (s.view) await request(s, 'disconnect');
    } catch {
      // Aborting the stream also causes the relay to release capture.
    } finally {
      clearTimeout(timer);
      finish(s, '');
    }
  });
  window.addEventListener('pagehide', () => { if (session) finish(session, ''); });
  for (const button of document.querySelectorAll('button[data-zoom]')) {
    button.addEventListener('click', () => { zoom(button.dataset.zoom); canvas.focus(); });
  }
  for (const button of document.querySelectorAll('[data-slot]')) {
    button.addEventListener('click', () => {
      target(Number(button.dataset.slot));
      if (byId('screen').dataset.zoom !== 'both') zoom(slot === 0 ? 'left' : 'right');
      canvas.focus();
    });
  }
  function requestWindowAction(action) {
    if (!session?.floating || pointer || composing) return;
    // Return to the whole desktop so the selected window cannot be
    // obscured by a half-screen zoom on the viewer.
    zoom('both');
    send([224, action, 0, 0]);
    canvas.focus({ preventScroll: true });
  }
  for (const button of document.querySelectorAll('[data-step]')) {
    button.addEventListener('click', () => requestWindowAction(Number(button.dataset.step)));
  }
  for (const button of document.querySelectorAll('[data-key]')) {
    button.addEventListener('click', () => { send([slot, Number(button.dataset.key)]); canvas.focus(); });
  }
  byId('typing').addEventListener('submit', e => {
    e.preventDefault();
    const input = byId('roman');
    if (!/^[A-Za-z0-9., -]{1,24}$/.test(input.value)) return;
    for (const c of input.value) send([slot, keyCode(c)]);
    input.value = '';
    canvas.focus();
  });
  byId('text').addEventListener('compositionstart', () => { composing = true; });
  byId('text').addEventListener('compositionend', () => { composing = false; });
  byId('commit').addEventListener('submit', e => {
    e.preventDefault();
    if (composing) return;
    const input = byId('text');
    const message = byId('text-error');
    message.textContent = '';
    const text = input.value;
    if (!text.length || text.length > 16 || /[\u0000-\u001f\u007f-\u009f\ud800-\udfff\ufffe\uffff]/.test(text)) {
      message.textContent = '制御文字と絵文字などの補助平面の文字を除き、16文字以内で入力してください。';
      return;
    }
    // One validated group (at most 64 bytes). Preserve case and punctuation
    // and never send partially composed local IME text.
    const records = [];
    for (let i = 0; i < text.length; i++) {
      const unit = text.charCodeAt(i);
      records.push(192 + slot, 0, unit & 255, unit >>> 8);
    }
    send(records);
    input.value = '';
    canvas.focus();
  });
  canvas.addEventListener('keydown', e => {
    if (e.metaKey || e.isComposing) return;
    if (e.altKey) {
      if (!session?.floating || e.ctrlKey || e.shiftKey) return;
      const action = e.key === 'PageDown' ? 1 : e.key === 'PageUp' ? 2 : e.key === ' ' ? 6 : e.code === 'KeyB' ? 8 : 0;
      if (action) {
        e.preventDefault();
        if (!e.repeat) requestWindowAction(action);
      }
      return;
    }
    const key = keyCode(e.key);
    if (!key) return;
    if (e.ctrlKey || e.shiftKey) {
      const edges = key === 35 || key === 36;
      const workKey = session?.floating && (key === 37 || key === 39 || key === 68 || key === 82 || key === 85);
      if (e.ctrlKey && !edges && (e.shiftKey || (!workKey && !'ACNSVXZ'.includes(String.fromCharCode(key))))) return;
      if (e.shiftKey && !(session?.floating && key === 121) && !(key >= 33 && key <= 40) && !(key >= 65 && key <= 90)) return;
      e.preventDefault();
      send([208 + slot, (e.ctrlKey ? 2 : 0) | (e.shiftKey ? 1 : 0), key, 0]);
      return;
    }
    e.preventDefault();
    send([slot, key]);
  });

  function position(e) {
    const r = canvas.getBoundingClientRect();
    const x = Math.min(width - 1, Math.max(0, Math.floor(width * (e.clientX - r.left) / r.width)));
    const y = Math.min(height - 1, Math.max(0, Math.floor(height * (e.clientY - r.top) / r.height)));
    const local = x % (width / 2);
    const upper = ((local >> 8) << 4) | ((y >> 8) << 6);
    return [x < width / 2 ? 128 : 129, upper, local & 255, y & 255];
  }
  function cancel() {
    if (!pointer) return;
    send([128 + pointer.slot, 6, 0, 0]);
    pointer = null;
  }
  canvas.addEventListener('wheel', e => {
    if (document.activeElement !== canvas || e.ctrlKey || e.metaKey || e.altKey ||
        e.shiftKey || !e.deltaY || !session || !session.ready || session.closing) return;
    e.preventDefault();
    const record = position(e);
    const pane = record[0] & 1;
    // Keep trackpad remainders per pane. Limit bursts to one detent per event.
    const unit = e.deltaMode === 1 ? 40 : e.deltaMode === 2 ? 80 : 1;
    if (wheelUnits[pane] * e.deltaY < 0) wheelUnits[pane] = 0;
    wheelUnits[pane] += e.deltaY * unit;
    if (Math.abs(wheelUnits[pane]) < 80) return;
    record[1] |= wheelUnits[pane] < 0 ? 8 : 9;
    wheelUnits[pane] %= 80;
    send(record);
  }, { passive: false });
  canvas.addEventListener('contextmenu', e => e.preventDefault());
  canvas.addEventListener('pointerdown', e => {
    if (pointer || (e.button !== 0 && e.button !== 2)) return;
    e.preventDefault();
    canvas.focus({ preventScroll: true });
    canvas.setPointerCapture(e.pointerId);
    const record = position(e);
    target(record[0] & 1);
    pointer = { id: e.pointerId, slot, right: e.button === 2 };
    record[1] |= pointer.right ? 4 : 2;
    send(record);
  });
  canvas.addEventListener('pointermove', e => {
    if (!pointer || e.pointerId !== pointer.id) return;
    const record = position(e);
    record[1] |= 1;
    send(record);
  });
  canvas.addEventListener('pointerup', e => {
    if (!pointer || e.pointerId !== pointer.id) return;
    const r = byId('screen').getBoundingClientRect();
    if (e.clientX < r.left || e.clientX >= r.right || e.clientY < r.top || e.clientY >= r.bottom) {
      cancel();
      return;
    }
    const record = position(e);
    record[1] |= pointer.right ? 5 : 3;
    pointer = null;
    send(record);
  });
  for (const type of ['pointercancel', 'lostpointercapture']) {
    canvas.addEventListener(type, e => { if (pointer && e.pointerId === pointer.id) cancel(); });
  }
  window.addEventListener('blur', cancel);
})();
