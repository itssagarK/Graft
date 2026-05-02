// GRAFT JavaScript Client Library
// Compiled from graft.ts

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
      this.has_bridge = typeof window !== 'undefined' && window.chrome && window.chrome.webview && window.chrome.webview.postMessage !== undefined;
      
      this.setup_event_listeners();
      this.setup_bridge();
    }

    setup_bridge() {
      if (typeof window === 'undefined') return;

      // Listen for responses from native via the bridge
      window.__GRAFT_IPC_RESPONSE__ = (resp) => {
        const pending = this.pending.get(resp.id);
        if (pending) {
          this.pending.delete(resp.id);
          if (resp.ok) {
            pending.resolve(resp.data);
          } else {
            pending.reject(new Error(resp.error || 'Unknown error'));
          }
        }
      };
    }

    setup_event_listeners() {
      if (typeof window === 'undefined') return;

      window.addEventListener('graft-event', (e) => {
        this.emit(e.type, e.detail);
      });

      // Poll as fallback for events if needed
      this.poll_events();
    }

    async poll_events() {
      while (true) {
        try {
          const response = await fetch(`http://localhost:${this.port}/api/events`, {
            method: 'GET',
            headers: { 'Authorization': `Bearer ${this.token}` }
          });
          if (response.ok) {
            const events = await response.json();
            events.forEach(evt => {
              this.emit(evt.name, evt.data);
            });
          }
        } catch (e) {}
        await new Promise(resolve => setTimeout(resolve, 1000));
      }
    }

    async request(method, args = {}) {
      const id = ++this.id;

      return new Promise((resolve, reject) => {
        this.pending.set(id, { resolve, reject });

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

        fetch(`http://localhost:${this.port}/api`, {
          method: 'POST',
          headers: {
            'Content-Type': 'application/json',
            'Authorization': `Bearer ${this.token}`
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
        deleteFile: (path) => this.request('fs.deleteFile', { path })
      };
    }

    get os() {
      return {
        execCommand: (cmd) => this.request('os.execCommand', { cmd }),
        getEnv: (key) => this.request('os.getEnv', { key }),
        getPlatform: () => this.request('os.getPlatform', {}),
        getHomeDir: () => this.request('os.getHomeDir', {})
      };
    }

    get window() {
      return {
        setTitle: (title) => this.request('window.setTitle', { title }),
        minimize: () => this.request('window.minimize', {}),
        maximize: () => this.request('window.maximize', {}),
        close: () => this.request('window.close', {})
      };
    }

    get app() {
      return {
        exit: (code) => this.request('app.exit', { code: code || 0 }),
        getVersion: () => this.request('app.getVersion', {})
      };
    }

    get clipboard() {
      return {
        readText: () => this.request('clipboard.readText', {}),
        writeText: (text) => this.request('clipboard.writeText', { text })
      };
    }

    get dialog() {
      return {
        openFile: (options) => this.request('dialog.openFile', options || {}),
        openFolder: (options) => this.request('dialog.openFolder', options || {}),
        saveFile: (options) => this.request('dialog.saveFile', options || {}),
        showMessage: (options) => this.request('dialog.showMessage', options)
      };
    }

    get plugins() {
      return new Proxy({}, {
        get: (target, pluginName) => {
          return new Proxy({}, {
            get: (target2, methodName) => {
              return (args = {}) => this.request(`${pluginName}.${methodName}`, args);
            }
          });
        }
      });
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

