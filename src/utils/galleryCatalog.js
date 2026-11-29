const pendingCatalogs = new WeakMap();

export async function loadGalleryCatalog(store, baseURL) {
    const cached = store.state.bmpsFromAPI;
    if (cached.length || Object.isFrozen(cached)) return cached;

    let pending = pendingCatalogs.get(store);
    if (!pending) {
        pending = fetch(`${baseURL.replace(/\/$/, '')}/GetBMPAll`)
            .then(response => {
                if (!response.ok) throw new Error(`HTTP ${response.status}`);
                return response.json();
            })
            .then(bitmaps => {
                // The catalogue is read-only. Avoid observing every bitmap field in Vue.
                const catalog = Object.freeze(bitmaps.map(bitmap => Object.freeze(bitmap)));
                store.state.bmpsFromAPI = catalog;
                return catalog;
            })
            .finally(() => pendingCatalogs.delete(store));
        pendingCatalogs.set(store, pending);
    }
    return pending;
}
