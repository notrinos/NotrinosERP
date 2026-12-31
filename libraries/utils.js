/**********************************************************************
	Copyright (C) NotrinosERP.
	Released under the terms of the GNU General Public License, GPL,
	as published by the Free Software Foundation, either version 3
	of the License, or (at your option) any later version.
	This program is distributed in the hope that it will be useful,
	but WITHOUT ANY WARRANTY; without even the implied warranty of
	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
	See the License here <http://www.gnu.org/licenses/gpl-3.0.html>.
***********************************************************************/
function set_mark(img) {
	var box = document.getElementById('ajaxmark');
	var statusBox = document.getElementById('modern-ajax-status');
	var appShell = document.getElementById('modern-app-shell');
	var state = '';

	if (img) {
		if (img.indexOf('progressbar') !== -1)
			state = 'progress';
		else if (img.indexOf('warning') !== -1)
			state = 'warning';
		else
			state = 'spinner';
	}

	if(box) {
		if(img) box.src = user.theme+'images/'+ img;
		box.style.visibility = img ? 'visible' : 'hidden';
		box.setAttribute('data-ajax-image', img || '');
	}

	if (statusBox) {
		statusBox.className = 'modern-ajax-status' + (img ? ' is-visible' : '');
		statusBox.setAttribute('data-kind', state);
		statusBox.setAttribute('aria-hidden', img ? 'false' : 'true');
	}

	if (appShell) {
		if (img) {
			appShell.classList.add('is-ajax-busy');
			appShell.setAttribute('data-ajax-kind', state);
		} else {
			appShell.classList.remove('is-ajax-busy');
			appShell.removeAttribute('data-ajax-kind');
		}
	}
}

function disp_msg(msg, cl) {
	var box = document.getElementById('msgbox');
	box.innerHTML= "<div class='"+(cl || 'err_msg')+"'>"+ msg+'</div>';
	// box.style.display = msg=='' ? 'none':'block';
	if (msg!='') window.scrollTo(0,element_pos(box).y-10);
}

//
//	JsHttpRequest class extensions.
//
// Main functions for asynchronus form submitions
// 	Trigger is the source of request and can have following forms:
// 	- input object - all form values are also submited
//  - arbitrary string - POST var trigger with value 1 is added to request;
//		if form parameter exists also form values are submited, otherwise
//		request is directed to current location
//
// Buttons that were pressed and wait for the answer. The same button is not sent again before the answer is there.
JsHttpRequest.pressed = {};
JsHttpRequest.pressedKey = function(trigger) {
	return trigger && trigger.type == 'submit' && trigger.name ? trigger.name + '=' + trigger.value : '';
};
// The second press of a double click, or of a button that still waits for its answer.
JsHttpRequest.isRepeated = function(button, ev) {
	return !!(ev && ev.detail > 1) || JsHttpRequest.pressed[JsHttpRequest.pressedKey(button)] === true;
};

// A button that the page moves or redraws while the mouse is held gets no click from the browser. It is pressed here instead.
JsHttpRequest.held = null;
JsHttpRequest.submitButton = function(element) {
	var button = element && element.closest ? element.closest('button, input[type=submit]') : null;
	return button && button.type == 'submit' && button.name ? button : null;
};
document.addEventListener('mousedown', function(ev) {
	var button = ev.button === 0 ? JsHttpRequest.submitButton(ev.target) : null;
	JsHttpRequest.held = button ? {button: button, key: JsHttpRequest.pressedKey(button), x: ev.clientX, y: ev.clientY} : null;
}, true);
document.addEventListener('click', function(ev) {
	var button = JsHttpRequest.submitButton(ev.target);
	if (button && JsHttpRequest.held && JsHttpRequest.pressedKey(button) === JsHttpRequest.held.key)
		JsHttpRequest.held = null;
}, true);
document.addEventListener('mouseup', function(ev) {
	var held = JsHttpRequest.held;
	// Who moves the pointer away before the release does not want to press the button.
	if (!held || Math.abs(ev.clientX - held.x) > 5 || Math.abs(ev.clientY - held.y) > 5) {
		JsHttpRequest.held = null;
		return;
	}
	setTimeout(function() {
		if (JsHttpRequest.held !== held)
			return;
		JsHttpRequest.held = null;
		var buttons = document.querySelectorAll('button[name], input[type=submit][name]');
		for (var i = 0; i < buttons.length; i++)
			if (JsHttpRequest.pressedKey(buttons[i]) === held.key) {
				buttons[i].click();
				return;
			}
	}, 0);
}, true);

JsHttpRequest.request= function(trigger, form, tout) {
	var pressed = JsHttpRequest.pressedKey(trigger);
	if (pressed) {
		if (JsHttpRequest.pressed[pressed] === true)
			return;
		JsHttpRequest.pressed[pressed] = true;
	}
	// if (trigger.type=='submit' && !validate(trigger)) return false;
	tout = tout || 10000;	// default timeout value
	document.getElementById('msgbox').innerHTML='';
	set_mark(tout>10000 ? 'progressbar.gif' : 'ajax-loader.gif');
	if (window.requestAnimationFrame)
		window.requestAnimationFrame(function() {
			JsHttpRequest._request(trigger, form, tout, 0);
		});
	else
		setTimeout(function() {
			JsHttpRequest._request(trigger, form, tout, 0);
		}, 0);
};

JsHttpRequest._request = function(trigger, form, tout, retry) {
	if (trigger.tagName=='A') {
		var content = {};
		var upload = 0;
		var url = trigger.href;
		if (trigger.id)
			content[trigger.id] = 1;
		// Include CSRF token for POST requests made from anchor links
		var _csrfTokenEl = document.querySelector('input[name="_token"]');
		if (_csrfTokenEl) content['_token'] = _csrfTokenEl.value;
	}
	else {
		var submitObj = typeof(trigger) == "string" ?
		document.getElementsByName(trigger)[0] : trigger;

		form = form || (submitObj && submitObj.form);

		var upload = form && form.enctype=='multipart/form-data';

		var url = form ? form.getAttribute('action') :
		  window.location.toString();

		var content = this.formInputs(trigger, form, upload);

		if (!form)
			url = url.substring(0, url.indexOf('?'));

		if (!submitObj) {
			content[trigger] = 1;
		}
		// Include CSRF token for POST requests; guards against missing _token
		// inside the form (e.g. after Ajax DOM updates).
		if (!content['_token']) {
			var _csrfTokenEl = document.querySelector('input[name="_token"]');
			if (_csrfTokenEl) content['_token'] = _csrfTokenEl.value;
		}
	}
	// this is to avoid caching problems
	content['_random'] = Math.random()*1234567;

	var tcheck = setTimeout(
		function() {
			for(var id in JsHttpRequest.PENDING)  {
				var call = JsHttpRequest.PENDING[id];
				if (call != false) {
				if (call._ldObj.xr) // needed for gecko
					call._ldObj.xr.onreadystatechange = function(){};
					call.abort(); // why this doesn't kill request in firebug?
					// call._ldObj.xr.abort();
					delete JsHttpRequest.PENDING[id];
				}
			}
			if (!retry)
				JsHttpRequest.pressed = {};
			set_mark(retry ? 'ajax-loader2.gif':'warning.png' );
			if (!retry)
				disp_msg('Request failed or timed out. Please retry.', 'err_msg');
			if(retry)
				JsHttpRequest._request(trigger, form, tout, retry-1);
		},
	tout );

	JsHttpRequest.query(
		(upload ? "form." : "")+"POST "+url, // force form loader
		content,
		// Function is called when an answer arrives.
		function(result, errors) {
			delete JsHttpRequest.pressed[JsHttpRequest.pressedKey(trigger)];
			// Write the answer.
			var newwin = 0;
			var typing = null; // field the user is typing in while the answer arrives
			if (result) {
				for(var i in result ) {
					atom = result[i];
					cmd = atom['n'];
					property = atom['p'];
					type = atom['c'];
					id = atom['t'];
					data = atom['data'];
					// debug(cmd+':'+property+':'+type+':'+id);
					// seek element by id if there is no elemnt with given name
					objElement = document.getElementsByName(id)[0] || document.getElementById(id);
					if(cmd=='as') {
						eval("objElement.setAttribute('"+property+"','"+data+"');");
					}
					else if(cmd=='up') {
						// if(!objElement) alert('No element "'+id+'"');
						if(objElement) {
							if (objElement.tagName == 'INPUT' || objElement.tagName == 'TEXTAREA')
								objElement.value = data;
							else {
								var typed = JsHttpRequest.typedSince(objElement, content);
								objElement.innerHTML = data; // selector, div, span etc
								typing = JsHttpRequest.keepTyped(objElement, typed, content) || typing;
							}
						}
					}
					else if(cmd=='di') { // disable/enable element
						objElement.disabled = data;
					}
					else if(cmd=='fc') { // set focus
						_focus = data;
					}
					else if(cmd=='js') {	// evaluate js code
						__isGecko ? eval(data) : setTimeout(function(){eval(data);}, 200); // timeout required by IE7/8
					}
					else if(cmd=='rd') {	// client-side redirection
						window.location = data;
					}
					else if(cmd=='pu') {	// pop-up
						newwin = 1;
						window.open(data,'REP_WINDOW','toolbar=no,scrollbars=yes,resizable=yes,menubar=no');
					}
					else {
						errors = errors+'<br>Unknown ajax function: '+cmd;
					}
				}
				if(tcheck)
					JsHttpRequest.clearTimeout(tcheck);
				// Write errors to the debug div.
				document.getElementById('msgbox').innerHTML = errors;
				set_mark();

				Behaviour.apply();
				bindFormFieldLabels();
				var invalidField = updateFormFieldErrors(form);

				if (errors.length>0 && !invalidField)
					window.scrollTo(0,0);
				//document.getElementById('msgbox').scrollI/ntoView(true);
				// Restore focus if we've just lost focus because of DOM element refresh
				if(!newwin) {
					if (typing && !invalidField && document.body.contains(typing.field)) {
						typing.field.focus();
						typing.field.setSelectionRange(typing.start, typing.end);
					}
					else
						setFocus(invalidField || undefined);
				}
			}
			else {
				if(tcheck)
					JsHttpRequest.clearTimeout(tcheck);
				set_mark('warning.png');
				disp_msg((errors && errors.length) ? errors : 'Request failed. Please retry.', 'err_msg');
			}
		},
		false  // do not disable caching
	);
};
// Text fields of a region that the user changed after the request was sent.
JsHttpRequest.typedSince = function(region, sent) {
	var typed = [];
	var fields = region.querySelectorAll('textarea[name], input[type=text][name]');
	for (var i = 0; i < fields.length; i++) {
		var field = fields[i];
		if (typeof(sent[field.name]) == 'string' && field.value !== sent[field.name])
			typed.push({name: field.name, value: field.value, active: field === document.activeElement,
				start: field.selectionStart, end: field.selectionEnd});
	}
	return typed;
};
// Put that text back into the redrawn region, unless the answer gave the field another value. Returns the active field.
JsHttpRequest.keepTyped = function(region, typed, sent) {
	var typing = null;
	var fields = typed.length ? region.querySelectorAll('textarea[name], input[type=text][name]') : [];
	for (var i = 0; i < fields.length; i++)
		for (var j = 0; j < typed.length; j++)
			if (fields[i].name === typed[j].name && fields[i].value === sent[typed[j].name]) {
				fields[i].value = typed[j].value;
				if (typed[j].active)
					typing = {field: fields[i], start: typed[j].start, end: typed[j].end};
			}
	return typing;
};
// collect all form input values plus inp trigger value
JsHttpRequest.formInputs = function(inp, objForm, upload) {
	var submitObj = inp;
	var q = {};

	if (typeof(inp) == "string")
		submitObj = document.getElementsByName(inp)[0]||inp;

	objForm = objForm || (submitObj && submitObj.form);

	if (objForm) {
		var formElements = objForm.elements;
		for( var i=0; i < formElements.length; i++) {
			var el = formElements[i];
			var name = el.name;
			if (!el.name) continue;
			if(upload) { // for form containing file inputs collect all
				// form elements and add value of trigger submit button
				// (internally form is submitted via form.submit() not button click())
				if (submitObj.type=='submit' && el==submitObj) {
					q[name] =  el.value;
					continue;
				}
			}
			if (el.type )
				if((el.type == 'radio' && el.checked == false) || (el.type == 'submit' && (!submitObj || el.name!=submitObj.name)))
					continue;
			if (el.disabled && el.disabled == true)
				continue;
			if (name) {
				if(el.type=='select-multiple') {
					name = name.substr(0,name.length-2);
					q[name] = new Array;
					for (var j = 0; j < el.length; j++) {
						s = name.substring(0, name.length-2);
						if (el.options[j].selected == true)
							q[name].push(el.options[j].value);
					}
				}
				else
					if (el.type=='file')
						q[name] = el;
					else {
						if (el.type == 'checkbox') {
							if (name.substr(name.length-2) == '[]') {
								var checkboxName = name.substr(0, name.length-2);
								if (!q[checkboxName])
									q[checkboxName] = new Array;
								if (el.checked == true)
									q[checkboxName].push(el.value);
							}
							else
								q[name] = (el.checked == true);
						}
						else
							q[name] = el.value;
					}
			}
		}
	}
	return q;
};
//
//	User price formatting
//
// Check the original entry before the blur handler can turn invalid text into zero.
function validAmountEntry(value) {
	const parts = value.trim().replace(/^[+-]/, '').split(user.ds);
	if (parts.length > 2 || (parts.length === 2 && !/^\d*$/.test(parts[1])))
		return false;
	const groups = user.ts ? parts[0].split(user.ts) : [parts[0]];
	if (groups.length > 1)
		return /^\d{1,3}$/.test(groups[0]) && groups.slice(1).every(group => /^\d{3}$/.test(group));
	return /^\d+$/.test(parts[0]) || (!parts[0] && !!parts[1]);
}

function price_format(post, num, dec, label, color) {
	var el = label ? document.getElementById(post) : document.getElementsByName(post)[0];
	// Only protect a field being formatted from its own input. Leave calculated outputs alone.
	if (!label && el && /\bamount\b/.test(el.className) && el.getAttribute('_last_val') == num
		&& el.value.trim() && !validAmountEntry(el.value) && get_amount(el) === num)
		return;
	//num = num.toString().replace(/\$|\,/g,'');
	if(isNaN(num))
		num = "0";
	sign = (num == (num = Math.abs(num)));
	var max = dec=='max';
	if(max) dec = num==0 ? 2 : 15 - Math.floor(Math.log(Math.abs(num)));
	if(dec<0) dec = 2;
	decsize = Math.pow(10, dec);
	num = Math.floor(num*decsize+0.50000000001);
	cents = num%decsize;
	num = Math.floor(num/decsize).toString();
	for( i=cents.toString().length; i<dec; i++){
		cents = "0"+cents;
	}
	if (max) // strip trailing 0
		cents = cents.toString().replace(/0+$/,'');
	for (var i = 0; i < Math.floor((num.length-(1+i))/3); i++)
		num = num.substring(0,num.length - (4*i+3)) + user.ts + num.substring(num.length-(4*i+3));
	num = ((sign)?'':'-') + num;
	if(dec!=0 && (!max || cents!=0))
		num = num + user.ds + cents;
	if(label)
		el.innerHTML = num;
	else
		el.value = num;
	if(color)
		el.style.color = (sign) ? '' : '#FF0000';
}

function get_amount(doc, label) {
	if(label)
		var val = document.getElementById(doc).innerHTML;
	else
		var val = typeof(doc) == "string" ? document.getElementsByName(doc)[0].value : doc.value;

	val = val.replace(new RegExp('\\'+user.ts, 'g'),'');
	val = +val.replace(new RegExp('\\'+user.ds, 'g'),'.');
	return isNaN(val) ? 0 : val;
}

function goBack(deep) {
	if (window.opener)
		window.close();
	else
		window.history.go(deep || -1);
}

let nextFormFieldId = 0;
const formFieldErrors = new Map();

/** Find a labelable control by its posted name, preferring the relevant form or row. */
function findFormField(name, scope, visibleOnly) {
	const controls = [...document.getElementsByName(name), ...document.getElementsByName(name + '[]'),
		document.getElementById(name)];
	return controls.find(control => control && scope.contains(control)
		&& control.matches('input:not([type="hidden"]), textarea, select')
		&& (!visibleOnly || (!control.disabled && visibleFormField(control).getClientRects().length)));
}

/** Return the keyboard target for a native field or its enhanced select. */
function visibleFormField(control) {
	const widget = control.nextElementSibling;
	return widget?.matches('.select2-container') ? widget.querySelector('.select2-selection[role="combobox"]') || control : control;
}

/** Allocate IDs only for controls and labels that need an association. */
function formFieldId(element) {
	if (!element.id) {
		let id;
		do { id = 'form-field-' + (++nextFormFieldId); }
		while (document.getElementById(id));
		element.id = id;
	}
	return element.id;
}

/** Keep the visible label attached when a legacy form or select is replaced by Ajax. */
function bindFormFieldLabels() {
	for (const label of document.querySelectorAll('label[data-label-field]')) {
		const name = label.dataset.labelField;
		const form = label.closest('form') || document;
		const row = label.closest('.filter-field, .form-group, tr') || form;
		const control = findFormField(name, row) || findFormField(name, form);
		if (!control) continue;
		const id = formFieldId(control);
		const uniqueTarget = document.getElementById(id) === control;
		if (uniqueTarget) label.htmlFor = id;
		const target = visibleFormField(control);
		if (target !== control || !uniqueTarget) {
			const ids = (target.getAttribute('aria-labelledby') || '').split(/\s+/)
				.filter(id => id && (!id.startsWith('form-field-') || document.getElementById(id)));
			const labelId = formFieldId(label);
			if (!ids.includes(labelId)) target.setAttribute('aria-labelledby', [labelId, ...ids].join(' '));
		}
	}
}

/** Present the server's current validation messages beside their controls and preserve other descriptions. */
function updateFormFieldErrors(form) {
	for (const [control, {message, invalid}] of formFieldErrors) {
		message.remove();
		if (control.getAttribute('aria-invalid') === 'true') {
			if (invalid === null) control.removeAttribute('aria-invalid');
			else control.setAttribute('aria-invalid', invalid);
		}
		const ids = (control.getAttribute('aria-describedby') || '').split(/\s+/)
			.filter(id => id && id !== message.id);
		if (ids.length) control.setAttribute('aria-describedby', ids.join(' '));
		else control.removeAttribute('aria-describedby');
	}
	formFieldErrors.clear();
	const seenAlerts = new Set();
	for (const alert of document.querySelectorAll('#msgbox > .alert')) {
		if (!alert.querySelector('[data-error-field]')) continue;
		if (seenAlerts.has(alert.innerHTML)) alert.remove();
		else seenAlerts.add(alert.innerHTML);
	}
	const seenMessages = new Set();
	let firstField;
	for (const error of document.querySelectorAll('#msgbox [data-error-field]')) {
		const messageKey = JSON.stringify([error.dataset.errorField, error.textContent]);
		if (seenMessages.has(messageKey)) continue;
		seenMessages.add(messageKey);
		const control = findFormField(error.dataset.errorField, form?.isConnected ? form : document, true);
		if (!control) continue;
		const target = visibleFormField(control);
		if (formFieldErrors.has(target)) {
			formFieldErrors.get(target).message.append(' ', error.textContent);
			continue;
		}
		const anchor = control.closest('.list_container, .form-input-affix, label') || control;
		const message = document.createElement('span');
		message.className = 'field-error';
		message.textContent = error.textContent;
		anchor.after(message);
		for (const field of new Set([control, target])) {
			const describedBy = field.getAttribute('aria-describedby');
			formFieldErrors.set(field, {message, invalid: field.getAttribute('aria-invalid')});
			field.setAttribute('aria-invalid', 'true');
			field.setAttribute('aria-describedby', [describedBy, formFieldId(message)].filter(Boolean).join(' '));
		}
		firstField ||= target;
	}
	return firstField;
}

function setFocus(name, byId) {
	var el = null;
	if(typeof(name)=='object')
		el = name;
	else {
		if(!name) { // page load/ajax update
			if (_focus)
				name = _focus;	// last focus set in onfocus handlers
			else
				if (document.forms.length) {	// no current focus (first page display) -  set it from from last form
					var cur = document.getElementsByName('_focus')[document.forms.length-1];
					if(cur) name = cur.value;
				}
		}
		if (name)
			if(byId || !(el = document.getElementsByName(name)[0]))
				el = document.getElementById(name);
	}
	if (el != null && el.focus) {
	// The timeout is needed to prevent unpredictable behaviour on IE & Gecko.
	// Using tmp var prevents crash on IE5

		var tmp = function() {
			el.focus();
			if (el.select)
				el.select();
		};
		setTimeout(tmp, 0);
	}
}
/*
	Find closest element in neighbourhood and set focus.
	dir is arrow keycode.
*/
function move_focus(dir, e0, neighbours) {
	var p0 = element_pos(e0);
	var t;
	var l=0;
	for(var i=0; i<neighbours.length; i++) {
		var e = neighbours[i];
		var p = element_pos(e);
		if (p!=null && (e.className=='menu_option' || e.className=='printlink' || e.className == 'repclass_link' || e.className == 'repopts_link')) {
			if (((dir==40) && (p.y>p0.y)) || (dir==38 && (p.y<p0.y)) || ((dir==37) && (p.x<p0.x)) || ((dir==39 && (p.x>p0.x)))) {
				var l1 = (p.y-p0.y)*(p.y-p0.y)+(p.x-p0.x)*(p.x-p0.x);
				if ((l1<l) || (l==0))
					l = l1; t = e;
			}
		}
	}
	if (t)
		setFocus(t);
	return t;
}

var __isGecko = navigator.userAgent.match(/gecko/i); // i.e. Gecko or KHTML, like Gecko ;)
//returns the absolute position of some element within document
function element_pos(e) {
	var res = new Object();
		res.x = 0; res.y = 0;
	if (e !== null) {
		res.x = e.offsetLeft;
		res.y = e.offsetTop;
		var offsetParent = e.offsetParent;
		var parentNode = e.parentNode;

		while (offsetParent !== null && offsetParent.style.display != 'none') {
			res.x += offsetParent.offsetLeft;
			res.y += offsetParent.offsetTop;
			// the second case is for IE6/7 in some doctypes
			if (offsetParent != document.body && offsetParent != document.documentElement) {
				res.x -= offsetParent.scrollLeft;
				res.y -= offsetParent.scrollTop;
			}
			//next lines are necessary to support FireFox problem with offsetParent
			if (__isGecko) {
				while (offsetParent != parentNode && parentNode !== null) {
					res.x -= parentNode.scrollLeft;
					res.y -= parentNode.scrollTop;

					parentNode = parentNode.parentNode;
				}
			}
			parentNode = offsetParent.parentNode;
			offsetParent = offsetParent.offsetParent;
		}
	}
	// parentNode has style.display set to none
	if (parentNode != document.documentElement) return null;
	return res;
}

function string_contains(haystack, needle) {
	var words = haystack.split(' ');
	return words.indexOf(needle) > -1;
}
