"""The headless package must work without a Qt developer or desktop session."""
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[2]


class WavelogRuntime(unittest.TestCase):
    def test_installs_sqlite_plugin(self):
        control = (ROOT / 'packaging/deb/control.in').read_text()
        depends = next(line for line in control.splitlines() if line.startswith('Depends:'))
        self.assertIn('libqt6sql6-sqlite', depends.split(':', 1)[1].replace(' ', '').split(','))

    def test_service_credential_is_optional(self):
        unit = (ROOT / 'packaging/nereusd.service.in').read_text()
        self.assertIn('LoadCredentialEncrypted=nereusd.wavelog', unit.splitlines())
        self.assertIn('LoadCredentialEncrypted=nereusd.wavelog-store', unit.splitlines())


if __name__ == '__main__':
    unittest.main()
