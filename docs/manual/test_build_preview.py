"""Integration coverage for preview and website publication of authored Markdown."""
import hashlib
from html.parser import HTMLParser
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest
import xml.etree.ElementTree as ET
from urllib.parse import unquote, urlsplit

ROOT = Path(__file__).resolve().parents[2]
RENDERER = ROOT / 'docs/manual/build_preview.py'


class Page(HTMLParser):
    def __init__(self, text):
        super().__init__()
        self.links = []
        self.images = []
        self.ids = set()
        self.styles = []
        self.canonical = []
        self.inline_css = False
        self.icons = []
        self.feed(text)

    def handle_starttag(self, tag, attrs):
        attrs = dict(attrs)
        self.inline_css |= tag == 'style' or 'style' in attrs
        if 'id' in attrs:
            self.ids.add(attrs['id'])
        if tag == 'a':
            self.links.append(attrs.get('href', ''))
        if tag == 'img':
            self.images.append(attrs['src'])
        if tag == 'link':
            target = attrs.get('href')
            if attrs.get('rel') == 'stylesheet':
                self.styles.append(target)
            if attrs.get('rel') == 'canonical':
                self.canonical.append(target)
            if attrs.get('rel') == 'icon':
                self.icons.append(target)


def render(script, output, website=False):
    return subprocess.run([sys.executable, str(script), '--output', str(output)]
                          + (['--website'] if website else []),
                          capture_output=True, text=True)


class RendererTest(unittest.TestCase):
    def test_website_publishes_sources_assets_and_resolved_links(self):
        with tempfile.TemporaryDirectory() as directory:
            output = Path(directory)
            sentinel = output / 'index.html'
            sentinel.write_text('Existing home')
            result = render(RENDERER, output, website=True)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertEqual(sentinel.read_text(), 'Existing home')
            pages = {p.relative_to(output).as_posix(): Page(p.read_text())
                     for folder in ('manual', 'guides', 'roundtable')
                     for p in (output / folder).glob('*.html')}
            expected = {'manual/index.html'} | {
                'manual/'+p.stem+'.html' for p in (ROOT / 'docs/manual').glob('[0-9][0-9]-*.md')
            } | {'guides/'+name+'.html' for name in (
                'install-core-sbc', 'tx-eq-cfc', 'recordings-and-spectrum-recorder', 'upgrading-to-2026.10.0', 'upgrading-to-2026.10.1', 'upgrading-to-2026.10.2', 'upgrading-to-2026.11.0', 'upgrading-to-2026.12.0', 'upgrading-to-2026.12.1', 'upgrading-to-2026.12.2', 'upgrading-to-2026.12.3', 'contributing-with-ai', 'remote-access')} | {'roundtable/api.html'}
            self.assertEqual(set(pages), expected)
            self.assertEqual(len(pages), 37)
            site = ROOT / 'website/public'
            sitemap = ET.parse(site / 'sitemap.xml')
            listed = [el.text for el in sitemap.iter('{http://www.sitemaps.org/schemas/sitemap/0.9}loc')]
            self.assertCountEqual(
                [url for url in listed if urlsplit(url).path.startswith(('/manual/', '/guides/', '/roundtable/'))],
                ['https://nereussdr.com/' + ('manual/' if name == 'manual/index.html' else name)
                 for name in pages])
            version = '2026.12.3'
            current = f'/guides/upgrading-to-{version}.html'
            index = (output / 'manual/index.html').read_text()
            self.assertIn(f'This manual covers NereusSDR {version}.', index)
            self.assertIn(f'<a href="{current}">{version} upgrade guide</a>', index)
            # Validate the currently visible and pending operator links,
            # including section links which change when a heading changes.
            home = Page((site / 'index.html').read_text().replace('{{VERSION}}', version))
            self.assertIn(current, home.links)
            for link in home.links:
                parsed = urlsplit(link)
                if parsed.netloc or not parsed.path.startswith(('/manual/', '/guides/')):
                    continue
                route = parsed.path.lstrip('/') + ('index.html' if parsed.path.endswith('/') else '')
                self.assertIn(route, pages, link)
                if parsed.fragment:
                    self.assertIn(unquote(parsed.fragment), pages[route].ids, link)
            for route, page in pages.items():
                self.assertIn(f'User manual<br>NereusSDR {version}', (output / route).read_text(), route)
                self.assertEqual(page.canonical, ['https://nereussdr.com/' + route])
                self.assertEqual(page.styles, ['/assets/css/site.css', '/manual/manual.css'])
                self.assertIn('/favicon.ico', page.icons)
                self.assertFalse(page.inline_css)
                self.assertIn('/', page.links)
                for target in page.links + page.images:
                    parsed = urlsplit(target)
                    if parsed.scheme or parsed.netloc or parsed.path == '/':
                        continue
                    path = (output / parsed.path.lstrip('/') if parsed.path.startswith('/')
                            else output / Path(route).parent / unquote(parsed.path))
                    if not parsed.path:
                        path = output / route
                    if parsed.path.startswith('/assets/'):
                        # Site assets, such as guide screenshots, ship in website/public, not from the renderer.
                        path = ROOT / 'website/public' / parsed.path.lstrip('/')
                        self.assertTrue(path.exists(), (route, target))
                        continue
                    self.assertTrue(path.exists(), (route, target))
                    relative = path.relative_to(output).as_posix()
                    if parsed.fragment and relative in pages:
                        self.assertIn(unquote(parsed.fragment), pages[relative].ids, (route, target))
            upgrade = pages['guides/upgrading-to-2026.10.0.html']
            self.assertEqual(upgrade.links.count('/#core'), 2)
            self.assertIn('/#download', upgrade.links)
            self.assertIn('/guides/install-core-sbc.html', upgrade.links)
            self.assertIn('/guides/tx-eq-cfc.html', upgrade.links)
            latest = pages[current.lstrip('/')]
            self.assertIn('/guides/upgrading-to-2026.12.2.html', latest.links)
            self.assertIn('/manual/17-hardware-antennas-calibration.html#calibrate-pa-gain-into-a-dummy-load', latest.links)
            self.assertIn('/manual/13-receiver-dsp.html#apf-for-cw-reception', latest.links)
            maintenance = pages['guides/upgrading-to-2026.12.1.html']
            self.assertIn('/guides/upgrading-to-2026.12.0.html', maintenance.links)
            self.assertIn('/guides/install-core-sbc.html', maintenance.links)
            self.assertIn('/manual/09-tools.html#try-the-hf-auto-meter-on-the-desktop', maintenance.links)
            self.assertIn('/manual/17-hardware-antennas-calibration.html#send-band-data-to-a-usb-adapter',
                          maintenance.links)
            self.assertIn('https://github.com/boydsoftprez/NereusSDR/blob/main/docs/architecture/2026-09-23-rendezvous-v1.md',
                          pages['guides/remote-access.html'].links)
            self.assertFalse((output / 'manual/site.css').exists())
            manifest_path = output / 'manual/source-map.json'
            manifest = json.loads(manifest_path.read_text())
            self.assertEqual(len(manifest['pages']), 37)
            for kind in ('pages', 'images', 'downloads'):
                for entry in manifest[kind]:
                    original = ROOT / entry['source']
                    copied = output / entry['output']
                    self.assertEqual(entry['sha256'], hashlib.sha256(original.read_bytes()).hexdigest())
                    self.assertTrue(copied.exists())
                    self.assertEqual(entry['output_sha256'], hashlib.sha256(copied.read_bytes()).hexdigest())
                    if kind != 'pages' and entry['source'] != 'docs/manual/images/capture-provenance.json':
                        self.assertEqual(copied.read_bytes(), original.read_bytes())
            originals = {p.relative_to(ROOT).as_posix() for p in (ROOT / 'docs/manual/images').rglob('*') if p.is_file()}
            self.assertEqual({entry['source'] for entry in manifest['images']}, originals)
            fixtures = ROOT / 'roundtable/conformance/v1'
            published = output / 'roundtable/conformance/v1'
            want = {p.relative_to(fixtures).as_posix(): p.read_bytes() for p in fixtures.rglob('*') if p.is_file()}
            got = {p.relative_to(published).as_posix(): p.read_bytes() for p in published.rglob('*') if p.is_file()}
            self.assertEqual(got, want)
            before = manifest_path.read_bytes()
            self.assertEqual(render(RENDERER, output, website=True).returncode, 0)
            self.assertEqual(before, manifest_path.read_bytes())

    def test_public_provenance_retains_capture_metadata_without_private_origins(self):
        source = ROOT / 'docs/manual/images/capture-provenance.json'
        original_bytes = source.read_bytes()
        original = json.loads(original_bytes)
        with tempfile.TemporaryDirectory() as directory:
            output = Path(directory)
            result = render(RENDERER, output, website=True)
            self.assertEqual(result.returncode, 0, result.stderr)
            public_bytes = (output / 'manual/images/capture-provenance.json').read_bytes()
            public = json.loads(public_bytes)
            self.assertFalse(b'/Users/' in public_bytes, 'Public provenance contains a private capture origin')
            self.assertNotIn(str(ROOT).encode(), public_bytes)
            self.assertIn('preserved originals', public['source_paths'])
            self.assertIn('full capture origin remains in repository provenance', public['source_paths'])
            self.assertEqual(len(public['captures']), len(original['captures']))
            for before, after in zip(original['captures'], public['captures']):
                self.assertEqual(after['source'], 'docs/manual/images/' + before['file'])
                self.assertTrue((ROOT / after['source']).is_file())
                self.assertEqual({key: value for key, value in after.items() if key != 'source'},
                                 {key: value for key, value in before.items() if key != 'source'})
            self.assertEqual({key: value for key, value in public.items() if key not in ('captures', 'source_paths')},
                             {key: value for key, value in original.items() if key != 'captures'})
            self.assertEqual(source.read_bytes(), original_bytes)
            manifest = json.loads((output / 'manual/source-map.json').read_text())
            entry = next(entry for entry in manifest['images'] if entry['source'] == source.relative_to(ROOT).as_posix())
            self.assertEqual(entry['sha256'], hashlib.sha256(original_bytes).hexdigest())
            self.assertEqual(entry['output_sha256'], hashlib.sha256(public_bytes).hexdigest())
            preview = output / 'preview'
            result = render(RENDERER, preview)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertEqual((preview / 'images/capture-provenance.json').read_bytes(), original_bytes)

    def fixture(self, directory):
        root = Path(directory) / 'repo'
        manual = root / 'docs/manual'
        manual.mkdir(parents=True)
        shutil.copyfile(RENDERER, manual / 'build_preview.py')
        (manual / 'images').mkdir()
        (manual / 'images/picture.png').write_bytes(b'unchanged image bytes')
        (manual / 'authoring.md').write_text('# Contributor\n')
        (manual / 'README.md').write_text('# Manual\n\n## Intro\n\n[guide](../guides/tx-eq-cfc.md?q=1#settings)\n[contributor](authoring.md)\n![image](images/picture.png)\n')
        (manual / '01-start.md').write_text('# Start\n\n## Start here\n\n[here](#start-here)\n')
        guides = root / 'docs/guides'
        guides.mkdir()
        for name in ('install-core-sbc', 'tx-eq-cfc', 'recordings-and-spectrum-recorder', 'upgrading-to-2026.10.0', 'upgrading-to-2026.10.1', 'upgrading-to-2026.10.2', 'upgrading-to-2026.11.0', 'upgrading-to-2026.12.0', 'upgrading-to-2026.12.1', 'upgrading-to-2026.12.2', 'upgrading-to-2026.12.3', 'contributing-with-ai'):
            (guides / (name + '.md')).write_text('# Guide\n\n## Settings\n\n[manual](../manual/01-start.md?view=full#start-here)\n[notes](../manual/authoring.md)\n[code](../../src/?raw=1#part)\n[external](https://example.com/test.md?q=1#part)\n![image](../manual/images/picture.png)\n')
        (root / 'rendezvous').mkdir()
        (root / 'rendezvous/README.md').write_text('# Remote\n')
        (root / 'docs/architecture').mkdir()
        (root / 'docs/architecture/2026-10-23-roundtable-v1.md').write_text('# Roundtable\n\n[manifest](../../roundtable/conformance/v1/manifest.json)\n')
        (root / 'roundtable/conformance/v1').mkdir(parents=True)
        (root / 'roundtable/conformance/v1/manifest.json').write_text('{}\n')
        (root / 'src').mkdir()
        return manual / 'build_preview.py'

    def test_cross_directory_fragments_queries_downloads_and_missing_targets(self):
        with tempfile.TemporaryDirectory() as directory:
            script = self.fixture(directory)
            output = Path(directory) / 'site'
            stale = output / 'roundtable/conformance/v1/removed.json'
            stale.parent.mkdir(parents=True)
            stale.write_text('{}')
            result = render(script, output, website=True)
            self.assertEqual(result.returncode, 0, result.stderr)
            api = Page((output / 'roundtable/api.html').read_text())
            self.assertIn('/roundtable/conformance/v1/manifest.json', api.links)
            self.assertEqual((output / 'roundtable/conformance/v1/manifest.json').read_bytes(), b'{}\n')
            self.assertFalse(stale.exists())
            manual = Page((output / 'manual/index.html').read_text())
            guide = Page((output / 'guides/tx-eq-cfc.html').read_text())
            # The API page is in no menu (the public Roundtable page links it).
            for page in ('manual/index.html', 'guides/tx-eq-cfc.html', 'roundtable/api.html'):
                text = (output / page).read_text()
                self.assertNotIn('<summary>Reference</summary>', text, page)
                self.assertNotIn('/roundtable/api.html', Page(text).links, page)
            self.assertIn('/guides/tx-eq-cfc.html?q=1#settings', manual.links)
            self.assertIn('/manual/01-start.html?view=full#start-here', guide.links)
            self.assertIn('/manual/authoring.md', guide.links)
            self.assertIn('https://github.com/boydsoftprez/NereusSDR/tree/main/src?raw=1#part', guide.links)
            self.assertIn('https://example.com/test.md?q=1#part', guide.links)
            self.assertEqual(guide.images, ['/manual/images/picture.png'])
            self.assertIn('settings', guide.ids)
            start = Page((output / 'manual/01-start.html').read_text())
            self.assertIn('#start-here', start.links)
            self.assertIn('start-here', start.ids)
            (script.parent / 'images/picture.png').unlink()
            result = render(script, output, website=True)
            self.assertNotEqual(result.returncode, 0)
            self.assertIn('picture.png', result.stderr)
            (script.parent / 'images/picture.png').write_bytes(b'unchanged image bytes')
            (script.parent.parent / 'guides/tx-eq-cfc.md').unlink()
            result = render(script, output, website=True)
            self.assertNotEqual(result.returncode, 0)
            self.assertIn('tx-eq-cfc.md', result.stderr)

    def test_modes_choose_their_default_output_directory(self):
        with tempfile.TemporaryDirectory() as directory:
            script = self.fixture(directory)
            root = script.parents[2]
            css = root / 'website/public/assets/css/site.css'
            css.parent.mkdir(parents=True)
            css.write_text('body { color: white; }')
            for flags, index in (([], root / 'build/manual-preview/index.html'),
                                 (['--website'], root / 'website/public/manual/index.html')):
                result = subprocess.run([sys.executable, str(script)] + flags,
                                        capture_output=True, text=True)
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertTrue(index.exists())
            self.assertEqual((root / 'build/manual-preview/site.css').read_bytes(), css.read_bytes())

    def test_default_preview_passes_existing_checker(self):
        with tempfile.TemporaryDirectory() as directory:
            result = render(RENDERER, Path(directory))
            self.assertEqual(result.returncode, 0, result.stderr)
            index = Path(directory) / 'index.html'
            self.assertIn('User manual<br>NereusSDR 2026.12.3', index.read_text())
            self.assertEqual(Page(index.read_text()).styles, ['site.css', 'manual.css'])
            check = subprocess.run([sys.executable, str(ROOT / 'docs/manual/check_manual.py'),
                                    '--preview', directory], capture_output=True, text=True)
            self.assertEqual(check.returncode, 0, check.stdout + check.stderr)


if __name__ == '__main__':
    unittest.main()
