const filters = document.querySelector('.filters');
const rows = [...document.querySelectorAll('.catalog tbody tr')];
const search = filters.querySelector('input');
const set = filters.querySelector('#set');
const change = filters.querySelector('#change');
function update() {
  let count = 0;
  const query = search.value.toLowerCase().trim();
  for (const row of rows) {
    const match = change.value === 'different' ? row.dataset.change !== 'same' :
      !change.value || change.value === row.dataset.change;
    row.hidden = !match || (set.value && set.value !== row.dataset.set) ||
      !row.textContent.toLowerCase().includes(query);
    if (!row.hidden) count++;
  }
  filters.querySelector('output').value = `${count} of ${rows.length}`;
}
filters.hidden = false;
filters.addEventListener('input', update);
window.addEventListener('pageshow', update);
update();
