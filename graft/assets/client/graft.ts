// GRAFT TypeScript Client Library
//
// Communication Model:
// - Primary: WebView2 postMessage bridge (~0.1ms round-trip)
//   Used when running inside the native Graft window.
//
// - Fallback: HTTP POST to /api (~2-5ms round-trip)
//   Used when running in a browser for development.
//
// The token and port are injected by the native host via
// window.__GRAFT_TOKEN__ and window.__GRAFT_PORT__.

declare global {
  interface Window {
    __GRAFT_TOKEN__: string;
    __GRAFT_PIPE__: string;
    __GRAFT_PORT__: number;
    __GRAFT_IPC_RESPONSE__: (resp: GraftResponse) => void;
    chrome?: { webview?: { postMessage: (msg: string) => void } };
  }
}

export interface VcsShmRef {
  shmName: string;
  byteLength: number;
  format: number;
  seqId: number;
}

export interface VcsCommit {
  id: string;
  treeId: string;
  parentId: string;
  branch: string;
  author: string;
  message: string;
  createdAtMs: number;
}

export interface VcsBranch {
  name: string;
  headId: string;
  updatedAtMs: number;
}

export interface VcsDiffResponse {
  diff: string;
  filesChanged: number;
  hunks: number;
  additions: number;
  deletions: number;
}

interface GraftResponse {
  id: number;
  ok: boolean;
  data?: any;
  error?: string;
}

type EventHandler = (data: any) => void;

class EventEmitter {
  private events: Map<string, EventHandler[]> = new Map();

  on(event: string, handler: EventHandler): void {
    const handlers = this.events.get(event) || [];
    handlers.push(handler);
    this.events.set(event, handlers);
  }

  off(event: string, handler: EventHandler): void {
    const handlers = this.events.get(event);
    if (!handlers) return;

    const index = handlers.indexOf(handler);
    if (index >= 0) {
      handlers.splice(index, 1);
    }
  }

  emit(event: string, data?: any): void {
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

  removeAllListeners(event?: string): void {
    if (event) {
      this.events.delete(event);
    } else {
      this.events.clear();
    }
  }
}

class Graft extends EventEmitter {
  private token: string;
  private port: number;
  private id: number = 0;
  private pending: Map<number, { resolve: Function; reject: Function; timeout: ReturnType<typeof setTimeout> }> = new Map();
  private pending_shm: Map<string, { resolve: (buf: ArrayBuffer) => void; reject: (err: Error) => void; timeout: ReturnType<typeof setTimeout> }> = new Map();
  private has_bridge: boolean = false;
  private ready: boolean = false;

  constructor() {
    super();
    this.token = typeof window !== 'undefined' ? (window.__GRAFT_TOKEN__ || '') : '';
    this.port = typeof window !== 'undefined' ? (window.__GRAFT_PORT__ || 9876) : 9876;
    this.has_bridge = typeof window !== 'undefined' &&
      window.chrome?.webview?.postMessage !== undefined;
    this.setup_bridge();
    this.setup_native_events();
    this.ready = true;
  }

  private setup_bridge(): void {
    if (typeof window === 'undefined') return;

    // Listen for responses from native via the bridge
    window.__GRAFT_IPC_RESPONSE__ = (resp: GraftResponse) => {
      const pending = this.pending.get(resp.id);
      if (pending) {
        clearTimeout(pending.timeout);
        this.pending.delete(resp.id);
        if (resp.ok) {
          pending.resolve(resp.data);
        } else {
          pending.reject(new Error(resp.error || 'Unknown error'));
        }
      }
    };
  }

  private setup_native_events(): void {
    if (typeof window === 'undefined') return;

    // Listen for custom events dispatched by the native host
    window.addEventListener('graft-event', ((e: CustomEvent) => {
      if (e.detail && e.detail.name) {
        this.emit(e.detail.name, e.detail.data);
      }
    }) as EventListener);

    // Receive zero-copy WebView2 SharedBuffer transfers from core
    const wv = (window.chrome?.webview as any);
    if (wv && typeof wv.addEventListener === 'function') {
      wv.addEventListener('sharedbufferreceived', (e: any) => {
        const meta = e?.additionalData || {};
        const shmName: string = meta.shmName || '';
        const pending = this.pending_shm.get(shmName);
        if (!pending) return;
        clearTimeout(pending.timeout);
        this.pending_shm.delete(shmName);
        try {
          const raw: ArrayBuffer = e.getBuffer();
          const len: number = typeof meta.byteLength === 'number' ? meta.byteLength : raw.byteLength;
          // Copy into a JS-owned ArrayBuffer before releasing the native SharedBuffer.
          const view = new Uint8Array(raw, 0, len);
          const copy = new Uint8Array(len);
          copy.set(view);
          if (typeof wv.releaseBuffer === 'function') {
            wv.releaseBuffer(raw);
          }
          pending.resolve(copy.buffer);
        } catch (err) {
          pending.reject(err instanceof Error ? err : new Error(String(err)));
        }
      });
    }
  }

  private async request(method: string, args: object = {}): Promise<any> {
    const id = ++this.id;
    const REQUEST_TIMEOUT = 30000; // 30 second timeout

    return new Promise((resolve, reject) => {
      // Set up timeout to prevent leaked promises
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
        window.chrome!.webview!.postMessage(JSON.stringify(payload));
        return;
      }

      // Fallback to HTTP
      fetch(`http://127.0.0.1:${this.port}/api`, {
        method: 'POST',
        headers: {
          'Content-Type': 'application/json'
        },
        body: JSON.stringify(payload)
      })
        .then(res => {
          if (!res.ok) {
            throw new Error(`HTTP ${res.status}`);
          }
          return res.json();
        })
        .then((resp: GraftResponse) => {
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

  // File system API
  get fs() {
    return {
      readFile: (path: string) => this.request('fs.readFile', { path }),
      writeFile: (path: string, content: string) =>
        this.request('fs.writeFile', { path, content }),
      exists: (path: string) => this.request('fs.exists', { path }),
      readDir: (path: string) => this.request('fs.readDir', { path }),
      createDir: (path: string) => this.request('fs.createDir', { path }),
      deleteFile: (path: string) => this.request('fs.deleteFile', { path }),
      deleteDir: (path: string) => this.request('fs.deleteDir', { path }),
      copyFile: (src: string, dest: string) =>
        this.request('fs.copyFile', { src, dest }),
      getStats: (path: string) => this.request('fs.getStats', { path })
    };
  }

  // OS API
  get os() {
    return {
      execCommand: (cmd: string, args?: string[]) => this.request('os.execCommand', { cmd, args }),
      getEnv: (key: string) => this.request('os.getEnv', { key }),
      setEnv: (key: string, value: string) =>
        this.request('os.setEnv', { key, value }),
      getPlatform: () => this.request('os.getPlatform', {}),
      getArch: () => this.request('os.getArch', {}),
      getHomeDir: () => this.request('os.getHomeDir', {}),
      getTempDir: () => this.request('os.getTempDir', {}),
      getHostname: () => this.request('os.getHostname', {}),
      getPaths: () => this.request('os.getPaths', {}),
      getSystemInfo: () => this.request('os.getSystemInfo', {}),
      getPowerStatus: () => this.request('os.getPowerStatus', {}),
      showNotification: (title: string, message: string) => this.request('os.showNotification', { title, message }),
      openPath: (path: string) => this.request('os.openPath', { path }),
      showItemInFolder: (path: string) => this.request('os.showItemInFolder', { path }),
      registerShortcut: (id: number, modifiers: number, vk: number) => this.request('os.registerShortcut', { id, modifiers, vk }),
      beep: (frequency?: number, duration?: number) => this.request('os.beep', { frequency, duration }),
      playSystemSound: (type: 'ok' | 'asterisk' | 'exclamation' | 'hand' | 'question' | 'info' | 'warn' | 'error') =>
        this.request('os.playSystemSound', { type }),
      playAudioFile: (path: string, sync: boolean = false) =>
        this.request('os.playAudioFile', { path, sync })
    };
  }

  // Network API
  get network() {
    return {
      getStatus: (): Promise<{ isConnected: boolean; isConfigured: boolean; isLan: boolean; isModem: boolean; isProxy: boolean }> =>
        this.request('os.getNetworkStatus', {}),
      getInterfaces: (): Promise<Array<{
        name: string;
        description: string;
        status: string;
        isPhysical: boolean;
        mac: string;
        ipv4: string[];
        ipv6: string[];
      }>> => this.request('os.getNetworkInterfaces', {})
    };
  }

  // Window API
  get window() {
    return {
      create: (options: {
        id?: string;
        title?: string;
        width?: number;
        height?: number;
        url?: string;
        borderless?: boolean;
        vibrancy?: boolean;
        vibrancyType?: string;
      }) => this.request('window.create', options),
      setTitle: (title: string) => this.request('window.setTitle', { title }),
      minimize: () => this.request('window.minimize', {}),
      maximize: () => this.request('window.maximize', {}),
      unmaximize: () => this.request('window.unmaximize', {}),
      close: () => this.request('window.close', {}),
      show: () => this.request('window.show', {}),
      hide: () => this.request('window.hide', {}),
      focus: () => this.request('window.focus', {}),
      center: () => this.request('window.center', {}),
      setPositionPreset: (preset: 'center' | 'top-left' | 'top-right' | 'bottom-left' | 'bottom-right' | 'left-half' | 'right-half' | 'top-half' | 'bottom-half') =>
        this.request('window.setPositionPreset', { preset }),
      setSize: (width: number, height: number) =>
        this.request('window.setSize', { width, height }),
      getSize: () => this.request('window.getSize', {}),
      setPosition: (x: number, y: number) =>
        this.request('window.setPosition', { x, y }),
      getPosition: () => this.request('window.getPosition', {}),
      setFullscreen: (fullscreen: boolean) =>
        this.request('window.setFullscreen', { fullscreen }),
      isFullscreen: () => this.request('window.isFullscreen', {}),
      setAlwaysOnTop: (onTop: boolean) =>
        this.request('window.setAlwaysOnTop', { alwaysOnTop: onTop, onTop }),
      setOpacity: (opacity: number) => this.request('window.setOpacity', { opacity }),
      setVibrancy: (enabled: boolean, type?: string) => this.request('window.setVibrancy', { enabled, type }),
      setResizable: (resizable: boolean) => this.request('window.setResizable', { resizable }),
      isMaximized: () => this.request('window.isMaximized', {}),
      isMinimized: () => this.request('window.isMinimized', {}),
      isVisible: () => this.request('window.isVisible', {}),
      setDragRegions: (regions: { x: number; y: number; width: number; height: number }[]) =>
        this.request('window.setDragRegions', regions)
    };
  }

  // Storage API
  get storage() {
    return {
      set: (key: string, value: any, encrypt: boolean = false) => this.request('storage.set', { key, value, encrypt }),
      get: (key: string) => this.request('storage.get', { key }),
      secureSet: (key: string, value: any) => this.request('storage.secureSet', { key, value }),
      secureGet: (key: string) => this.request('storage.secureGet', { key }),
      delete: (key: string) => this.request('storage.delete', { key }),
      clear: () => this.request('storage.clear', {})
    };
  }
  // App API
  get app() {
    return {
      exit: (code?: number) => this.request('app.exit', { code: code || 0 }),
      broadcast: (data: any) => this.request('app.broadcast', data),
      getVersion: () => this.request('app.getVersion', {}),
      getName: () => this.request('app.getName', {}),
      getPath: (name: string) => this.request('app.getPath', { name })
    };
  }

  // Clipboard API
  get clipboard() {
    return {
      readText: () => this.request('clipboard.readText', {}),
      writeText: (text: string) => this.request('clipboard.writeText', { text }),
      hasText: () => this.request('clipboard.hasText', {}),
      readHtml: () => this.request('clipboard.readHtml', {}),
      writeHtml: (html: string, text?: string) => this.request('clipboard.writeHtml', { html, text }),
      hasHtml: () => this.request('clipboard.hasHtml', {}),
      clear: () => this.request('clipboard.clear', {})
    };
  }

  // Screen & Display API
  get screen() {
    return {
      getAllDisplays: (): Promise<Array<{
        id: string;
        name: string;
        isPrimary: boolean;
        bounds: { x: number; y: number; width: number; height: number };
        workArea: { x: number; y: number; width: number; height: number };
        scaleFactor: number;
        refreshRate: number;
      }>> => this.request('screen.getAllDisplays', {}),
      getPrimaryDisplay: (): Promise<{
        id: string;
        name: string;
        isPrimary: boolean;
        bounds: { x: number; y: number; width: number; height: number };
        workArea: { x: number; y: number; width: number; height: number };
        scaleFactor: number;
        refreshRate: number;
      }> => this.request('screen.getPrimaryDisplay', {}),
      getCursorPosition: (): Promise<{ x: number; y: number }> =>
        this.request('screen.getCursorPosition', {})
    };
  }

  // Global Shortcuts API
  get shortcuts() {
    return {
      register: (accelerator: string, id?: number) =>
        this.request('shortcuts.register', { accelerator, id }),
      unregister: (accelerator: string) =>
        this.request('shortcuts.unregister', { accelerator }),
      unregisterAll: () =>
        this.request('shortcuts.unregisterAll', {}),
      isRegistered: (accelerator: string): Promise<{ isRegistered: boolean }> =>
        this.request('shortcuts.isRegistered', { accelerator })
    };
  }

  // Dialog API
  get dialog() {
    return {
      openFile: (options?: {
        title?: string;
        defaultPath?: string;
        filters?: { name: string; extensions: string[] }[];
        multiSelections?: boolean;
      }) => this.request('dialog.openFile', options || {}),
      openFolder: (options?: {
        title?: string;
        defaultPath?: string;
      }) => this.request('dialog.openFolder', options || {}),
      saveFile: (options?: {
        title?: string;
        defaultPath?: string;
        filters?: { name: string; extensions: string[] }[];
      }) => this.request('dialog.saveFile', options || {}),
      showMessage: (options: {
        title?: string;
        message: string;
        type?: 'info' | 'warning' | 'error' | 'question';
      }) => this.request('dialog.showMessage', options),
      showConfirm: (message: string, type?: 'info' | 'warning' | 'error' | 'question') =>
        this.request('dialog.showConfirm', { message, type }),
      pickColor: () => this.request('dialog.pickColor', {}),
      pickFont: () => this.request('dialog.pickFont', {})
    };
  }

  // Tray API
  get tray() {
    return {
      init: (options: { icon: string; tooltip?: string }) => 
        this.request('os.tray.init', options),
      setMenu: (items: MenuItem[]) => 
        this.request('os.tray.setMenu', items)
    };
  }

  // Menu API
  get menu() {
    return {
      setWindowMenu: (items: MenuItem[]) => 
        this.request('os.menu.setWindowMenu', items),
      showContextMenu: (items: MenuItem[]) => 
        this.request('os.menu.showContextMenu', items)
    };
  }

  // Updater API
  get updater() {
    return {
      check: (url: string) => this.request('app.updater.check', { url }),
      download: (url: string) => this.request('app.updater.download', { url }),
      apply: () => this.request('app.updater.apply', {})
    };
  }

  // Built-in Version Control API (graft-vcs)
  private async readShmText(shm: VcsShmRef): Promise<string> {
    const shmName = shm.shmName;
    const bufferPromise = new Promise<ArrayBuffer>((resolve, reject) => {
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
      init: (repoPath: string, defaultBranch: string = 'main'): Promise<{ ok: boolean; repoPath: string; branch: string }> =>
        this.request('vcs.init', { repoPath, defaultBranch }),

      commit: (repoPath: string, message: string, options?: { author?: string; paths?: string[] }): Promise<{ ok: boolean; commitId: string; treeId: string; branch: string; filesChanged: number }> =>
        this.request('vcs.commit', { repoPath, message, ...(options || {}) }),

      log: async (repoPath: string, options?: { branch?: string; limit?: number; offset?: number }): Promise<VcsCommit[]> => {
        const res = await this.request('vcs.log', { repoPath, ...(options || {}) });
        if (res && res.shm) {
          const text = await this.readShmText(res.shm as VcsShmRef);
          return JSON.parse(text) as VcsCommit[];
        }
        return (res?.commits || []) as VcsCommit[];
      },

      diff: async (repoPath: string, fromRef: string, toRef: string = 'WORKTREE', path: string = '', contextLines: number = 3): Promise<VcsDiffResponse> => {
        const res = await this.request('vcs.diff', { repoPath, fromRef, toRef, path, contextLines });
        let unified = res?.diff || '';
        if (res && res.shm) {
          unified = await this.readShmText(res.shm as VcsShmRef);
        }
        return {
          diff: unified,
          filesChanged: res?.filesChanged || 0,
          hunks: res?.hunks || 0,
          additions: res?.additions || 0,
          deletions: res?.deletions || 0
        };
      },

      checkout: (repoPath: string, target: string, createBackup: boolean = true): Promise<{ ok: boolean; head: string; restoredFiles: number; backupBranch?: string }> =>
        this.request('vcs.checkout', { repoPath, target, createBackup }),

      branch: (repoPath: string, action: 'list' | 'create' | 'delete' | 'switch', name?: string, from?: string): Promise<{ ok: boolean; current?: string; branches?: VcsBranch[]; name?: string; headId?: string; deleted?: string; restoredFiles?: number }> =>
        this.request('vcs.branch', { repoPath, action, name, from }),

      fetchShm: (shm: VcsShmRef): Promise<string> => this.readShmText(shm),

      releaseShm: async (shmName: string): Promise<void> => {
        await this.request('vcs.shm.releaseOwner', { shmName }).catch(() => {});
        await this.request('vcs.shm.release', { shmName });
      }
    };
  }

  // Events
  on(event: string, cb: EventHandler): void {
    super.on(event, cb);
  }

  off(event: string, cb: EventHandler): void {
    super.off(event, cb);
  }

  once(event: string, cb: EventHandler): void {
    const handler = (data: any) => {
      cb(data);
      this.off(event, handler);
    };
    super.on(event, handler);
  }

  // Plugin API - dynamically typed via Proxy
  get plugins() {
    return new Proxy(
      {
        call: (pluginName: string, methodName: string, args: object = {}) =>
          this.request(`${pluginName}.${methodName}`, args)
      } as any,
      {
        get: (_target, pluginName: string) => {
          if (pluginName === 'call') {
            return (pName: string, mName: string, args: object = {}) =>
              this.request(`${pName}.${mName}`, args);
          }
          return new Proxy(
            {},
            {
              get: (_target2, methodName: string) => {
                return (args: object = {}) =>
                  this.request(`${pluginName}.${methodName}`, args);
              }
            }
          );
        }
      }
    );
  }
}

// Export singleton
const graft = new Graft();
export default graft;

// Also expose as global
if (typeof window !== 'undefined') {
  (window as any).graft = graft;
}
