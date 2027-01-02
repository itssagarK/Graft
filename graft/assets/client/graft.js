// GRAFT JavaScript Client Library
// Compiled from graft.ts — all APIs synced

(function (global, factory) {
  typeof exports === 'object' && typeof module !== 'undefined' ? module.exports = factory() :
  typeof define === 'function' && define.amd ? define(factory) :
  (global.graft = factory());
}(this, (function () {
  'use strict';

  class EventEmitter {
    constructor() {
      this.events = new Map();
    }
    on(event, handler) {
      const handlers = this.events.get(event) || [];
      handlers.push(handler);
      this.events.set(event, handlers);
    }
    off(event, handler) {
      const handlers = this.events.get(event);
      if (!handlers) return;
      const index = handlers.indexOf(handler);
      if (index >= 0) {
        handlers.splice(index, 1);
      }
    }
    emit(event, data) {
      const handlers = this.events.get(event);
      if (!handlers) return;
      handlers.forEach(handler => {
        try {
          handler(data);
        } catch (e) {
          console.error('Event handler error:', e);
        }
      });
    }
    removeAllListeners(event) {
      if (event) {
        this.events.delete(event);
      } else {
        this.events.clear();
      }
    }
  }

  class Graft extends EventEmitter {
    constructor() {
      super();
      this.token = typeof window !== 'undefined' ? (window.__GRAFT_TOKEN__ || '') : '';
      this.port = typeof window !== 'undefined' ? (window.__GRAFT_PORT__ || 9876) : 9876;
      this.id = 0;
      this.pending = new Map();
      this.pending_shm = new Map();
      this.has_bridge = typeof window !== 'undefined' &&
        window.chrome && window.chrome.webview &&
        window.chrome.webview.postMessage !== undefined;
      this.debug_enabled = false;

      this.setup_bridge();
      if (typeof window !== 'undefined' && window.chrome && window.chrome.webview &&
          typeof window.chrome.webview.addEventListener === 'function') {
        const wv = window.chrome.webview;
        wv.addEventListener('sharedbufferreceived', (e) => {
          const meta = (e && e.additionalData) || {};
          const shmName = meta.shmName || '';
          const entry = this.pending_shm.get(shmName);
          if (!entry) return;
          clearTimeout(entry.timeout);
          this.pending_shm.delete(shmName);
          try {
            const raw = e.getBuffer();
            const len = typeof meta.byteLength === 'number' ? meta.byteLength : raw.byteLength;
            const copy = new Uint8Array(len);
            copy.set(new Uint8Array(raw, 0, len));
            if (typeof wv.releaseBuffer === 'function') {
              wv.releaseBuffer(raw);
            }
            entry.resolve(copy.buffer);
          } catch (err) {
            entry.reject(err instanceof Error ? err : new Error(String(err)));
          }
        });
      }
      this.setup_native_events();
    }

    debug(enabled) {
      this.debug_enabled = enabled;
      console.log(`%c[Graft] Debug mode ${enabled ? 'enabled' : 'disabled'}`, 'color: #38bdf8; font-weight: bold');
    }

    log(...args) {
      if (this.debug_enabled) {
        console.log('%c[Graft Native]', 'color: #38bdf8; font-weight: bold', ...args);
      }
    }

    setup_bridge() {
      if (typeof window === 'undefined') return;

      window.__GRAFT_IPC_RESPONSE__ = (resp) => {
        const pending = this.pending.get(resp.id);
        if (pending) {
          clearTimeout(pending.timeout);
          this.pending.delete(resp.id);
          this.log(`Response: ${resp.id}`, resp.ok ? 'OK' : 'ERROR', resp.data || resp.error);
          if (resp.ok) {
            pending.resolve(resp.data);
          } else {
            pending.reject(new Error(resp.error || 'Unknown error'));
          }
        }
      };

      if (this.has_bridge) {
        window.chrome.webview.addEventListener('sharedbufferreceived', (e) => {
          try {
            const resp = e.additionalData; // In recent versions, this is already an object
            const data = typeof resp === 'string' ? JSON.parse(resp) : resp;
            const buffer = e.getBuffer();
            const pending = this.pending.get(data.id);
            if (pending) {
              clearTimeout(pending.timeout);
              this.pending.delete(data.id);
              if (data.ok) {
                // Return both the original data and the binary buffer
                pending.resolve({
                  ...data.data,
                  buffer: new Uint8Array(buffer)
                });
              } else {
                pending.reject(new Error(data.error || 'Unknown error'));
              }
            }
          } catch (err) {
            console.error('Error processing shared buffer:', err);
          }
        });
      }
    }

    setup_native_events() {
      if (typeof window === 'undefined') return;

      window.addEventListener('graft-event', (e) => {
        if (e.detail && e.detail.name) {
          this.emit(e.detail.name, e.detail.data);
        }
      });
    }

    async request(method, args = {}) {
      const id = ++this.id;
      const REQUEST_TIMEOUT = 30000;
      this.log(`Call: ${method}`, args);

      return new Promise((resolve, reject) => {
        const timeout = setTimeout(() => {
          this.pending.delete(id);
          reject(new Error(`Request timeout: ${method}`));
        }, REQUEST_TIMEOUT);

        this.pending.set(id, { resolve, reject, timeout });

        const payload = {
          id,
          token: this.token,
          method,
          args
        };

        if (this.has_bridge) {
          window.chrome.webview.postMessage(JSON.stringify(payload));
          return;
        }

        fetch(`http://127.0.0.1:${this.port}/api`, {
          method: 'POST',
          headers: {
            'Content-Type': 'application/json'
          },
          body: JSON.stringify(payload)
        })
          .then(res => {
            if (!res.ok) throw new Error(`HTTP ${res.status}`);
            return res.json();
          })
          .then(resp => {
            const pending = this.pending.get(id);
            if (pending) {
              clearTimeout(pending.timeout);
              this.pending.delete(id);
              if (resp.ok) {
                pending.resolve(resp.data);
              } else {
                pending.reject(new Error(resp.error || 'Unknown error'));
              }
            }
          })
          .catch(err => {
            const pending = this.pending.get(id);
            if (pending) {
              clearTimeout(pending.timeout);
              this.pending.delete(id);
              pending.reject(err);
            }
          });
      });
    }

    get fs() {
      return {
        readFile: (path) => this.request('fs.readFile', { path }),
        writeFile: (path, content) => this.request('fs.writeFile', { path, content }),
        exists: (path) => this.request('fs.exists', { path }),
        readDir: (path) => this.request('fs.readDir', { path }),
        createDir: (path) => this.request('fs.createDir', { path }),
        deleteFile: (path) => this.request('fs.deleteFile', { path }),
        deleteDir: (path) => this.request('fs.deleteDir', { path }),
        copyFile: (src, dest) => this.request('fs.copyFile', { src, dest }),
        getStats: (path) => this.request('fs.getStats', { path })
      };
    }

    get os() {
      return {
        execCommand: (cmd, args) => this.request('os.execCommand', { cmd, args }),
        getEnv: (key) => this.request('os.getEnv', { key }),
        setEnv: (key, value) => this.request('os.setEnv', { key, value }),
        getPlatform: () => this.request('os.getPlatform', {}),
        getArch: () => this.request('os.getArch', {}),
        getHomeDir: () => this.request('os.getHomeDir', {}),
        getTempDir: () => this.request('os.getTempDir', {}),
        getHostname: () => this.request('os.getHostname', {}),
        getPaths: () => this.request('os.getPaths', {}),
        getSystemInfo: () => this.request('os.getSystemInfo', {}),
        getPowerStatus: () => this.request('os.getPowerStatus', {}),
        showNotification: (title, message) => this.request('os.showNotification', { title, message }),
        openPath: (path) => this.request('os.openPath', { path }),
        showItemInFolder: (path) => this.request('os.showItemInFolder', { path }),
        registerShortcut: (id, modifiers, vk) => this.request('os.registerShortcut', { id, modifiers, vk }),
        beep: (frequency, duration) => this.request('os.beep', { frequency, duration }),
        playSystemSound: (type) => this.request('os.playSystemSound', { type }),
        playAudioFile: (path, sync = false) => this.request('os.playAudioFile', { path, sync })
      };
    }

    get network() {
      return {
        getStatus: () => this.request('os.getNetworkStatus', {}),
        getInterfaces: () => this.request('os.getNetworkInterfaces', {})
      };
    }

    get window() {
      return {
        create: (options) => this.request('window.create', options),
        setTitle: (title) => this.request('window.setTitle', { title }),
        minimize: () => this.request('window.minimize', {}),
        maximize: () => this.request('window.maximize', {}),
        unmaximize: () => this.request('window.unmaximize', {}),
        close: () => this.request('window.close', {}),
        show: () => this.request('window.show', {}),
        hide: () => this.request('window.hide', {}),
        focus: () => this.request('window.focus', {}),
        center: () => this.request('window.center', {}),
        setPositionPreset: (preset) => this.request('window.setPositionPreset', { preset }),
        setSize: (width, height) => this.request('window.setSize', { width, height }),
        getSize: () => this.request('window.getSize', {}),
        setPosition: (x, y) => this.request('window.setPosition', { x, y }),
        getPosition: () => this.request('window.getPosition', {}),
        setFullscreen: (fullscreen) => this.request('window.setFullscreen', { fullscreen }),
        isFullscreen: () => this.request('window.isFullscreen', {}),
        setAlwaysOnTop: (onTop) => this.request('window.setAlwaysOnTop', { alwaysOnTop: onTop, onTop }),
        setOpacity: (opacity) => this.request('window.setOpacity', { opacity }),
        setVibrancy: (enabled, type) => this.request('window.setVibrancy', { enabled, type }),
        setResizable: (resizable) => this.request('window.setResizable', { resizable }),
        isMaximized: () => this.request('window.isMaximized', {}),
        isMinimized: () => this.request('window.isMinimized', {}),
        isVisible: () => this.request('window.isVisible', {}),
        setDragRegions: (regions) => this.request('window.setDragRegions', regions)
      };
    }

    get storage() {
      return {
        set: (key, value, encrypt = false) => this.request('storage.set', { key, value, encrypt }),
        get: (key) => this.request('storage.get', { key }),
        secureSet: (key, value) => this.request('storage.secureSet', { key, value }),
        secureGet: (key) => this.request('storage.secureGet', { key }),
        delete: (key) => this.request('storage.delete', { key }),
        clear: () => this.request('storage.clear', {})
      };
    }

    get app() {
      return {
        exit: (code) => this.request('app.exit', { code: code || 0 }),
        broadcast: (data) => this.request('app.broadcast', data),
        getVersion: () => this.request('app.getVersion', {}),
        getName: () => this.request('app.getName', {}),
        getPath: (name) => this.request('app.getPath', { name })
      };
    }

    get clipboard() {
      return {
        readText: () => this.request('clipboard.readText', {}),
        writeText: (text) => this.request('clipboard.writeText', { text }),
        hasText: () => this.request('clipboard.hasText', {}),
        readHtml: () => this.request('clipboard.readHtml', {}),
        writeHtml: (html, text) => this.request('clipboard.writeHtml', { html, text }),
        hasHtml: () => this.request('clipboard.hasHtml', {}),
        clear: () => this.request('clipboard.clear', {})
      };
    }

    get screen() {
      return {
        getAllDisplays: () => this.request('screen.getAllDisplays', {}),
        getPrimaryDisplay: () => this.request('screen.getPrimaryDisplay', {}),
        getCursorPosition: () => this.request('screen.getCursorPosition', {})
      };
    }

    get shortcuts() {
      return {
        register: (accelerator, id) => this.request('shortcuts.register', { accelerator, id }),
        unregister: (accelerator) => this.request('shortcuts.unregister', { accelerator }),
        unregisterAll: () => this.request('shortcuts.unregisterAll', {}),
        isRegistered: (accelerator) => this.request('shortcuts.isRegistered', { accelerator })
      };
    }

    get dialog() {
      return {
        openFile: (options) => this.request('dialog.openFile', options || {}),
        openFolder: (options) => this.request('dialog.openFolder', options || {}),
        saveFile: (options) => this.request('dialog.saveFile', options || {}),
        showMessage: (options) => this.request('dialog.showMessage', options),
        showConfirm: (message, type) => this.request('dialog.showConfirm', { message, type }),
        pickColor: () => this.request('dialog.pickColor', {}),
        pickFont: () => this.request('dialog.pickFont', {})
      };
    }

    get plugins() {
      return new Proxy({
        call: (pluginName, methodName, args = {}) => this.request(`${pluginName}.${methodName}`, args)
      }, {
        get: (target, pluginName) => {
          if (pluginName === 'call') {
            return (pName, mName, args = {}) => this.request(`${pName}.${mName}`, args);
          }
          return new Proxy({}, {
            get: (target2, methodName) => {
              return (args = {}) => this.request(`${pluginName}.${methodName}`, args);
            }
          });
        }
      });
    }

    // Built-in Version Control API (graft-vcs)
    async readShmText(shm) {
      const shmName = shm.shmName;
      const bufferPromise = new Promise((resolve, reject) => {
        const timeout = setTimeout(() => {
          this.pending_shm.delete(shmName);
          reject(new Error(`SharedBuffer transfer timed out: ${shmName}`));
        }, 15000);
        this.pending_shm.set(shmName, { resolve, reject, timeout });
      });

      try {
        await this.request('vcs.shm.fetch', shm);
        const buffer = await bufferPromise;
        return new TextDecoder('utf-8').decode(new Uint8Array(buffer));
      } finally {
        await this.request('vcs.shm.releaseOwner', { shmName }).catch(() => {});
        await this.request('vcs.shm.release', { shmName }).catch(() => {});
      }
    }

    get vcs() {
      return {
        init: (repoPath, defaultBranch = 'main') =>
          this.request('vcs.init', { repoPath, defaultBranch }),
        commit: (repoPath, message, options = {}) =>
          this.request('vcs.commit', { repoPath, message, ...options }),
        log: async (repoPath, options = {}) => {
          const res = await this.request('vcs.log', { repoPath, ...options });
          if (res && res.shm) {
            const text = await this.readShmText(res.shm);
            return JSON.parse(text);
          }
          return (res && res.commits) || [];
        },
        diff: async (repoPath, fromRef, toRef = 'WORKTREE', path = '', contextLines = 3) => {
          const res = await this.request('vcs.diff', { repoPath, fromRef, toRef, path, contextLines });
          let unified = (res && res.diff) || '';
          if (res && res.shm) {
            unified = await this.readShmText(res.shm);
          }
          return {
            diff: unified,
            filesChanged: (res && res.filesChanged) || 0,
            hunks: (res && res.hunks) || 0,
            additions: (res && res.additions) || 0,
            deletions: (res && res.deletions) || 0
          };
        },
        checkout: (repoPath, target, createBackup = true) =>
          this.request('vcs.checkout', { repoPath, target, createBackup }),
        branch: (repoPath, action, name, from) =>
          this.request('vcs.branch', { repoPath, action, name, from }),
        fetchShm: (shm) => this.readShmText(shm),
        releaseShm: async (shmName) => {
          await this.request('vcs.shm.releaseOwner', { shmName }).catch(() => {});
          await this.request('vcs.shm.release', { shmName });
        }
      };
    }

    on(event, cb) {
      super.on(event, cb);
    }

    off(event, cb) {
      super.off(event, cb);
    }

    once(event, cb) {
      const handler = (data) => {
        cb(data);
        this.off(event, handler);
      };
      super.on(event, handler);
    }
  }

  const graft = new Graft();
  if (typeof window !== 'undefined') {
    window.graft = graft;
  }
  return graft;
})));
