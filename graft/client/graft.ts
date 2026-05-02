// GRAFT TypeScript Client Library
//
// Phase 1: Handshake
// The window.__GRAFT_PIPE__ and window.__GRAFT_TOKEN__ are received via 
// WebView2 postMessage during startup.
// 
// Phase 2: Communication
// All subsequent API calls go over a native Win32 Named Pipe for
// maximum performance (~0.4ms round-trip).

declare global {
  interface Window {
    __GRAFT_TOKEN__: string;
    __GRAFT_PIPE__: string;
    __GRAFT_PORT__: number;
  }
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
  private pending: Map<number, { resolve: Function; reject: Function }> = new Map();
  private event_source: EventSource | null = null;
  private has_bridge: boolean = false;

  constructor() {
    super();
    this.token = typeof window !== 'undefined' ? (window.__GRAFT_TOKEN__ || '') : '';
    this.port = typeof window !== 'undefined' ? (window.__GRAFT_PORT__ || 9876) : 9876;
    this.has_bridge = typeof window !== 'undefined' && (window as any).chrome?.webview?.postMessage !== undefined;
    this.setup_event_listeners();
    this.setup_bridge();
  }

  private setup_bridge(): void {
    if (typeof window === 'undefined') return;

    // Listen for responses from native via the bridge
    (window as any).__GRAFT_IPC_RESPONSE__ = (resp: GraftResponse) => {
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

  private setup_event_listeners(): void {
    if (typeof window === 'undefined') return;

    // Listen for custom events from native
    window.addEventListener('graft-event', ((e: CustomEvent) => {
      this.emit(e.type, e.detail);
    }) as EventListener);

    // Alternative: poll for events via HTTP
    this.poll_events();
  }

  private async poll_events(): Promise<void> {
    while (true) {
      try {
        const response = await fetch(`http://localhost:${this.port}/api/events`, {
          method: 'GET',
          headers: { 'Authorization': `Bearer ${this.token}` }
        });
        if (response.ok) {
          const events = await response.json();
          events.forEach((evt: any) => {
            this.emit(evt.name, evt.data);
          });
        }
      } catch (e) {
        // Ignore polling errors
      }
      await new Promise(resolve => setTimeout(resolve, 1000));
    }
  }

  private async request(method: string, args: object = {}): Promise<any> {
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
        (window as any).chrome.webview.postMessage(JSON.stringify(payload));
        return;
      }

      // Fallback to HTTP
      fetch(`http://localhost:${this.port}/api`, {
        method: 'POST',
        headers: {
          'Content-Type': 'application/json',
          'Authorization': `Bearer ${this.token}`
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
      execCommand: (cmd: string) => this.request('os.execCommand', { cmd }),
      getEnv: (key: string) => this.request('os.getEnv', { key }),
      setEnv: (key: string, value: string) =>
        this.request('os.setEnv', { key, value }),
      getPlatform: () => this.request('os.getPlatform', {}),
      getArch: () => this.request('os.getArch', {}),
      getHomeDir: () => this.request('os.getHomeDir', {}),
      getTempDir: () => this.request('os.getTempDir', {})
    };
  }

  // Window API
  get window() {
    return {
      setTitle: (title: string) => this.request('window.setTitle', { title }),
      minimize: () => this.request('window.minimize', {}),
      maximize: () => this.request('window.maximize', {}),
      unmaximize: () => this.request('window.unmaximize', {}),
      close: () => this.request('window.close', {}),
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
        this.request('window.setAlwaysOnTop', { onTop })
    };
  }

  // App API
  get app() {
    return {
      exit: (code?: number) => this.request('app.exit', { code: code || 0 }),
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
      readImage: () => this.request('clipboard.readImage', {}),
      writeImage: (base64: string) => this.request('clipboard.writeImage', { base64 })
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
        buttons?: string[];
      }) => this.request('dialog.showMessage', options),
      showConfirm: (message: string, type?: 'info' | 'warning' | 'error' | 'question') =>
        this.request('dialog.showConfirm', { message, type })
    };
  }

  // Events - inherited from EventEmitter
  on(event: string, cb: Function): void {
    super.on(event, cb);
  }

  off(event: string, cb: Function): void {
    super.off(event, cb);
  }

  once(event: string, cb: Function): void {
    const handler = (data: any) => {
      cb(data);
      this.off(event, handler);
    };
    super.on(event, handler);
  }

  // Plugin API - dynamically typed
  get plugins() {
    return new Proxy(
      {},
      {
        get: (_target, pluginName: string) => {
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
