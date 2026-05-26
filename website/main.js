/**
 * Graft Framework - Main Website Script
 * Handles interactivity, animations, and shared components.
 */

document.addEventListener('DOMContentLoaded', () => {
    initNavbar();
    initCopyToClipboard();
    initBackToTop();
    initTabs();
    initDocsSearch();
    initFeatureCardEffect();
    initDragHandles();
});

/**
 * Custom Titlebar Drag Handles
 * Automatically detects elements with .graft-drag-handle and reports their 
 * coordinates to the native host for hit-testing.
 */
function initDragHandles() {
    if (typeof graft === 'undefined') return;

    const updateRegions = () => {
        const handles = document.querySelectorAll('.graft-drag-handle');
        const regions = Array.from(handles).map(el => {
            const rect = el.getBoundingClientRect();
            return {
                x: Math.round(rect.left),
                y: Math.round(rect.top),
                width: Math.round(rect.width),
                height: Math.round(rect.height)
            };
        });
        graft.window.setDragRegions(regions);
    };

    // Initial update
    updateRegions();

    // Update on resize or DOM changes
    window.addEventListener('resize', updateRegions);
    const observer = new MutationObserver(updateRegions);
    observer.observe(document.body, { childList: true, subtree: true });
}

/**
 * Navbar scroll effect
 */
function initNavbar() {
    const navbar = document.getElementById('navbar');
    if (!navbar) return;

    window.addEventListener('scroll', () => {
        if (window.scrollY > 20) {
            navbar.classList.add('scrolled');
        } else {
            navbar.classList.remove('scrolled');
        }
    });
}

/**
 * Copy to clipboard for code blocks
 */
function initCopyToClipboard() {
    const codeBlocks = document.querySelectorAll('pre');
    
    codeBlocks.forEach(block => {
        // Skip if it's an output block or already has a copy button
        if (block.classList.contains('output-json') || block.querySelector('.copy-btn')) return;

        const copyBtn = document.createElement('button');
        copyBtn.className = 'copy-btn';
        copyBtn.innerHTML = `
            <svg width="16" height="16" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round">
                <rect x="9" y="9" width="13" height="13" rx="2" ry="2"></rect>
                <path d="M5 15H4a2 2 0 0 1-2-2V4a2 2 0 0 1 2-2h9a2 2 0 0 1 2 2v1"></path>
            </svg>
            <span>Copy</span>
        `;
        
        block.style.position = 'relative';
        block.appendChild(copyBtn);

        copyBtn.addEventListener('click', async () => {
            const code = block.querySelector('code').innerText;
            try {
                await navigator.clipboard.writeText(code);
                copyBtn.classList.add('copied');
                copyBtn.querySelector('span').innerText = 'Copied!';
                
                setTimeout(() => {
                    copyBtn.classList.remove('copied');
                    copyBtn.querySelector('span').innerText = 'Copy';
                }, 2000);
            } catch (err) {
                console.error('Failed to copy: ', err);
            }
        });
    });
}

/**
 * Back to Top button
 */
function initBackToTop() {
    const btn = document.createElement('button');
    btn.className = 'back-to-top';
    btn.innerHTML = `
        <svg width="24" height="24" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.5" stroke-linecap="round" stroke-linejoin="round">
            <polyline points="18 15 12 9 6 15"></polyline>
        </svg>
    `;
    document.body.appendChild(btn);

    window.addEventListener('scroll', () => {
        if (window.scrollY > 500) {
            btn.classList.add('visible');
        } else {
            btn.classList.remove('visible');
        }
    });

    btn.addEventListener('click', () => {
        window.scrollTo({
            top: 0,
            behavior: 'smooth'
        });
    });
}

/**
 * Documentation search filter
 */
function initDocsSearch() {
    const searchInput = document.getElementById('docs-search');
    if (!searchInput) return;

    const sidebarLinks = document.querySelectorAll('.docs-sidebar li');

    searchInput.addEventListener('input', (e) => {
        const query = e.target.value.toLowerCase();
        
        sidebarLinks.forEach(link => {
            const text = link.innerText.toLowerCase();
            if (text.includes(query)) {
                link.style.display = 'block';
            } else {
                link.style.display = 'none';
            }
        });

        // Hide section groups if all children are hidden
        document.querySelectorAll('.docs-sidebar ul').forEach(ul => {
            const hasVisibleItems = Array.from(ul.querySelectorAll('li')).some(li => li.style.display !== 'none');
            const heading = ul.previousElementSibling;
            if (heading && heading.tagName === 'H4') {
                heading.style.display = hasVisibleItems ? 'block' : 'none';
            }
        });
    });
}

/**
 * Tab functionality
 */
function initTabs() {
    document.querySelectorAll('.tabs').forEach(tabsContainer => {
        const tabs = tabsContainer.querySelectorAll('.tab-btn');
        const parent = tabsContainer.parentNode;
        const tabContents = parent.querySelectorAll('.tab-content');

        tabs.forEach(tab => {
            tab.addEventListener('click', () => {
                tabs.forEach(t => t.classList.remove('active'));
                tabContents.forEach(c => c.classList.remove('active'));
                
                tab.classList.add('active');
                const tabId = tab.dataset.tab;
                const targetContent = parent.querySelector(`#${tabId}`);
                if (targetContent) {
                    targetContent.classList.add('active');
                }
            });
        });
    });
}

/**
 * Feature card mouse effect
 */
function initFeatureCardEffect() {
    document.querySelectorAll('.feature-card').forEach(card => {
        card.addEventListener('mousemove', e => {
            const rect = card.getBoundingClientRect();
            const x = e.clientX - rect.left;
            const y = e.clientY - rect.top;
            card.style.setProperty('--mouse-x', `${x}px`);
            card.style.setProperty('--mouse-y', `${y}px`);
        });
    });
}
