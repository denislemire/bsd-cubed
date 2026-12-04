const state = document.querySelector('#release-state');
const details = document.querySelector('#release-details');

function addElement(parent, tag, content, className) {
  const element = document.createElement(tag);
  if (content) element.textContent = content;
  if (className) element.className = className;
  parent.append(element);
  return element;
}

function renderRelease(release) {
  if (!/^[a-f\d]{40}-[1-9]\d*$/.test(release.snapshot) ||
      !/^[a-f\d]{64}$/.test(release.keySha256) ||
      !/^FreeBSD:15:amd64$/.test(release.abi) ||
      typeof release.base !== 'string') {
    throw new Error('Unrecognized release manifest');
  }
  const baseURL = `https://pkg.bsd3.sh/FreeBSD:15:amd64/gnome51/snapshots/${release.snapshot}`;
  state.textContent = 'Signed snapshot';
  details.replaceChildren();

  const specs = addElement(details, 'dl', '', 'release-specs');
  for (const [label, value] of [
    ['Build base', release.base],
    ['Snapshot', release.snapshot],
    ['Public key SHA-256', release.keySha256],
  ]) {
    const row = addElement(specs, 'div');
    addElement(row, 'dt', label);
    addElement(row, 'dd', value);
  }

  addElement(details, 'p', 'On your trial boot environment, fetch and verify the signing key, then place the key and repository configuration at the paths shown below. Run these commands as root.');
  const code = addElement(addElement(details, 'pre'), 'code');
  code.textContent = [
    'work=$(mktemp -d) &&',
    `  fetch -o "$work/bsd3.pub" ${baseURL}/bsd3.pub &&`,
    `  test "$(sha256 -q "$work/bsd3.pub")" = "${release.keySha256}" &&`,
    `  fetch -o "$work/BSD3.conf" ${baseURL}/BSD3.conf &&`,
    '  mkdir -p /usr/local/etc/pkg/repos /usr/local/etc/pkg/keys &&',
    '  install -m 0444 "$work/bsd3.pub" /usr/local/etc/pkg/keys/bsd3.pub &&',
    '  install -m 0444 "$work/BSD3.conf" /usr/local/etc/pkg/repos/BSD3.conf &&',
    '  pkg update -r BSD3 &&',
    '  pkg install -n bsd3-gnome51-desktop gdm',
  ].join('\n');

  const links = addElement(details, 'div', '', 'release-links');
  for (const [label, file] of [
    ['Repository configuration', 'BSD3.conf'],
    ['Public signing key', 'bsd3.pub'],
    ['Build provenance', 'provenance.txt'],
    ['Source index', 'sources.json'],
    ['Package SHA-256 checksums', 'SHA256SUMS'],
  ]) {
    const link = addElement(links, 'a', label);
    link.href = `${baseURL}/${file}`;
  }
}

try {
  const response = await fetch('/api/releases', { headers: { Accept: 'application/json' } });
  if (!response.ok) throw new Error('Release service unavailable');
  const { release } = await response.json();
  if (release) renderRelease(release);
} catch {
  const message = document.querySelector('#release-message') ?? addElement(details, 'p');
  message.textContent = 'Release information is temporarily unavailable. Try again shortly.';
}
