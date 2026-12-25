// Run with: node --test tools/test_pixel_dashboard.cjs
const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');

function dashboard() {
  const source = fs.readFileSync(path.join(__dirname, '../firmware/src/web_ui.h'), 'utf8');
  const match = source.match(/<script>([\s\S]*?)<\/script>/);
  assert.ok(match);
  const boot = match[1].indexOf('  // ---------- boot ----------');
  assert.ok(boot >= 0);
  const script = match[1].slice(0, boot) +
    'globalThis.ui = { decodePixels, encodePixels, photoToHex, updatePixelSlots, updatePortalGuide, cameraPack, cameraHex, pixels: () => pixelData.slice() }; })();';
  const elements = new Map(), calls = [];
  let savedItem = null;
  const ctx = new Proxy({
    createImageData: (w, h) => ({ data: new Uint8ClampedArray(w * h * 4) })
  }, { get: (target, key) => target[key] || (() => {}) });
  function element(id) {
    if (!elements.has(id)) elements.set(id, {
      value: '', style: {}, dataset: {}, handlers: {}, children: [], attrs: {},
      addEventListener(type, fn) { this.handlers[type] = fn; },
      getContext() { return ctx; },
      getBoundingClientRect() { return { left: 0, top: 0, width: 320, height: 320 }; },
      setPointerCapture() {}, setAttribute(k, v) { this.attrs[k] = v; },
      removeAttribute(k) { delete this.attrs[k]; },
      getAttribute(k) { return k === 'data-view' ? id.replace('view-', '') : this.attrs[k]; },
      focus() {}, scrollIntoView() {},
      appendChild(child) { this.children.push(child); }, removeChild() {}
    });
    return elements.get(id);
  }
  const context = {
    document: { getElementById: element, querySelectorAll: selector =>
      selector === '[data-view]' ? ['home','tools','gallery','camera','companion','settings'].map(v => element('view-' + v)) : [],
      createElement: tag => element('created-' + elements.size + '-' + tag), activeElement: null },
    window: { confirm: () => true },
    fetch(url, options) {
      calls.push({ url, options });
      if (url === '/api/status') return Promise.reject(new Error('offline fixture'));
      if (url.startsWith('/api/canvas?id=')) return Promise.resolve({
        ok: true, status: 200, text: () => Promise.resolve(JSON.stringify({ ok: true, item: savedItem }))
      });
      return Promise.resolve({ ok: true, status: 200, text: () =>
        Promise.resolve('{"ok":true,"action":"test","canvas":{"capacity":6,"slots":[]}}') });
    },
    setTimeout() {}, clearTimeout() {}, setInterval() {}, Date, console
  };
  vm.runInNewContext(script, context, { filename: 'web_ui.h script' });
  return { element, calls, ui: context.ui, setItem: item => { savedItem = item; } };
}
function posted(calls) {
  return calls.filter(c => c.options && c.options.method === 'POST')
    .map(c => ({ url: c.url, body: JSON.parse(c.options.body) }));
}
function settle() { return new Promise(resolve => setImmediate(resolve)); }

test('camera frames use packed row-major pixels and support inversion', () => {
  const d = dashboard(), rgba = new Uint8ClampedArray(128 * 64 * 4);
  rgba[0] = rgba[1] = rgba[2] = 255;
  const last = (128 * 64 - 1) * 4;
  rgba[last] = rgba[last+1] = rgba[last+2] = 255;
  const hex = d.ui.cameraHex(d.ui.cameraPack(rgba, 'threshold', 128, false));
  assert.equal(hex.length, 2048);
  assert.equal(hex.slice(0, 2), '80');
  assert.equal(hex.slice(-2), '01');
  const inverted = d.ui.cameraHex(d.ui.cameraPack(rgba, 'threshold', 128, true));
  assert.equal(inverted.slice(0, 2), '7f');
  assert.equal(inverted.slice(-2), 'fe');
});

test('camera modes produce complete frames and camera tab opens', () => {
  const d = dashboard(), rgba = new Uint8ClampedArray(128 * 64 * 4).fill(255);
  for (const mode of ['threshold', 'bayer', 'floyd']) {
    const hex = d.ui.cameraHex(d.ui.cameraPack(rgba, mode, 128, false));
    assert.equal(hex, 'ff'.repeat(1024));
  }
  d.element('tabCamera').handlers.click();
  assert.equal(d.element('view-camera').hidden, false);
  assert.equal(d.element('tabCamera').attrs['aria-current'], 'page');
});

test('brightness and rock paper scissors send the selected values', async () => {
  const d = dashboard();
  d.element('prefBrightness').value = '50';
  d.element('saveBrightness').handlers.click();
  d.element('playScissors').handlers.click();
  await settle();
  assert.deepEqual(posted(d.calls), [
    { url: '/api/desk', body: { action: 'brightness', value: 50 } },
    { url: '/api/desk', body: { action: 'play', choice: 2 } }
  ]);
  d.element('prefBrightness').value = '13';
  d.element('saveBrightness').handlers.click();
  await settle();
  assert.equal(posted(d.calls).length, 2);
});

test('reminders validate intervals and save independent settings', async () => {
  const d = dashboard();
  d.element('remWaterMin').value = '181';
  d.element('remWaterSave').handlers.click();
  assert.equal(posted(d.calls).length, 0);
  d.element('remWaterMin').value = '35';
  d.element('remWaterOn').checked = true;
  d.element('remWaterSave').handlers.click();
  await settle();
  assert.deepEqual(posted(d.calls), [
    { url: '/api/reminders', body: { id: 'water', enabled: true, minutes: 35 } }
  ]);
});

test('wire format has row-major MSB-first pixels and rejects invalid input', () => {
  const d = dashboard();
  const pixels = Array(256).fill(0);
  pixels[0] = 1; pixels[255] = 1;
  const hex = '8' + '0'.repeat(62) + '1';
  assert.equal(d.ui.encodePixels(pixels), hex);
  assert.deepEqual(Array.from(d.ui.decodePixels(hex.toUpperCase())), pixels);
  assert.equal(d.ui.decodePixels('0'.repeat(63)), null);
  assert.equal(d.ui.decodePixels('g'.repeat(64)), null);
});

test('drag interpolates, erase and undo restore the drawing', () => {
  const d = dashboard(), editor = d.element('pixelEditor');
  const event = (x, y) => ({ clientX: x * 20 + 10, clientY: y * 20 + 10,
    pointerId: 1, preventDefault() {} });
  editor.handlers.pointerdown(event(0, 0));
  editor.handlers.pointermove(event(4, 4));
  editor.handlers.pointerup();
  for (let i = 0; i <= 4; i++) assert.equal(d.ui.pixels()[i * 17], 1);
  d.element('pixelOff').handlers.click();
  editor.handlers.pointerdown(event(2, 2)); editor.handlers.pointerup();
  assert.equal(d.ui.pixels()[34], 0);
  d.element('pixelUndo').handlers.click();
  assert.equal(d.ui.pixels()[34], 1);
  d.element('pixelInvert').handlers.click();
  assert.equal(d.ui.pixels()[34], 0);
  d.element('pixelClear').handlers.click();
  assert.ok(Array.from(d.ui.pixels()).every(p => p === 0));
  d.element('pixelUndo').handlers.click();
  assert.equal(d.ui.pixels()[0], 0);
  assert.equal(d.ui.pixels()[1], 1);
});

test('save validates names and preview uses the current drawing', async () => {
  const d = dashboard();
  d.element('pixelSlot').value = '2';
  d.element('pixelName').value = '🙂';
  d.element('pixelSave').handlers.click();
  assert.equal(posted(d.calls).length, 0);
  d.element('pixelName').value = 'Star';
  d.element('pixelSave').handlers.click();
  d.element('pixelShow').handlers.click();
  d.element('pixelHide').handlers.click();
  await settle();
  assert.deepEqual(posted(d.calls), [
    { url: '/api/canvas', body: { action: 'save', id: 2, name: 'Star', data: '0'.repeat(64) } },
    { url: '/api/canvas', body: { action: 'preview', data: '0'.repeat(64) } },
    { url: '/api/canvas', body: { action: 'hide' } }
  ]);
});

test('saved slots can be loaded and deleted', async () => {
  const d = dashboard(), data = '8' + '0'.repeat(63);
  d.ui.updatePixelSlots({ capacity: 6, slots: [{ id: 3, name: 'Corner', data }] });
  d.setItem({ id: 3, name: 'Corner', type: 'pixel', data });
  d.element('pixelSlot').value = '3';
  d.element('pixelLoad').handlers.click();
  await settle();
  assert.equal(d.ui.pixels()[0], 1);
  assert.equal(d.element('pixelName').value, 'Corner');
  d.element('pixelDelete').handlers.click();
  await settle();
  assert.deepEqual(posted(d.calls), [{ url: '/api/canvas', body: { action: 'delete', id: 3 } }]);
});

test('photo conversion uses 128 by 64 packed monochrome pixels', () => {
  const d = dashboard(), rgba = new Uint8ClampedArray(128 * 64 * 4);
  assert.equal(d.ui.photoToHex(rgba, 128, false), '0'.repeat(2048));
  rgba[0] = rgba[1] = rgba[2] = 255;
  assert.equal(d.ui.photoToHex(rgba, 128, false), '80' + '0'.repeat(2046));
  assert.equal(d.ui.photoToHex(rgba, 128, true).length, 2048);
});

test('a saved photo can be loaded and saved to another slot', async () => {
  const d = dashboard(), data = '80' + '0'.repeat(2046);
  d.ui.updatePixelSlots({ capacity: 128, slots: [{ id: 2, name: 'Photo', type: 'photo' }] });
  d.setItem({ id: 2, name: 'Photo', type: 'photo', data });
  d.element('pixelSlot').value = '2';
  d.element('pixelLoad').handlers.click();
  await settle();
  d.element('pixelSlot').value = '128';
  d.element('photoSave').handlers.click();
  await settle();
  assert.deepEqual(posted(d.calls), [
    { url: '/api/canvas', body: { action: 'save', id: 128, name: 'Photo', data } }
  ]);
});

test('tools dashboard opens games and sends navigation actions', async () => {
  const d = dashboard();
  d.element('deskSides').value = '20';
  d.element('deskDice').handlers.click();
  d.element('deskNext').handlers.click();
  d.element('deskBack').handlers.click();
  await settle();
  assert.deepEqual(posted(d.calls), [
    { url: '/api/desk', body: { action: 'open', page: 'dice', sides: 20 } },
    { url: '/api/desk', body: { action: 'next' } },
    { url: '/api/desk', body: { action: 'back' } }
  ]);
});

test('quick actions and return to face use device controls', async () => {
  const d = dashboard();
  d.element('quickCoin').handlers.click();
  d.element('quickGuide').handlers.click();
  d.element('returnFace').handlers.click();
  await settle();
  assert.deepEqual(posted(d.calls), [
    { url: '/api/desk', body: { action: 'open', page: 'coin' } },
    { url: '/api/desk', body: { action: 'open', page: 'help' } },
    { url: '/api/desk', body: { action: 'face' } }
  ]);
});

test('preferences validate the name and save slideshow settings', async () => {
  const d = dashboard();
  d.element('prefName').value = '🙂';
  d.element('prefSpeed').value = '10';
  d.element('savePrefs').handlers.click();
  assert.equal(posted(d.calls).length, 0);
  d.element('prefName').value = 'Mochi';
  d.element('prefHints').checked = false;
  d.element('savePrefs').handlers.click();
  await settle();
  assert.deepEqual(posted(d.calls), [
    { url: '/api/desk', body: { action: 'settings', name: 'Mochi', slideSeconds: 10, hints: false } }
  ]);
});

test('gallery slideshow uses the device action', async () => {
  const d = dashboard();
  d.element('galleryPlay').handlers.click();
  await settle();
  assert.deepEqual(posted(d.calls), [{ url: '/api/desk', body: { action: 'slideshow' } }]);
});

test('dashboard tabs show their own sections and update the current tab', () => {
  const d = dashboard();
  d.element('tabTools').handlers.click();
  assert.equal(d.element('view-tools').hidden, false);
  assert.equal(d.element('view-home').hidden, true);
  assert.equal(d.element('tabTools').attrs['aria-current'], 'page');
  d.element('tabSettings').handlers.click();
  assert.equal(d.element('view-settings').hidden, false);
  assert.equal(d.element('view-tools').hidden, true);
});

test('gallery favorites are saved to the device', async () => {
  const d = dashboard();
  d.element('tabGallery').handlers.click();
  await settle();
  d.ui.updatePixelSlots({ capacity: 128, slots: [{ id: 2, name: 'Star', favorite: false }] });
  const tile = d.element('galleryGrid').children.at(-1);
  tile.children[2].children[1].handlers.click();
  await settle();
  assert.deepEqual(posted(d.calls), [{ url: '/api/desk', body: { action: 'favorite', id: 2, favorite: true } }]);
});

test('setup guide shows the device network and address', () => {
  const d = dashboard();
  d.ui.updatePortalGuide({ ssid: 'Pocket-Sensei-Setup', ip: '192.168.4.1' });
  assert.equal(d.element('portalNetwork').textContent, 'Pocket-Sensei-Setup');
  assert.equal(d.element('portalAddress').textContent, 'http://192.168.4.1/');
  assert.equal(d.element('portalAddress').href, 'http://192.168.4.1/');
  d.ui.updatePortalGuide({ ssid: 'Setup', ip: '10.0.0.1' });
  assert.equal(d.element('portalAddress').href, 'http://10.0.0.1/');
});

test('setup portal buttons use the existing portal controls', async () => {
  const d = dashboard();
  d.element('portalOnBtn').handlers.click();
  d.element('portalOffBtn').handlers.click();
  await settle();
  assert.deepEqual(posted(d.calls), [
    { url: '/api/wifi/portal', body: { on: true } },
    { url: '/api/wifi/portal', body: { on: false } }
  ]);
});
