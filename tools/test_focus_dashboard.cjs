// Run with: node --test tools/test_focus_dashboard.cjs
// Exercises the JavaScript embedded in the actual firmware dashboard.
const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');

function dashboard() {
  const source = fs.readFileSync(path.join(__dirname, '../firmware/src/web_ui.h'), 'utf8');
  const match = source.match(/<script>([\s\S]*?)<\/script>/);
  assert.ok(match, 'dashboard script exists');
  const boot = match[1].indexOf('  // ---------- boot ----------');
  assert.ok(boot >= 0, 'dashboard boot marker exists');
  const script = match[1].slice(0, boot) + `
    globalThis.uiTest = {
      setStatus: function (d) { statusData = d; },
      updateTimerCard: updateTimerCard,
      openAlarmForm: openAlarmForm
    };
  })();`;
  const elements = new Map();
  function element(id) {
    if (!elements.has(id)) elements.set(id, {
      id, value: '', style: {}, dataset: {}, handlers: {}, children: [],
      addEventListener(type, fn) { this.handlers[type] = fn; },
      getContext() { return {}; },
      focus() {}, scrollIntoView() {},
      appendChild(child) { this.children.push(child); },
      removeChild() { this.children.shift(); }
    });
    return elements.get(id);
  }
  const days = Array.from({ length: 7 }, (_, i) => ({ dataset: { day: String(i) }, checked: false }));
  const calls = [];
  const context = {
    document: {
      getElementById: element, querySelectorAll: () => days,
      createElement: tag => element('created-' + elements.size + '-' + tag),
      activeElement: null, hidden: false
    },
    window: { confirm: () => true },
    fetch: (url, options) => {
      calls.push({ url, options });
      if (url === '/api/status') return Promise.reject(new Error('offline fixture'));
      return Promise.resolve({ ok: true, status: 200, text: () => Promise.resolve('{"ok":true}') });
    },
    setTimeout() {}, clearTimeout() {}, setInterval() {}, Date, console
  };
  vm.runInNewContext(script, context, { filename: 'web_ui.h script' });
  return { element, days, calls, ui: context.uiTest };
}

function posted(calls) {
  return calls.filter(c => c.options && c.options.method === 'POST')
    .map(c => ({ url: c.url, body: JSON.parse(c.options.body) }));
}
function settle() { return new Promise(resolve => setImmediate(resolve)); }

test('timer controls send the expected actions', async () => {
  const d = dashboard();
  d.element('tmStartPomo').handlers.click();
  d.element('tmHide').handlers.click();
  d.element('tmShow').handlers.click();
  d.element('tmReset').handlers.click();
  await settle();
  assert.deepEqual(posted(d.calls), [
    { url: '/api/timer', body: { action: 'start', mode: 'pomodoro' } },
    { url: '/api/timer', body: { action: 'hide' } },
    { url: '/api/timer', body: { action: 'show' } },
    { url: '/api/timer', body: { action: 'reset' } }
  ]);
});

test('countdown input is validated before sending', async () => {
  const d = dashboard();
  d.element('cfgTimer').value = '181';
  d.element('tmStartTimer').handlers.click();
  assert.equal(posted(d.calls).length, 0);
  d.element('cfgTimer').value = '12';
  d.element('tmStartTimer').handlers.click();
  await settle();
  assert.deepEqual(posted(d.calls)[0].body, { action: 'start', mode: 'timer', minutes: 12 });
});

test('running and ringing states update controls', () => {
  const d = dashboard();
  const timer = {
    kind: 'pomodoro', phase: 'work', phaseLabel: 'Focus', status: 'running',
    remainingMs: 60000, totalMs: 120000, round: 1, rounds: 4, completedWork: 0,
    nextPhaseLabel: 'Short break', nextMs: 300000
  };
  d.ui.setStatus({ timer });
  d.ui.updateTimerCard();
  assert.equal(d.element('tmToggle').textContent, 'Pause');
  assert.equal(d.element('tmSkip').disabled, false);
  timer.alarmRinging = true;
  timer.alarmTime = '07:00';
  d.ui.updateTimerCard();
  assert.equal(d.element('tmSkip').disabled, true);
  assert.equal(d.element('tmToggle').textContent, 'Dismiss ring');
  assert.equal(d.element('tmHide').disabled, true);
  assert.equal(d.element('tmRingSnooze').style.display, '');
  assert.match(d.element('tmRingText').textContent, /07:00/);
});

test('alarm form requires days and submits selected weekdays', async () => {
  const d = dashboard();
  d.ui.openAlarmForm(null);
  d.element('alarmTime').value = '07:30';
  d.element('alarmLabel').value = 'Study';
  d.days.forEach(day => { day.checked = false; });
  const submit = () => d.element('alarmForm').handlers.submit({ preventDefault() {} });
  submit();
  assert.equal(posted(d.calls).length, 0);
  d.days.slice(1, 6).forEach(day => { day.checked = true; });
  submit();
  await settle();
  assert.deepEqual(posted(d.calls)[0], {
    url: '/api/alarms', body: { hour: 7, minute: 30, daysMask: 62, label: 'Study', enabled: true }
  });
});
