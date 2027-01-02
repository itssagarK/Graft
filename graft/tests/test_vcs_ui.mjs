import assert from 'node:assert/strict';
import fs from 'node:fs';
import vm from 'node:vm';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const __dirname = path.dirname(fileURLToPath(import.meta.url));
const clientDir = path.resolve(__dirname, '../assets/client');

// Load graft.js + vcs-components.js in a minimal simulated WebView2 DOM environment.
const shmListeners = [];
const postedMessages = [];
const releasedBuffers = [];
const registeredElements = new Map();

class MockNode {
  constructor(tag) {
    this.tagName = tag;
    this.className = '';
    this._textContent = '';
    this.style = {};
    this.attributes = new Map();
    this.children = [];
    this.listeners = new Map();
    this.disabled = false;
    this.type = '';
    this.innerHTML = '';
  }
  get textContent() { return this._textContent; }
  set textContent(v) {
    this._textContent = String(v);
    if (v === '') this.children = [];
  }
  setAttribute(k, v) { this.attributes.set(k, String(v)); }
  getAttribute(k) { return this.attributes.has(k) ? this.attributes.get(k) : null; }
  hasAttribute(k) { return this.attributes.has(k); }
  appendChild(c) { this.children.push(c); return c; }
  append(...nodes) { this.children.push(...nodes); }
  addEventListener(type, fn) {
    const arr = this.listeners.get(type) || [];
    arr.push(fn);
    this.listeners.set(type, arr);
  }
  dispatchEvent(evt) {
    for (const fn of (this.listeners.get(evt.type) || [])) fn(evt);
  }
  querySelector(sel) {
    if (sel === 'button') return this.children.find(c => c.tagName === 'button') || null;
    return null;
  }
}

class MockHTMLElement extends MockNode {
  constructor() {
    super('custom-element');
    this.shadowRoot = new MockNode('#shadow-root');
    this.isConnected = true;
  }
  attachShadow() { return this.shadowRoot; }
  attachInternals() { return { states: new Set() }; }
}

const sandboxWindow = {
  __GRAFT_TOKEN__: 'test-token',
  __GRAFT_PORT__: 9876,
  addEventListener: () => {},
  chrome: {
    webview: {
      addEventListener: (name, fn) => {
        if (name === 'sharedbufferreceived') shmListeners.push(fn);
      },
      releaseBuffer: (buf) => {
        releasedBuffers.push(buf);
      },
      postMessage: (raw) => {
        const msg = JSON.parse(raw);
        postedMessages.push(msg);

        // Simulate native host responses asynchronously.
        queueMicrotask(() => {
          if (msg.method === 'vcs.diff') {
            sandboxWindow.__GRAFT_IPC_RESPONSE__({
              id: msg.id,
              ok: true,
              data: {
                filesChanged: 1,
                hunks: 1,
                additions: 1,
                deletions: 1,
                shm: { shmName: 'graft_shm_deadbeef', byteLength: 36, format: 2, seqId: 7 }
              }
            });
          } else if (msg.method === 'vcs.shm.fetch') {
            sandboxWindow.__GRAFT_IPC_RESPONSE__({ id: msg.id, ok: true, data: { ok: true } });
            const text = '--- a/x\n+++ b/x\n@@ -1 +1 @@\n-a\n+b\n';
            const enc = new TextEncoder().encode(text);
            for (const fn of shmListeners) {
              fn({
                additionalData: { shmName: 'graft_shm_deadbeef', byteLength: enc.byteLength, format: 2, seqId: 7 },
                getBuffer: () => enc.buffer
              });
            }
          } else if (msg.method === 'vcs.log') {
            sandboxWindow.__GRAFT_IPC_RESPONSE__({
              id: msg.id,
              ok: true,
              data: {
                commits: [{ id: '12345678abcdef', message: '<script>alert(1)</script>', author: 'dev', branch: 'main', createdAtMs: Date.now() }]
              }
            });
          } else {
            sandboxWindow.__GRAFT_IPC_RESPONSE__({ id: msg.id, ok: true, data: { ok: true, head: '12345678', restoredFiles: 2, backupBranch: 'backup/test' } });
          }
        });
      }
    }
  },
  customElements: {
    get: (name) => registeredElements.get(name),
    define: (name, cls) => registeredElements.set(name, cls)
  }
};

const ctx = {
  window: sandboxWindow,
  globalThis: sandboxWindow,
  document: {
    createElement: (tag) => new MockNode(tag),
    createDocumentFragment: () => new MockNode('#fragment')
  },
  HTMLElement: MockHTMLElement,
  CustomEvent: class CustomEvent {
    constructor(type, init = {}) {
      this.type = type;
      this.detail = init.detail;
      this.bubbles = Boolean(init.bubbles);
      this.composed = Boolean(init.composed);
    }
  },
  TextDecoder,
  TextEncoder,
  Uint8Array,
  Map,
  Set,
  Date,
  Promise,
  Error,
  JSON,
  console,
  setTimeout,
  clearTimeout,
  queueMicrotask
};
ctx.window.document = ctx.document;
ctx.window.HTMLElement = ctx.HTMLElement;
ctx.window.CustomEvent = ctx.CustomEvent;

vm.createContext(ctx);
vm.runInContext(fs.readFileSync(path.join(clientDir, 'graft.js'), 'utf8'), ctx, { filename: 'graft.js' });
vm.runInContext(fs.readFileSync(path.join(clientDir, 'vcs-ui/vcs-components.js'), 'utf8'), ctx, { filename: 'vcs-components.js' });

// 1. Verify all 3 custom elements registered
assert.ok(registeredElements.has('graft-vcs-timeline'), 'timeline registered');
assert.ok(registeredElements.has('graft-vcs-diff'), 'diff registered');
assert.ok(registeredElements.has('graft-vcs-rollback-btn'), 'rollback btn registered');

// 2. Verify SharedBuffer zero-copy diff decode + automatic release cleanup
const diffRes = await sandboxWindow.graft.vcs.diff('C:/repo', 'abc', 'WORKTREE');
assert.equal(diffRes.additions, 1);
assert.ok(diffRes.diff.includes('+b'), 'decoded unified diff from SharedBuffer');
assert.equal(releasedBuffers.length, 1, 'WebView2 releaseBuffer called');
assert.ok(postedMessages.some(m => m.method === 'vcs.shm.releaseOwner'), 'releaseOwner called');
assert.ok(postedMessages.some(m => m.method === 'vcs.shm.release'), 'plugin shm.release called');

// 3. Verify timeline renders safely via textContent (no HTML injection)
const TimelineCls = registeredElements.get('graft-vcs-timeline');
const timeline = new TimelineCls();
timeline.setAttribute('repo-path', 'C:/repo');
await timeline.refresh();
assert.equal(timeline.commits.length, 1);
const commitRow = timeline._listEl.children[0];
assert.equal(commitRow.children[0].children[0].textContent, '<script>alert(1)</script>');

// 4. Verify diff viewer renders line classes cleanly
const DiffCls = registeredElements.get('graft-vcs-diff');
const diffEl = new DiffCls();
diffEl.setDiffData(diffRes);
const lineClasses = diffEl._codeEl.children[0].children.map(n => n.className);
assert.ok(lineClasses.includes('line hdr'));
assert.ok(lineClasses.includes('line hunk'));
assert.ok(lineClasses.includes('line del'));
assert.ok(lineClasses.includes('line add'));

// 5. Verify one-click rollback emits rollback-complete with backup info
const RollbackCls = registeredElements.get('graft-vcs-rollback-btn');
const rb = new RollbackCls();
rb.setAttribute('repo-path', 'C:/repo');
rb.setAttribute('target-commit', '12345678');
let completedEvent = null;
rb.addEventListener('rollback-complete', (e) => { completedEvent = e.detail; });
await rb.triggerRollback();
assert.equal(completedEvent.restoredFiles, 2);
assert.equal(completedEvent.backupBranch, 'backup/test');

// 6. Verify graft.ts exists and contains matching API definitions
const graftTs = fs.readFileSync(path.join(clientDir, 'graft.ts'), 'utf8');
assert.ok(graftTs.includes('get vcs()'), 'graft.ts exports vcs getter');
assert.ok(graftTs.includes('sharedbufferreceived'), 'graft.ts listens for sharedbufferreceived');

// 7. Verify no :host-context() usage per modern-web-guidance
const componentsSrc = fs.readFileSync(path.join(clientDir, 'vcs-ui/vcs-components.js'), 'utf8');
assert.ok(!componentsSrc.includes(':host-context'), 'no Chromium-only :host-context used');

console.log('graft-vcs UI tests: all 7 assertions groups passed.');
