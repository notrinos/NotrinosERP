/* Sales owns the draft and every line value. Alpine owns only the request status. */
(() => {
    const htmx = window.htmx;
    if (htmx) {
        htmx.config.allowEval = false;
        htmx.config.allowScriptTags = false;
        htmx.config.historyCacheSize = 0;
        htmx.config.timeout = 15000;
    }

    document.addEventListener('alpine:init', () => {
        Alpine.data('salesOrderEditor', () => ({
            status: '',

            init() {
                if (!htmx) return;
                const mount = () => {
                    if (this.$root.isConnected) this.mountEditor();
                };
                if (document.readyState === 'loading') {
                    document.addEventListener('DOMContentLoaded', mount, { once: true });
                } else {
                    mount();
                }
            },

            mountEditor() {
                const root = this.$root;
                const editor = () => root.querySelector('#sales-order-editor');
                const form = () => editor()?.querySelector('form');
                if (!form()) return;
                const setStatus = name => { this.status = root.dataset[name]; };
                const lineAction = /^(AddItem|UpdateItem|CancelItemChanges|(?:Edit|Delete)[0-9]+)$/;
                const draftFields = new Set([
                    'ref', 'Comments', 'cust_ref', 'deliver_to', 'delivery_address', 'phone', 'OrderDate', 'delivery_date',
                    'freight_cost', 'prep_amount', 'customer_id', 'branch_id', 'sales_type', 'salesman_code', 'Location',
                    'ship_via', 'payment', 'dimension_id', 'dimension2_id', '_classification_unassigned_1',
                    '_classification_unassigned_2', 'agreement_id'
                ]);
                let revision = editor().dataset.orderRevision;
                let pending;
                let draftTimer;
                let dirty = false;
                let blocked = false;
                const lifecycle = new AbortController();
                this.stop = () => {
                    clearTimeout(draftTimer);
                    lifecycle.abort();
                };

                // Reload the open cart without revisiting the New Order or Modify Order initializer.
                const resume = new URL(root.dataset.resume, location.href);
                const application = new URLSearchParams(location.search).get('sel_app');
                if (application) resume.searchParams.set('sel_app', application);
                history.replaceState(history.state, '', resume);

                function saveLater() {
                    clearTimeout(draftTimer);
                    draftTimer = setTimeout(() => {
                        if (!dirty || blocked || !root.isConnected) return;
                        if (pending || document.getElementById('modern-app-shell')?.classList.contains('is-ajax-busy')) {
                            saveLater();
                            return;
                        }
                        send('SaveDraft');
                    }, 450);
                }

                function finish(request, saved = false) {
                    if (pending !== request) return;
                    pending = undefined;
                    request.form.inert = false;
                    root.removeAttribute('aria-busy');
                    if (dirty && !blocked) saveLater();
                    if (request.submitter) {
                        // Use the normal click validation and approval path only on the original form.
                        if (saved && request.form === form() && request.submitter.form === request.form
                            && !request.submitter.disabled && root.isConnected) {
                            request.submitter.click();
                        } else {
                            if (saved) setStatus('stale');
                            root.querySelector('[role="status"]').scrollIntoView({ block: 'nearest' });
                        }
                    }
                }

                function fail(request, message) {
                    blocked = true;
                    setStatus(message);
                    finish(request);
                }

                function send(action) {
                    const orderForm = form();
                    if (!orderForm) return;
                    clearTimeout(draftTimer);
                    dirty = false;
                    const request = { action, form: orderForm, swapped: false, rejected: false };
                    pending = request;
                    root.setAttribute('aria-busy', 'true');
                    setStatus('saving');
                    const sent = htmx.ajax('POST', orderForm.action, {
                        source: orderForm,
                        target: editor(),
                        select: '#sales-order-editor',
                        swap: 'outerHTML settle:0ms',
                        headers: { 'X-Sales-Order-Editor': action, 'X-Sales-Order-Revision': revision }
                    });
                    if (action !== 'SaveDraft' && pending === request) orderForm.inert = true;
                    const requireResult = () => {
                        if (pending === request && root.isConnected) fail(request, 'failed');
                    };
                    sent.then(requireResult, requireResult);
                }

                function draftChanged(event) {
                    if (event.target.closest('form') === form() && draftFields.has(event.target.name)) {
                        dirty = true;
                        saveLater();
                    }
                }
                root.addEventListener('input', draftChanged);
                root.addEventListener('change', draftChanged);

                root.addEventListener('click', event => {
                    const action = event.target.closest('button[type="submit"], input[type="submit"]');
                    if (!action || !action.form || action.form !== form()) return;
                    if (!pending && !blocked && !lineAction.test(action.name)) {
                        clearTimeout(draftTimer);
                        return;
                    }
                    event.preventDefault();
                    event.stopImmediatePropagation();
                    if (action.name === 'ProcessOrder' && blocked) {
                        root.querySelector('[role="status"]').scrollIntoView({ block: 'nearest' });
                        return;
                    }
                    if (action.name === 'ProcessOrder' && pending?.action === 'SaveDraft' && event.detail <= 1) {
                        // A completed click (including keyboard activation) belongs to this save only.
                        pending.submitter = action;
                        pending.form.inert = true;
                        return;
                    }
                    if (blocked || pending || document.getElementById('modern-app-shell')?.classList.contains('is-ajax-busy')) return;
                    if (validate(action)) send(action.name);
                }, true);

                root.addEventListener('submit', event => {
                    if (pending || blocked) event.preventDefault();
                }, true);
                root.addEventListener('beforeinput', event => {
                    if (pending && pending.action !== 'SaveDraft') event.preventDefault();
                }, true);

                root.addEventListener('htmx:beforeSwap', event => {
                    const request = pending;
                    if (!request) return;
                    const detail = event.detail;
                    const nextRevision = detail.xhr.getResponseHeader('X-Sales-Order-Revision');
                    detail.shouldSwap = false;
                    if (!detail.isError && nextRevision) {
                        revision = nextRevision;
                        if (request.action === 'SaveDraft') return;
                        const response = new DOMParser().parseFromString(detail.serverResponse, 'text/html');
                        const returnedEditor = response.getElementById('sales-order-editor');
                        const returnedMessages = response.getElementById('msgbox');
                        if (!returnedEditor || returnedEditor.dataset.orderRevision !== revision || !returnedMessages) return;
                        htmx.swap(document.getElementById('msgbox'), returnedMessages.innerHTML, { swapStyle: 'innerHTML' });
                        request.rejected = Boolean(returnedMessages.querySelector('.alert.danger'));
                        request.swapped = !request.rejected;
                        detail.shouldSwap = request.swapped;
                    }
                });

                root.addEventListener('htmx:afterSwap', () => {
                    if (!pending?.swapped) return;
                    Behaviour.apply();
                    bindFormFieldLabels();
                    const currentForm = form();
                    const previousCoupon = pending.form.elements.coupon_code;
                    if (previousCoupon && currentForm.elements.coupon_code) {
                        currentForm.elements.coupon_code.value = previousCoupon.value;
                    }
                    const invalid = updateFormFieldErrors(currentForm);
                    if (['AddItem', 'UpdateItem'].includes(pending.action) || pending.action.startsWith('Delete')) {
                        _validate._modified = 1;
                    }
                    setFocus(invalid || currentForm.elements._focus?.value || '_stock_id_edit');
                });

                document.body.addEventListener('htmx:afterRequest', event => {
                    const request = pending;
                    if (request?.action === 'SaveDraft' && event.detail.elt !== request.form) return;
                    if (request?.action === 'SaveDraft' && event.detail.xhr.status === 422 && root.contains(event.detail.elt)) {
                        setStatus('invalid');
                        finish(request);
                        return;
                    }
                    if (!request || event.detail.xhr.getResponseHeader('X-Sales-Order-Revision') !== revision) {
                        if (request && root.contains(event.detail.elt)) {
                            fail(request, event.detail.xhr.status === 409 ? 'stale' : 'failed');
                        }
                        return;
                    }
                    if (request.rejected) {
                        setFocus(updateFormFieldErrors(form()));
                        setStatus('invalid');
                    } else if (request.swapped || (request.action === 'SaveDraft' && event.detail.xhr.status === 204)) {
                        setStatus('saved');
                    } else {
                        fail(request, 'failed');
                        return;
                    }
                    finish(request, true);
                }, { signal: lifecycle.signal });

                window.addEventListener('beforeunload', event => {
                    if (dirty || pending) {
                        event.preventDefault();
                        event.returnValue = '';
                    }
                }, { signal: lifecycle.signal });
            },

            destroy() {
                this.stop?.();
            }
        }));
    });
})();
