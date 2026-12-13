'use strict';

const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const test = require('node:test');
const vm = require('node:vm');

const script = fs.readFileSync(path.join(__dirname, 'public/assets/js/site.js'), 'utf8');
const prefix = 'https://github.com/boydsoftprez/NereusSDR/releases/download/v2026.10.1/';

function updateDownloads(assets) {
  const source = { href: 'built-in-source', getAttribute: () => 'source.tar.gz',
    setAttribute(name, value) { this[name] = value; }, querySelector: () => null };
  const desktop = { href: 'built-in-desktop', getAttribute: () => 'macOS-intel.dmg',
    setAttribute(name, value) { this[name] = value; }, querySelector: () => null };
  const release = { tag: 'v2026.10.1', date: '2026-10-06T00:00:00Z',
    url: 'https://github.com/boydsoftprez/NereusSDR/releases/tag/v2026.10.1', assets };
  const document = {
    documentElement: { classList: { add() {} } },
    querySelector: () => null,
    querySelectorAll: (selector) => selector === '[data-asset]' ? [source, desktop] : [],
    getElementById: () => null,
  };
  vm.runInNewContext(script, {
    document, URL, navigator: { userAgent: '', platform: '' },
    window: { addEventListener() {} },
    sessionStorage: { getItem: () => JSON.stringify({ at: Date.now(), data: release }) },
  });
  return [source.href, desktop.href];
}

function asset(name, url = prefix + name) {
  return { n: name, u: url, s: 1000 };
}

const desktop = asset('NereusSDR-2026.10.1-macOS-intel.dmg');

test('the source link selects NereusSDR even when a dependency archive comes first', () => {
  assert.deepEqual(updateDownloads([
    asset('fftw-ubuntu-source.tar.gz'),
    asset('NereusSDR-2026.10.1-source.tar.gz'), desktop,
  ]), [prefix + 'NereusSDR-2026.10.1-source.tar.gz', desktop.u]);
});

test('a release with only a dependency source archive keeps all built-in downloads', () => {
  assert.deepEqual(updateDownloads([asset('fftw-ubuntu-source.tar.gz'), desktop]),
    ['built-in-source', 'built-in-desktop']);
});

test('a product asset pointing outside the repository keeps all built-in downloads', () => {
  assert.deepEqual(updateDownloads([
    asset('NereusSDR-2026.10.1-source.tar.gz', 'https://example.com/source.tar.gz'), desktop,
  ]), ['built-in-source', 'built-in-desktop']);
});

const home = fs.readFileSync(path.join(__dirname, 'public/index.html'), 'utf8');
const downloads = 'https://github.com/boydsoftprez/NereusSDR/releases/download/';
const baked = home.match(/data-release-version>(v[\d.]+)</)[1];
const core = ['arm64_trixie.deb', 'arm64.deb', 'amd64.deb'];
const next = 'v2099.1.0';

function simulatePage(tag, change = () => {}, markup = home) {
  const links = Array.from(markup.matchAll(/<a ([^>]*?)href="([^"]+)"/g))
    .filter(([, , url]) => url.startsWith(downloads))
    .map(([, attrs, href]) => ({
      href, suffix: attrs.match(/data-asset="([^"]+)"/)?.[1],
      getAttribute(name) { return name === 'data-asset' ? this.suffix : null; },
      setAttribute(name, value) { this[name] = value; },
      querySelector() { return null; },
    }));
  assert.equal(links.length, 12);
  const version = { textContent: baked };
  const assets = links.map(link => {
    const n = link.href.split('/').pop().replace(baked.slice(1), tag.slice(1));
    return asset(n, downloads + tag + '/' + n);
  });
  change(assets);
  const release = { tag, assets, url: 'https://github.com/boydsoftprez/NereusSDR/releases/tag/' + tag };
  const document = {
    documentElement: { classList: { add() {} } },
    querySelector(selector) {
      if (selector === '[data-release-version]') return version;
      if (selector === `a[href^="${downloads}"]:not([data-asset])`) {
        return links.find(link => !link.suffix) || null;
      }
      return null;
    },
    querySelectorAll(selector) {
      if (selector === '[data-asset]') return links.filter(link => link.suffix);
      if (selector === '[data-release-version]') return [version];
      return [];
    },
    getElementById: () => null,
  };
  vm.runInNewContext(script, {
    document, URL, navigator: { userAgent: '', platform: '' },
    window: { addEventListener() {} },
    sessionStorage: { getItem: () => JSON.stringify({ at: Date.now(), data: release }) },
  });
  return { tag: version.textContent, urls: links.map(link => link.href) };
}

test('the real home page moves all twelve downloads together, including three Core packages', () => {
  const updated = simulatePage(next);
  assert.equal(updated.tag, next);
  assert.equal(updated.urls.filter(url => url.startsWith(downloads + next + '/')).length, 12);
  for (const suffix of core) {
    assert.ok(updated.urls.includes(downloads + next + '/nereusd_' + next.slice(1) + '_' + suffix));
  }
});

test('a cached earlier release cannot downgrade a freshly deployed page', () => {
  assert.deepEqual(simulatePage('v2025.12.9'), simulatePage(baked));
});

test('any missing Core package keeps all built-in links and the version label', () => {
  for (const suffix of core) {
    const result = simulatePage(next, assets => {
      const index = assets.findIndex(a => a.n.endsWith('_' + suffix));
      assert.notEqual(index, -1);
      assets.splice(index, 1);
    });
    assert.deepEqual(result, simulatePage(baked));
  }
});

test('a correct filename under the wrong release tag keeps the whole baked set', () => {
  const result = simulatePage(next, assets => {
    assets[0].u = assets[0].u.replace('/' + next + '/', '/' + baked + '/');
  });
  assert.deepEqual(result, simulatePage(baked));
});

test('older HTML with unmarked Core links keeps the complete built-in set during a deploy', () => {
  const oldPage = home.replace(/ data-asset="[^"]+\.deb"/g, '');
  assert.notEqual(oldPage, home);
  assert.deepEqual(simulatePage(next, undefined, oldPage), simulatePage(baked));
});
