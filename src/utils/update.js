const firmwareFilename = /^firmware_v.+_(ESP(?:32C3|32|8266)_.+)\.bin$/i;

export function firmwareWarning(file, hardware, kind) {
    if (!file || !/\.bin$/i.test(file.name) || !file.size) return 'Select a non-empty .bin file.';
    if (/\.full-upgrade\.bin$/i.test(file.name)) return 'Full-upgrade images are for flashing via USB. Select the regular firmware .bin for this update.';
    const match = file.name.match(firmwareFilename);
    if (kind === 'filesystem' && match) return 'This is a firmware image, not a filesystem image.';
    if (!hardware) return 'Hardware could not be detected. Verify that this file is intended for your PixelIt.';
    if (match && match[1] !== hardware) return `File hardware: ${match[1]}. Connected PixelIt: ${hardware}.`;
    if (!match) return 'Hardware compatibility cannot be determined from this filename. Verify the file before continuing.';
    return '';
}

export function releaseAsset(release, hardware) {
    if (!release || !hardware || !Array.isArray(release.fwdownloads)) return null;
    return release.fwdownloads.find(asset => {
        if (!asset || typeof asset.fileName !== 'string' || typeof asset.downloadURL !== 'string') return false;
        const match = asset.fileName.match(firmwareFilename);
        return match && match[1] === hardware && /^https:\/\/github\.com\/pixelit-project\/PixelIt\/releases\/download\//i.test(asset.downloadURL);
    }) || null;
}

export function isNewVersionAvailable(local, git){
    return compareVersions(local, git) == -1
}

// 0 if a = b
// 1 if a > b
// -1 if a < b
const compareVersions = ((prep, l, i, r) => (a, b) =>{
    a = prep(a);
    b = prep(b);
    l = Math.max(a.length, b.length);
    i = 0;
    r = i;
    while (!r && i < l)
        //convert into integer, uncluding undefined values
      r = ~~a[i] - ~~b[i++];

    return r < 0 ? -1 : (r ? 1 : 0);
})(t => ("" + t)
    // treat non-numerical characters as lower version
    // replacing them with a negative number based on charcode of first character
  .replace(/[^\d.]+/g, c => "." + (c.replace(/[\W_]+/, "").toUpperCase().charCodeAt(0) - 65536) + ".")
    // remove trailing "." and "0" if followed by non-numerical characters (1.0.0b);
  .replace(/(?:\.0+)*(\.-\d+(?:\.\d+)?)\.*$/g, "$1")
    // return array
  .split("."));
