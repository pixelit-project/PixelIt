const assert = require('node:assert/strict');
const { readFileSync } = require('node:fs');
const { join } = require('node:path');
const vm = require('node:vm');
const { test } = require('node:test');

test('Pixel Gallery and Flow Gallery share one read and the cached catalogue', async () => {
    const source = readFileSync(join(__dirname, '../src/utils/galleryCatalog.js'), 'utf8');
    const requests = [];
    const context = {
        fetch(url) {
            requests.push(url);
            return Promise.resolve({ ok: true, json: async () => [{ id: 405 }] });
        },
    };
    vm.runInNewContext(source.replace('export async function', 'async function') + '\nthis.load = loadGalleryCatalog;', context);
    const store = { state: { bmpsFromAPI: [] } };
    const api = 'https://example.test/api/';
    const [gallery, flow] = await Promise.all([context.load(store, api), context.load(store, api)]);
    assert.equal(gallery, flow);
    assert.equal(gallery, store.state.bmpsFromAPI);
    assert.equal(await context.load(store, api), gallery);
    assert.deepEqual(requests, ['https://example.test/api/GetBMPAll']);
    store.state.bmpsFromAPI = [];
    assert.notEqual(await context.load(store, api), gallery);
    assert.equal(requests.length, 2);
});
