import { isObject } from './screenDesigner';

const storageKey = 'pixelit-screen-designer-v1';

export function persistScreenDesigner(store) {
    const draft = store.state.screenDesigner;
    try {
        const stored = JSON.parse(window.localStorage.getItem(storageKey));
        if (isObject(stored) && isObject(stored.screen)) {
            draft.screen = stored.screen;
            draft.format = stored.format === 'websocket' ? 'websocket' : 'screen';
            if ('duration' in stored) draft.duration = stored.duration;
            draft.envelope = isObject(stored.envelope) ? stored.envelope : null;
        }
    } catch (error) {
        if (!(error instanceof SyntaxError)) draft.storageError = true;
    }

    let timer = null;
    function save() {
        clearTimeout(timer);
        timer = null;
        const { screen, duration, format, envelope } = draft;
        try {
            window.localStorage.setItem(storageKey, JSON.stringify({ screen, duration, format, envelope }));
            draft.storageError = false;
        } catch (error) {
            draft.storageError = true;
        }
    }

    store.watch(
        ({ screenDesigner: { screen, duration, format, envelope } }) => [screen, duration, format, envelope],
        () => {
            clearTimeout(timer);
            timer = setTimeout(save, 250);
        },
        { sync: true, deep: true },
    );
    window.addEventListener('pagehide', () => {
        if (timer !== null) save();
    });
}
