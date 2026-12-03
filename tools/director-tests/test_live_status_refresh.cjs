const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');

const root = path.resolve(__dirname, '../../firmware/director-esp32-8048s050/ShowduinoDirector8048S050');
const header = fs.readFileSync(path.join(root, 'page_10_live.h'), 'utf8');
const page = fs.readFileSync(path.join(root, 'page_10_live.cpp'), 'utf8');
const sketch = fs.readFileSync(path.join(root, 'ShowduinoDirector8048S050.ino'), 'utf8');
assert.match(header, /#define PAGE10_CMD_STATUS "UI:LIVE:STATUS"/);
assert.match(page, /"STATUS"[^\n]*PAGE10_CMD_STATUS/);

const start = sketch.indexOf('if (command == PAGE10_CMD_STATUS) {');
assert.ok(start >= 0, 'The normal UI dispatcher handles the Live button');
const open = sketch.indexOf('{', start);
let end = open + 1;
let depth = 1;
while (depth > 0 && end < sketch.length) {
  if (sketch[end] === '{') depth++;
  if (sketch[end] === '}') depth--;
  end++;
}
assert.equal(depth, 0);
const body = sketch.slice(open + 1, end - 1);

function run({ linked = true, accepted = true, alreadyWaiting = false } = {}) {
  const calls = [];
  const context = vm.createContext({
    linkState: linked ? 1 : 0,
    LINK_READY: 1,
    SHOW_STATE_QUERY: 'SHOW:STATE?',
    ui: {
      beginLiveStatusRefresh() { calls.push('begin'); return !alreadyWaiting; },
      failLiveStatusRefresh() { calls.push('failed'); },
      appendLog(message) { calls.push(message); },
    },
    sendToStage(command) { calls.push(command); return accepted; },
  });
  vm.runInContext('function pressStatus() {' + body + '} pressStatus();', context);
  return calls;
}

let calls = run();
assert.equal(calls.filter(x => x === 'SHOW:STATE?').length, 1);
assert.ok(!calls.includes('failed'));
assert.deepEqual(run({ alreadyWaiting: true }), ['begin']);
calls = run({ linked: false });
assert.ok(calls.includes('failed'));
assert.ok(!calls.includes('SHOW:STATE?'));
calls = run({ accepted: false });
assert.ok(calls.includes('failed'));
assert.equal(calls.filter(x => x === 'SHOW:STATE?').length, 1);
console.log('PASS Live Status button: dispatch, playback query, duplicate press and offline/rejected send');

const retryMs = Number(sketch.match(/STATE_SYNC_RETRY_MS = (\d+);/)[1]);
assert.equal(retryMs, 5000, 'match the bench snapshot retry interval');
const syncBody = sketch.match(/void requestStateSync\(\) \{([\s\S]*?)\n\}/)[1]
  .replace('const uint32_t now', 'const now')
  .replace('uint32_t(now - lastStateSyncRequestMs)', '((now - lastStateSyncRequestMs) >>> 0)');
const requested = [];
const sync = vm.createContext({
  linkState: 0, LINK_READY: 1, now: 100, syncRequested: false,
  lastStateSyncRequestMs: 0, STATE_SYNC_RETRY_MS: retryMs, runtimeQuerySent: false,
  SHOWDUINO_LEGACY_STATUS_REQUEST: 'STATUS:REQUEST',
  SHOW_STATE_QUERY: 'SHOW:STATE?',
  SHOWDUINO_LEGACY_TIME_REQUEST: 'TIME:REQUEST',
  millis() { return sync.now; },
  ui: { setSynchronising() {}, appendLog() {} },
  sendToStage(command) {
    assert.equal(sync.lastStateSyncRequestMs, sync.now, 'deadline is recorded before sending');
    requested.push(command);
  },
});
vm.runInContext(`function requestStateSync() {${syncBody}}`, sync);
const request = () => vm.runInContext('requestStateSync()', sync);
request();
assert.equal(requested.length, 0, 'offline link cannot request snapshots');
sync.linkState = 1;
request();
assert.deepEqual(requested, ['STATUS:REQUEST', 'SHOW:STATE?', 'TIME:REQUEST']);
sync.now = 5099;
request();
assert.equal(requested.length, 3, 'wait the full interval before retrying');
sync.now = 5100;
request();
assert.equal(requested.length, 6, 'retry sends only status, show state and time queries');
sync.lastStateSyncRequestMs = 0xffffff00;
sync.now = 0x1300;
request();
assert.equal(requested.length, 9, 'retry remains valid across millis rollover');
assert.match(sketch, /if \(syncRequested\) requestStateSync\(\);/);
assert.match(sketch, /if \(line == SHOWDUINO_WIRE_SNAPSHOT_END\) \{[\s\S]*?syncRequested = false;/);
console.log('PASS incomplete Director snapshots recover without replaying show commands');
