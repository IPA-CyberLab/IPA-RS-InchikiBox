// Delivered only over the comparison browser's local control socket.
// It can see the ordinary page, with no access to the server's state.
async function verifyPage(phase, origin, token, hashes) {
  const byId = id => document.getElementById(id);
  const display = byId('display');
  const online = () => document.body.classList.contains('online');
  const wait = ms => new Promise(resolve => window.setTimeout(resolve, ms));
  let step = 'page';
  let last = '';
  async function until(label, predicate) {
    step = label;
    for (let count = 0; count < 120; count++) {
      if (await predicate()) return;
      await wait(35);
    }
    throw new Error();
  }
  async function frame(name) {
    await until(name, async () => {
      if (!online() || display.width !== 1024 || display.height !== 384) return false;
      const rgba = display.getContext('2d').getImageData(0, 0, 1024, 384).data;
      const header = new window.TextEncoder().encode('P6\n1024 384\n255\n');
      const ppm = new Uint8Array(header.length + 1024 * 384 * 3);
      ppm.set(header);
      for (let i = 0, j = header.length; i < rgba.length; i += 4) {
        if (rgba[i + 3] !== 255) throw new Error();
        ppm[j++] = rgba[i];
        ppm[j++] = rgba[i + 1];
        ppm[j++] = rgba[i + 2];
      }
      const bytes = await window.crypto.subtle.digest('SHA-256', ppm);
      last = Array.from(new Uint8Array(bytes), x => x.toString(16).padStart(2, '0')).join('');
      return last === hashes[name];
    });
  }
  function submit(field, text, form) {
    step = form;
    byId(field).value = text;
    byId(form).requestSubmit();
    if (byId(field).value) throw new Error();
  }
  async function disconnect() {
    byId('leave').click();
    await until('leave', () => !online());
    if (!byId('workspace').hidden || byId('entry').hidden || byId('code').value ||
        byId('text').value || byId('roman').value || byId('notice').textContent) throw new Error();
    const cleared = display.getContext('2d').getImageData(0, 0, 1024, 384).data;
    if (cleared.some((value, i) => value !== (i % 4 === 3 ? 255 : 0))) throw new Error();
  }
  function key(key) {
    step = 'keydown';
    if (display.dispatchEvent(new window.KeyboardEvent('keydown', {
      bubbles: true, cancelable: true, key
    }))) throw new Error();
  }
  try {
    if (!window.isSecureContext || window.location.href !== origin || document.documentElement.lang !== 'ja' ||
        !display || !window.crypto.subtle) throw new Error();
    if (phase === 'open') {
      submit('code', token, 'login');
      await frame('empty');
      submit('text', '東京の予定', 'commit');
      key('Enter');
      submit('text', '午後三時に出発', 'commit');
      await frame('draft');
      submit('roman', 'nihon', 'typing');
      key(' ');
      await frame('ime');
      key('Enter');
      await frame('commit');
      key('F2');
      await frame('left');
      byId('text').value = '消去';
      byId('roman').value = 'clear';
      await disconnect();
      submit('code', token, 'login');
      await frame('left');
      // A native pointer click will select the left process's document
      // in the other process. Return viewport coordinates only.
      display.scrollIntoView({ block: 'center' });
      const rect = display.getBoundingClientRect();
      const x = Math.round(rect.left + 579 * rect.width / 1024);
      const y = Math.round(rect.top + 102 * rect.height / 384);
      if (document.elementFromPoint(x, y) !== display) throw new Error();
      return 'pointer-' + x + '-' + y;
    }
    if (phase !== 'read') throw new Error();
    await frame('read');
    if (byId('workspace').dataset.target !== 'right') throw new Error();
    await disconnect();
    return 'verified';
  } catch {
    return 'failed-' + step + '-' + last;
  }
}
