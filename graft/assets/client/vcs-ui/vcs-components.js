/*
 * graft-vcs Reusable Dark/Glassmorphic Web Components
 * Zero-dependency Custom Elements usable in Vanilla JS, React, Vue, and Svelte.
 *
 * Elements:
 *   <graft-vcs-timeline repo-path="..." branch="..." limit="50"></graft-vcs-timeline>
 *   <graft-vcs-diff repo-path="..." from-ref="..." to-ref="WORKTREE" file-path=""></graft-vcs-diff>
 *   <graft-vcs-rollback-btn repo-path="..." target-commit="..." auto-backup="true"></graft-vcs-rollback-btn>
 */

(function (global) {
  'use strict';

  function getGraftClient() {
    if (global.graft && global.graft.vcs) return global.graft;
    throw new Error('window.graft.vcs is not available. Load client/graft.js first.');
  }

  function formatRelativeTime(ms) {
    if (!ms) return '';
    const diffSec = Math.max(0, Math.floor((Date.now() - ms) / 1000));
    if (diffSec < 60) return `${diffSec}s ago`;
    const diffMin = Math.floor(diffSec / 60);
    if (diffMin < 60) return `${diffMin}m ago`;
    const diffHr = Math.floor(diffMin / 60);
    if (diffHr < 24) return `${diffHr}h ago`;
    return new Date(ms).toLocaleDateString();
  }

  const SHARED_STYLES = `
    @layer base {
      :host {
        display: block;
        container-type: inline-size;
        font-family: var(--_font-sans);
        color: var(--_fg);
        box-sizing: border-box;

        /* Private aliases so consumer custom properties inherit cleanly across Shadow DOM */
        --_font-sans: var(--vcs-font-sans, 'Inter', system-ui, sans-serif);
        --_font-mono: var(--vcs-font-mono, 'Fira Code', ui-monospace, monospace);
        --_bg: var(--vcs-bg, rgba(15, 23, 42, 0.72));
        --_bg-elevated: var(--vcs-bg-elevated, rgba(30, 41, 59, 0.65));
        --_bg-hover: var(--vcs-bg-hover, rgba(51, 65, 85, 0.45));
        --_blur: var(--vcs-blur, 14px);
        --_border: var(--vcs-border, rgba(255, 255, 255, 0.08));
        --_border-strong: var(--vcs-border-strong, rgba(255, 255, 255, 0.16));
        --_fg: var(--vcs-fg, #f8fafc);
        --_fg-muted: var(--vcs-fg-muted, #94a3b8);
        --_fg-dim: var(--vcs-fg-dim, #64748b);
        --_accent: var(--vcs-accent, #0ea5e9);
        --_accent-soft: var(--vcs-accent-soft, rgba(14, 165, 233, 0.16));
        --_success: var(--vcs-success, #10b981);
        --_danger: var(--vcs-danger, #ef4444);
        --_add-bg: var(--vcs-add-bg, rgba(16, 185, 129, 0.14));
        --_add-fg: var(--vcs-add-fg, #6ee7b7);
        --_del-bg: var(--vcs-del-bg, rgba(239, 68, 68, 0.14));
        --_del-fg: var(--vcs-del-fg, #fca5a5);
        --_hunk-bg: var(--vcs-hunk-bg, rgba(14, 165, 233, 0.12));
        --_hunk-fg: var(--vcs-hunk-fg, #7dd3fc);
        --_radius: var(--vcs-radius, 14px);
        --_radius-sm: var(--vcs-radius-sm, 8px);
      }

      *, *::before, *::after { box-sizing: border-box; }

      button, input, select {
        font: inherit;
        color: inherit;
      }

      .panel {
        background: var(--_bg);
        backdrop-filter: blur(var(--_blur));
        -webkit-backdrop-filter: blur(var(--_blur));
        border: 1px solid var(--_border);
        border-radius: var(--_radius);
        overflow: hidden;
      }

      .header {
        display: flex;
        align-items: center;
        justify-content: space-between;
        gap: 0.75rem;
        padding: 0.75rem 1rem;
        border-bottom: 1px solid var(--_border);
        background: var(--_bg-elevated);
      }

      .title {
        font-size: 0.875rem;
        font-weight: 600;
        letter-spacing: 0.01em;
      }

      .badge {
        font-family: var(--_font-mono);
        font-size: 0.7rem;
        padding: 0.15rem 0.45rem;
        border-radius: 999px;
        border: 1px solid var(--_border);
        color: var(--_fg-muted);
      }

      .badge.add { color: var(--_add-fg); background: var(--_add-bg); border-color: transparent; }
      .badge.del { color: var(--_del-fg); background: var(--_del-bg); border-color: transparent; }
      .badge.branch { color: var(--_accent); background: var(--_accent-soft); border-color: transparent; }

      .btn {
        cursor: pointer;
        border: 1px solid var(--_border-strong);
        background: rgba(255, 255, 255, 0.04);
        border-radius: var(--_radius-sm);
        padding: 0.35rem 0.7rem;
        font-size: 0.78rem;
        font-weight: 500;
        transition: background 160ms ease, border-color 160ms ease, opacity 160ms ease;
      }

      .btn:hover:not(:disabled) {
        background: var(--_bg-hover);
        border-color: var(--_accent);
      }

      .btn.primary {
        background: var(--_accent-soft);
        border-color: var(--_accent);
        color: var(--_fg);
      }

      .btn:disabled {
        opacity: 0.5;
        cursor: not-allowed;
      }

      .empty, .error {
        padding: 1.25rem;
        font-size: 0.82rem;
        color: var(--_fg-muted);
        text-align: center;
      }

      .error { color: var(--_del-fg); }
    }
  `;

  function el(tag, className, text) {
    const node = document.createElement(tag);
    if (className) node.className = className;
    if (text !== undefined && text !== null) node.textContent = String(text);
    return node;
  }

  // -------------------------------------------------------------------------
  // <graft-vcs-rollback-btn>
  // -------------------------------------------------------------------------
  class GraftVcsRollbackBtn extends HTMLElement {
    static get observedAttributes() {
      return ['repo-path', 'target-commit', 'auto-backup', 'label', 'disabled'];
    }

    constructor() {
      super();
      this._internals = typeof this.attachInternals === 'function' ? this.attachInternals() : null;
      this.attachShadow({ mode: 'open' });
      this._busy = false;
      this._render();
    }

    attributeChangedCallback() {
      this._syncButton();
    }

    _setBusy(busy) {
      this._busy = busy;
      if (this._internals && this._internals.states) {
        if (busy) this._internals.states.add('busy');
        else this._internals.states.delete('busy');
      }
      this._syncButton();
    }

    _syncButton() {
      const btn = this.shadowRoot.querySelector('button');
      if (!btn) return;
      const disabled = this._busy || this.hasAttribute('disabled') || !this.getAttribute('target-commit');
      btn.disabled = disabled;
      btn.setAttribute('aria-busy', String(this._busy));
      btn.textContent = this._busy ? 'Rolling back…' : (this.getAttribute('label') || 'Rollback');
    }

    async triggerRollback() {
      const repoPath = this.getAttribute('repo-path') || '';
      const target = this.getAttribute('target-commit') || '';
      const createBackup = this.getAttribute('auto-backup') !== 'false';
      if (!repoPath || !target || this._busy) return;

      this._setBusy(true);
      try {
        const res = await getGraftClient().vcs.checkout(repoPath, target, createBackup);
        this.dispatchEvent(new CustomEvent('rollback-complete', {
          bubbles: true,
          composed: true,
          detail: { target, ...res }
        }));
      } catch (err) {
        this.dispatchEvent(new CustomEvent('rollback-error', {
          bubbles: true,
          composed: true,
          detail: { target, error: err instanceof Error ? err.message : String(err) }
        }));
      } finally {
        this._setBusy(false);
      }
    }

    _render() {
      this.shadowRoot.innerHTML = `<style>
        ${SHARED_STYLES}
        :host { display: inline-block; container-type: normal; }
        :host(:state(busy)) button { opacity: 0.65; }
      </style>`;
      const btn = el('button', 'btn primary', this.getAttribute('label') || 'Rollback');
      btn.type = 'button';
      btn.setAttribute('part', 'button');
      btn.addEventListener('click', () => this.triggerRollback());
      this.shadowRoot.appendChild(btn);
      this._syncButton();
    }
  }

  // -------------------------------------------------------------------------
  // <graft-vcs-timeline>
  // -------------------------------------------------------------------------
  class GraftVcsTimeline extends HTMLElement {
    static get observedAttributes() {
      return ['repo-path', 'branch', 'limit', 'selected-commit'];
    }

    constructor() {
      super();
      this.attachShadow({ mode: 'open' });
      this._commits = [];
      this._error = '';
      this._loading = false;
      this._buildSkeleton();
    }

    connectedCallback() {
      if (this.getAttribute('repo-path')) {
        this.refresh();
      }
    }

    attributeChangedCallback(name, oldVal, newVal) {
      if (oldVal === newVal) return;
      if (name === 'selected-commit') {
        this._renderList();
      } else if (this.isConnected && this.getAttribute('repo-path')) {
        this.refresh();
      }
    }

    set commits(list) {
      this._commits = Array.isArray(list) ? list : [];
      this._error = '';
      this._renderList();
    }

    get commits() {
      return this._commits;
    }

    async refresh() {
      const repoPath = this.getAttribute('repo-path') || '';
      if (!repoPath) return;
      const branch = this.getAttribute('branch') || undefined;
      const limit = parseInt(this.getAttribute('limit') || '50', 10) || 50;

      this._loading = true;
      this._error = '';
      this._renderList();

      try {
        this._commits = await getGraftClient().vcs.log(repoPath, { branch, limit });
      } catch (err) {
        this._error = err instanceof Error ? err.message : String(err);
      } finally {
        this._loading = false;
        this._renderList();
      }
    }

    _buildSkeleton() {
      this.shadowRoot.innerHTML = `<style>
        ${SHARED_STYLES}
        .list {
          display: flex;
          flex-direction: column;
          max-height: 460px;
          overflow-y: auto;
        }
        .commit {
          display: grid;
          grid-template-columns: 1fr auto;
          gap: 0.5rem;
          padding: 0.75rem 1rem;
          border-bottom: 1px solid var(--_border);
          cursor: pointer;
          transition: background 140ms ease;
        }
        .commit:last-child { border-bottom: none; }
        .commit:hover { background: var(--_bg-hover); }
        .commit.selected {
          background: var(--_accent-soft);
          box-shadow: inset 3px 0 0 var(--_accent);
        }
        .msg {
          font-size: 0.85rem;
          font-weight: 500;
          color: var(--_fg);
          margin-bottom: 0.25rem;
          word-break: break-word;
        }
        .meta {
          display: flex;
          flex-wrap: wrap;
          align-items: center;
          gap: 0.45rem;
          font-size: 0.72rem;
          color: var(--_fg-muted);
        }
        .hash {
          font-family: var(--_font-mono);
          color: var(--_fg-dim);
        }
        .actions {
          display: flex;
          align-items: center;
        }
        @container (max-width: 24rem) {
          .commit { grid-template-columns: 1fr; }
        }
      </style>`;

      const panel = el('section', 'panel');
      panel.setAttribute('part', 'panel');

      const header = el('div', 'header');
      header.setAttribute('part', 'header');
      const title = el('span', 'title', 'Snapshot Timeline');
      const right = el('div', '');
      right.style.display = 'flex';
      right.style.gap = '0.5rem';
      right.style.alignItems = 'center';

      this._countBadge = el('span', 'badge', '0');
      const refreshBtn = el('button', 'btn', 'Refresh');
      refreshBtn.type = 'button';
      refreshBtn.setAttribute('part', 'refresh-btn');
      refreshBtn.addEventListener('click', () => this.refresh());

      right.append(this._countBadge, refreshBtn);
      header.append(title, right);

      this._listEl = el('div', 'list');
      this._listEl.setAttribute('part', 'list');

      panel.append(header, this._listEl);
      this.shadowRoot.appendChild(panel);
      this._renderList();
    }

    _renderList() {
      if (!this._listEl) return;
      this._listEl.textContent = '';
      this._countBadge.textContent = String(this._commits.length);

      if (this._loading) {
        this._listEl.appendChild(el('div', 'empty', 'Loading snapshots…'));
        return;
      }
      if (this._error) {
        this._listEl.appendChild(el('div', 'error', this._error));
        return;
      }
      if (this._commits.length === 0) {
        this._listEl.appendChild(el('div', 'empty', 'No commits yet.'));
        return;
      }

      const selected = this.getAttribute('selected-commit') || '';
      for (const c of this._commits) {
        const row = el('div', 'commit' + (c.id === selected ? ' selected' : ''));
        row.setAttribute('part', 'commit');
        row.addEventListener('click', () => {
          this.setAttribute('selected-commit', c.id);
          this.dispatchEvent(new CustomEvent('commit-select', {
            bubbles: true,
            composed: true,
            detail: { commit: c }
          }));
        });

        const body = el('div');
        body.appendChild(el('div', 'msg', c.message || '(no message)'));

        const meta = el('div', 'meta');
        meta.appendChild(el('span', 'hash', (c.id || '').slice(0, 8)));
        if (c.branch) meta.appendChild(el('span', 'badge branch', c.branch));
        if (c.author) meta.appendChild(el('span', '', c.author));
        if (c.createdAtMs) meta.appendChild(el('span', '', formatRelativeTime(c.createdAtMs)));
        body.appendChild(meta);

        const actions = el('div', 'actions');
        const rollback = el('button', 'btn', 'Rollback');
        rollback.type = 'button';
        rollback.setAttribute('part', 'rollback-btn');
        rollback.addEventListener('click', (e) => {
          e.stopPropagation();
          this.dispatchEvent(new CustomEvent('rollback-request', {
            bubbles: true,
            composed: true,
            detail: { commit: c }
          }));
        });
        actions.appendChild(rollback);

        row.append(body, actions);
        this._listEl.appendChild(row);
      }
    }
  }

  // -------------------------------------------------------------------------
  // <graft-vcs-diff>
  // -------------------------------------------------------------------------
  class GraftVcsDiff extends HTMLElement {
    static get observedAttributes() {
      return ['repo-path', 'from-ref', 'to-ref', 'file-path'];
    }

    constructor() {
      super();
      this.attachShadow({ mode: 'open' });
      this._diff = '';
      this._stats = { filesChanged: 0, hunks: 0, additions: 0, deletions: 0 };
      this._error = '';
      this._loading = false;
      this._buildSkeleton();
    }

    connectedCallback() {
      if (this.getAttribute('repo-path') && this.getAttribute('from-ref')) {
        this.loadDiff();
      }
    }

    attributeChangedCallback(_name, oldVal, newVal) {
      if (oldVal === newVal) return;
      if (this.isConnected && this.getAttribute('repo-path') && this.getAttribute('from-ref')) {
        this.loadDiff();
      }
    }

    setDiffData(data) {
      this._diff = (data && data.diff) || '';
      this._stats = {
        filesChanged: (data && data.filesChanged) || 0,
        hunks: (data && data.hunks) || 0,
        additions: (data && data.additions) || 0,
        deletions: (data && data.deletions) || 0
      };
      this._error = '';
      this._renderDiff();
    }

    async loadDiff() {
      const repoPath = this.getAttribute('repo-path') || '';
      const fromRef = this.getAttribute('from-ref') || '';
      const toRef = this.getAttribute('to-ref') || 'WORKTREE';
      const filePath = this.getAttribute('file-path') || '';
      if (!repoPath || !fromRef) return;

      this._loading = true;
      this._error = '';
      this._renderDiff();

      try {
        const res = await getGraftClient().vcs.diff(repoPath, fromRef, toRef, filePath);
        this.setDiffData(res);
        this.dispatchEvent(new CustomEvent('diff-loaded', {
          bubbles: true,
          composed: true,
          detail: { ...this._stats, fromRef, toRef, filePath }
        }));
      } catch (err) {
        this._error = err instanceof Error ? err.message : String(err);
        this._renderDiff();
        this.dispatchEvent(new CustomEvent('diff-error', {
          bubbles: true,
          composed: true,
          detail: { error: this._error }
        }));
      } finally {
        this._loading = false;
      }
    }

    _buildSkeleton() {
      this.shadowRoot.innerHTML = `<style>
        ${SHARED_STYLES}
        .stats { display: flex; gap: 0.4rem; align-items: center; }
        .code {
          font-family: var(--_font-mono);
          font-size: 0.78rem;
          line-height: 1.55;
          max-height: 520px;
          overflow: auto;
          padding: 0.5rem 0;
        }
        .line {
          padding: 0 1rem;
          white-space: pre;
        }
        .line.add { background: var(--_add-bg); color: var(--_add-fg); }
        .line.del { background: var(--_del-bg); color: var(--_del-fg); }
        .line.hunk { background: var(--_hunk-bg); color: var(--_hunk-fg); font-weight: 500; }
        .line.hdr { color: var(--_fg-muted); font-weight: 600; }
        .line.ctx { color: var(--_fg); }
      </style>`;

      const panel = el('section', 'panel');
      panel.setAttribute('part', 'panel');

      const header = el('div', 'header');
      header.setAttribute('part', 'header');
      this._titleEl = el('span', 'title', 'Unified Diff');

      const stats = el('div', 'stats');
      this._addBadge = el('span', 'badge add', '+0');
      this._delBadge = el('span', 'badge del', '-0');
      this._hunkBadge = el('span', 'badge', '0 hunks');
      stats.append(this._addBadge, this._delBadge, this._hunkBadge);

      header.append(this._titleEl, stats);

      this._codeEl = el('div', 'code');
      this._codeEl.setAttribute('part', 'diff-body');

      panel.append(header, this._codeEl);
      this.shadowRoot.appendChild(panel);
      this._renderDiff();
    }

    _renderDiff() {
      if (!this._codeEl) return;
      this._codeEl.textContent = '';

      const fromShort = (this.getAttribute('from-ref') || '').slice(0, 8);
      const toShort = (this.getAttribute('to-ref') || 'WORKTREE').slice(0, 8);
      this._titleEl.textContent = fromShort ? `Diff ${fromShort} → ${toShort}` : 'Unified Diff';
      this._addBadge.textContent = `+${this._stats.additions}`;
      this._delBadge.textContent = `-${this._stats.deletions}`;
      this._hunkBadge.textContent = `${this._stats.hunks} hunks`;

      if (this._loading) {
        this._codeEl.appendChild(el('div', 'empty', 'Computing diff…'));
        return;
      }
      if (this._error) {
        this._codeEl.appendChild(el('div', 'error', this._error));
        return;
      }
      if (!this._diff) {
        this._codeEl.appendChild(el('div', 'empty', 'No changes between selected revisions.'));
        return;
      }

      const lines = this._diff.split('\n');
      const frag = document.createDocumentFragment();
      for (const line of lines) {
        let cls = 'ctx';
        if (line.startsWith('@@')) cls = 'hunk';
        else if (line.startsWith('+++') || line.startsWith('---') || line.startsWith('Binary files')) cls = 'hdr';
        else if (line.startsWith('+')) cls = 'add';
        else if (line.startsWith('-')) cls = 'del';
        const row = el('div', `line ${cls}`, line || ' ');
        row.setAttribute('part', 'diff-line');
        frag.appendChild(row);
      }
      this._codeEl.appendChild(frag);
    }
  }

  if (global.customElements) {
    if (!global.customElements.get('graft-vcs-rollback-btn')) {
      global.customElements.define('graft-vcs-rollback-btn', GraftVcsRollbackBtn);
    }
    if (!global.customElements.get('graft-vcs-timeline')) {
      global.customElements.define('graft-vcs-timeline', GraftVcsTimeline);
    }
    if (!global.customElements.get('graft-vcs-diff')) {
      global.customElements.define('graft-vcs-diff', GraftVcsDiff);
    }
  }

  global.GraftVcsUI = {
    GraftVcsTimeline,
    GraftVcsDiff,
    GraftVcsRollbackBtn
  };
})(typeof window !== 'undefined' ? window : globalThis);
