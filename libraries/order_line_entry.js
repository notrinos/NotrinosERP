document.addEventListener('keydown', function (event) {
	if (event.key !== 'Enter' || event.isComposing || event.repeat ||
		event.altKey || event.ctrlKey || event.metaKey || event.shiftKey ||
		!event.target.matches('#items_table input[name="qty"], #items_table input[name="price"], #items_table input[name="Disc"]')) {
		return;
	}

	var addLine = document.querySelector('#items_table [name="AddItem"], #items_table [name="EnterLine"]');
	if (addLine && !addLine.disabled && addLine.form === event.target.form) {
		event.preventDefault();
		addLine.click();
	}
});
