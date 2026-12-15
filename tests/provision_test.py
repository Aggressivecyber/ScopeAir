"""In-memory provisioning protocol and configuration checks. No serial discovery."""
from pathlib import Path
import secrets
import sys
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(ROOT / 'tools'), str(ROOT / 'pc')]
import configure
import provision
import scopeair


class EmulatedPort:
    def __init__(self, messages):
        self.messages = iter(messages)
        self.transfers = []

    def __enter__(self):
        return self

    def __exit__(self, *args):
        pass

    def reset_input_buffer(self):
        pass

    def flush(self):
        pass

    def write(self, data):
        self.transfers.append(data)
        return len(data)

    def readline(self, limit):
        return next(self.messages)[:limit]


class Provision(unittest.TestCase):
    def setUp(self):
        self.device = secrets.token_hex(16)
        self.state = f'LAN STATE version=0.8.0-lan device={self.device} state='.encode()
        self.ready = self.state + b'ready stored=1 ip=10.20.30.26\n'

    def test_generated_profile_matches_client(self):
        for host in ('dhcp', '10.20.30.18'):
            config = configure.config('10.20.30.1', host, 'fixture', self.device)
            with patch.object(scopeair, 'SITE_HEADER') as header:
                header.read_text.return_value = config
                site = scopeair.load_site()
                self.assertEqual(site.device, self.device)
                self.assertEqual(site.name, 'fixture.local')
                self.assertEqual(site.fixed, None if host == 'dhcp' else host)
        for gateway, host in [('192.0.2.1', 'dhcp'), ('10.20.30.1', '10.20.30.1'),
                              ('10.20.30.1', '10.20.31.1'), ('10.20.30.255', 'dhcp')]:
            with self.assertRaises(ValueError):
                configure.config(gateway, host, 'fixture', self.device)

    def attempt(self, dev):
        with (patch.object(provision, 'board_tag', return_value=self.device),
              patch.object(provision, 'open_port', return_value=dev),
              patch.object(provision.time, 'sleep')):
            return provision.join('simulated', 'fixture', secrets.token_hex(12), lambda _: None)

    def test_wrong_identity_gets_no_settings(self):
        mismatch = self.ready.replace(self.device.encode(), b'unknown')
        dev = EmulatedPort([mismatch])
        with self.assertRaises(ValueError):
            self.attempt(dev)
        self.assertEqual(dev.transfers, [b'SA8 INFO\n'])

    def test_stale_ready_and_missing_persistence(self):
        for ok in (True, False):
            final = self.ready if ok else self.ready.replace(b'stored=1', b'stored=0')
            dev = EmulatedPort([self.state+b'waiting\n', self.ready, b'LAN ACCEPTED\n', final])
            if ok:
                self.assertEqual(self.attempt(dev), '10.20.30.26')
            else:
                with self.assertRaises(ValueError):
                    self.attempt(dev)
            self.assertEqual(len(dev.transfers), 3)
            self.assertEqual(dev.transfers[::2], [b'SA8 INFO\n'] * 2)
            self.assertTrue(dev.transfers[1] and not any(dev.transfers[1]))

    def test_protocol_limits(self):
        for name, key in [('', 'x'*8), ('x'*33, 'x'*8), ('x', 'x'*7), ('x', 'x'*64),
                          ('x\n', 'x'*8), ('x', 'x'*8+'\0')]:
            with self.assertRaises(ValueError):
                provision.command(name, key)
        self.assertTrue(provision.command('x'*32, 'x'*63).startswith(b'SA8 SET '))


if __name__ == '__main__':
    unittest.main(verbosity=2)
