import assert from 'node:assert/strict';
import worker from './src/worker.mjs';

const env = {PACKAGES: {get: async key => ({body: key})}};
const get = (query, method = 'GET') => worker.fetch(
  new Request('https://bsd3.sh/api/releases' + query, {method}), env);
assert.equal(await (await get('')).text(), 'releases.json');
assert.equal(await (await get('?major=15')).text(), 'releases.json');
assert.equal(await (await get('?major=16')).text(), 'releases-16.json');
assert.equal((await get('?major=17')).status, 400);
assert.equal((await get('?major=16', 'POST')).status, 405);
assert.equal(await (await get('?major=16', 'HEAD')).text(), '');

assert.equal((await get('?major=16', 'DELETE')).status, 405);
assert.equal(await (await worker.fetch(new Request('https://bsd3.sh/api/releases'), {
  PACKAGES: {get: async () => null},
})).text(), '{"release":null}');

const elements = new Map();
class Element {
  children = [];
  append(child) { this.children.push(child); }
  replaceChildren() { this.children = []; }
  get text() { return [this.textContent, ...this.children.map(c => c.text)].join(' '); }
}
globalThis.document = {
  createElement: () => new Element(),
  querySelector(id) {
    if (!elements.has(id)) elements.set(id, new Element());
    return elements.get(id);
  },
};
const release = major => ({
  abi: `FreeBSD:${major}:amd64`, snapshot: 'a'.repeat(40) + '-1',
  base: major === '16' ? '16.0-CURRENT' : '15.2-RELEASE', keySha256: 'b'.repeat(64),
});
globalThis.fetch = async path => Response.json({release: release(path.slice(-2))});
await import('./public/assets/releases.mjs');
for (const major of ['15', '16']) {
  const details = elements.get(`#release-${major}-details`);
  const {abi} = release(major);
  assert.ok(details.text.includes(`test "$(pkg config ABI)" = '${abi}' &&`));
  assert.ok(details.text.includes(`https://pkg.bsd3.sh/${abi}/`));
}
globalThis.fetch = async () => Response.json({release: release('15')});
await import('./public/assets/releases.mjs?wrong-abi');
assert.match(elements.get('#release-16-message').text, /unavailable/);
