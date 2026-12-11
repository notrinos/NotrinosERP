/* The form remains native. The island sends a session-only snapshot and displays its status. */
(() => {
    const htmx = window.htmx;
    if (!htmx) return;
    htmx.config.allowEval = false;
    htmx.config.allowScriptTags = false;
    htmx.config.historyCacheSize = 0;
    htmx.config.timeout = 15000;

    document.addEventListener('alpine:init', () => {
        Alpine.data('sessionEntryDraft', () => ({
            status: '',

            init() {
                const mount = () => {
                    if (this.$root.isConnected) this.mountDraft();
                };
                if (document.readyState === 'loading') {
                    document.addEventListener('DOMContentLoaded', mount, { once: true });
                } else {
                    mount();
                }
            },

            mountDraft() {
                const root = this.$root;
                const form = root.closest('form') || root.querySelector('form');
                if (!form) return;
                const fields = new Set(root.dataset.draftFields.split(' '));
                const enterFields = new Set(root.dataset.enterFields.split(' '));
                const isDraftField = name => fields.has(name) || (fields.has('amount*') && /^amount[0-9]+$/.test(name));
                const setStatus = name => { this.status = root.dataset['draft' + name]; };
                const lifecycle = new AbortController();
                const listener = { signal: lifecycle.signal };
                const busy = () => document.getElementById('modern-app-shell')?.classList.contains('is-ajax-busy');
                let revision = root.dataset.draftRevision;
                let timer;
                let pending = false;
                let changed = false;
                let stale = false;

                this.stop = () => {
                    clearTimeout(timer);
                    lifecycle.abort();
                };
                const address = new URL(location.href);
                address.searchParams.set('ResumeEntry', root.dataset.draftKey);
                history.replaceState(history.state, '', address);

                function schedule() {
                    clearTimeout(timer);
                    if (stale || !changed) return;
                    timer = setTimeout(() => {
                        if (!root.isConnected) return;
                        if (busy() || pending) {
                            schedule();
                            return;
                        }
                        const names = [...fields, '_token', '_entry_draft_key'];
                        const values = Object.fromEntries([...new FormData(form)].filter(([name]) =>
                            names.includes(name) || isDraftField(name)));
                        for (const control of form.querySelectorAll('input[type=checkbox][name]')) {
                            if (isDraftField(control.name) && !control.checked) values[control.name] = '0';
                        }
                        // htmx also reads the ancestor form for POST. Send only the draft fields.
                        root.setAttribute('hx-params', Object.keys(values).join(','));
                        changed = false;
                        pending = true;
                        setStatus('Saving');
                        htmx.ajax('POST', form.action, {
                            source: root,
                            target: root,
                            swap: 'none',
                            values,
                            headers: { 'X-Entry-Draft': 'save', 'X-Entry-Draft-Revision': revision }
                        }).catch(() => {
                            if (pending) {
                                pending = false;
                                setStatus('Failed');
                                schedule();
                            }
                        });
                    }, 450);
                }

                function fieldChanged(event) {
                    if (!isDraftField(event.target.name)) return;
                    changed = true;
                    schedule();
                }
                root.addEventListener('input', fieldChanged, listener);
                root.addEventListener('change', fieldChanged, listener);
                root.addEventListener('click', event => {
                    const link = event.target.closest('a[name]');
                    if (fields.has('amount*') && /^(?:Alloc|DeAll)[0-9]+$/.test(link?.name)) {
                        changed = true;
                        schedule();
                    }
                }, listener);

                root.addEventListener('keydown', event => {
                    if (event.key !== 'Enter' || event.defaultPrevented || event.isComposing || !enterFields.has(event.target.name)
                        || event.target.type !== 'text') return;
                    const controls = [...form.elements];
                    const next = controls.slice(controls.indexOf(event.target) + 1).find(control =>
                        (control.type === 'text' || control.type === 'textarea') && control.name
                        && !control.disabled && !control.readOnly && control.getClientRects().length);
                    if (!next) return;
                    event.preventDefault();
                    event.stopPropagation();
                    next.focus();
                }, { ...listener, capture: true });

                root.addEventListener('htmx:afterRequest', event => {
                    if (!pending || event.detail.elt !== root) return;
                    pending = false;
                    const xhr = event.detail.xhr;
                    const next = xhr.getResponseHeader('X-Entry-Draft-Revision');
                    if (xhr.status === 204 && next) {
                        revision = next;
                        setStatus('Saved');
                    } else {
                        stale = xhr.status === 409;
                        setStatus(stale ? 'Stale' : xhr.status === 422 ? 'Invalid' : 'Failed');
                    }
                    schedule();
                }, listener);
            },

            destroy() {
                this.stop?.();
            }
        }));
    });
})();
