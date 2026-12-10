document.addEventListener('keydown', function (event) {
	if (event.key !== 'Enter' || event.isComposing || event.repeat ||
		event.altKey || event.ctrlKey || event.metaKey || event.shiftKey ||
		!event.target.matches('#items_table input[name="qty"], #items_table input[name="price"], #items_table input[name="Disc"], #items_table input[name="checkout_scan"]')) {
		return;
	}

	var action = event.target.name === 'checkout_scan'
		? '#items_table [name="ScanItem"]'
		: '#items_table [name="AddItem"], #items_table [name="EnterLine"], [data-sales-order-pilot] #items_table [name="UpdateItem"]';
	var addLine = document.querySelector(action);
	if (addLine && !addLine.disabled && addLine.form === event.target.form) {
		event.preventDefault();
		addLine.click();
	}
});
