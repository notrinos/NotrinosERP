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
function focus_alloc(i) {
	save_focus(i);
	i.setAttribute('_last', get_amount(i.name));
}

/** Receipt amount that the user typed. It is still right when the page is redrawn under the typing. */
var typed_receipt = null;

/** Keep the cashier's entered receipt unchanged while distributing it across invoices. */
function receipt_amount_entered() {
	var marker = document.getElementsByName('receipt_amount_entered')[0];
	return marker && marker.value === '1';
}

function blur_alloc(i) {
	var change = get_amount(i.name);
		
	if (i.name != 'amount' && i.name != 'charge' && i.name != 'discount')
		change = Math.min(change, get_amount('maxval'+i.name.substr(6), 1))

	price_format(i.name, change, user.pdec);
	if (i.name == 'amount' && typed_receipt !== null)
		typed_receipt = get_amount('amount');
	if (i.name != 'amount' && i.name != 'charge' && !receipt_amount_entered()) {
		if (change<0) change = 0;
		change = change-i.getAttribute('_last');
		if (i.name == 'discount')
			change = -change;

		var total = get_amount('amount')+change;
		price_format('amount', total, user.pdec, 0);
	}
}

function allocate_all(doc) {
	var amount = get_amount('amount'+doc);
	var unallocated = get_amount('un_allocated'+doc);
	var total = get_amount('amount');
	var left = 0;
	total -=  (amount-unallocated);
	left -= (amount-unallocated);
	amount = unallocated;
	if(left<0) {
		total  += left;
		amount += left;
		left = 0;
	}
	price_format('amount'+doc, amount, user.pdec);
	if (!receipt_amount_entered())
		price_format('amount', total, user.pdec);
}

function allocate_none(doc) {
	var amount = get_amount('amount'+doc);
	var total = get_amount('amount');
	price_format('amount'+doc, 0, user.pdec);
	if (!receipt_amount_entered())
		price_format('amount', total-amount, user.pdec);
}

var allocations = {
	'.amount': function(e) {
		if (e.name === 'amount' && e.form && e.form.elements.receipt_amount_entered) {
			// The answer to an earlier choice can redraw the field with the typed amount in it.
			if (typed_receipt !== null && e.value !== '' && get_amount('amount') === typed_receipt)
				e.form.elements.receipt_amount_entered.value = '1';
			else
				typed_receipt = null;
			e.oninput = function() {
				typed_receipt = this.value === '' ? null : get_amount('amount');
				this.form.elements.receipt_amount_entered.value = '1';
			};
		}
		if(e.name == 'allocated_amount' || e.name == 'bank_amount') {
			e.onblur = function() {
				var dec = this.getAttribute("dec");
				price_format(this.name, get_amount(this.name), dec);
			};
		}
		else {
			e.onblur = function() {
				blur_alloc(this);
			};
			e.onfocus = function() {
				focus_alloc(this);
			};
		}
	}
}

Behaviour.register(allocations);
