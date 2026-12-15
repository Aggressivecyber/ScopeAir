"""Offline LAN client tests. Redirect the sockets to one ephemeral loopback HTTP server."""
from contextlib import redirect_stderr, redirect_stdout
from http.server import BaseHTTPRequestHandler
import io
import json
import os
from pathlib import Path
import socket
from socketserver import TCPServer
import struct
import sys
import threading
import unittest
from unittest.mock import patch
import zlib

ROOT = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(ROOT / 'pc'), str(ROOT / 'desk')]
import air
import connect
import scopeair
from scopeair import Scope, InstrumentError

# Synthetic test LAN only. No file from private/ is ever opened.
NET = (10, 23, 89)
PREFIX = '.'.join(map(str, NET)) + '.'
FIXED, LEASE = PREFIX+'17', PREFIX+'86'
BOARD = 'abcd' * 8
NAME = 'test-scope.local'
CONFIG = f'''#pragma once
#define SCOPE_ID "{BOARD}"
#define SCOPE_NET_A {NET[0]}
#define SCOPE_NET_B {NET[1]}
#define SCOPE_NET_C {NET[2]}
#define SCOPE_GATEWAY 253
#define SCOPE_HOST 17
#define SCOPE_NAME "test-scope"
'''


def status(ip, **changes):
    data = dict(version='0.8.0-lan', device=BOARD, ip=ip, usb=1, kind=1, frameAge=55,
                link='static' if ip == FIXED else 'dhcp')
    data.update(changes)
    return json.dumps(data).encode()


def answer():
    body = b'SA06' + struct.pack('<II', 1, 2) + b'1\n'
    header = struct.pack('<8sHHHH11I', b'SCOPEAIR', 1, 5, 0, 0, 42, len(body), 10,
                         0, 0, 7, 9, 1, 15, 1, len(body))
    return header + struct.pack('<I', zlib.crc32(header + body)) + bytes(448) + body


class Board(BaseHTTPRequestHandler):
    def log_message(self, *args):
        pass

    def handle_request(self):
        host = self.headers['Host']
        path = self.path.partition('?')[0]
        body = self.rfile.read(int(self.headers.get('Content-Length', 0)))
        self.server.requests.append((host, self.command, self.path, self.headers.get('X-Scope-Ticket'), body))
        default = (200, status(host), {}) if path == '/status' else (404, b'', {})
        reply = self.server.responses.get((host, path), self.server.responses.get(path, default))
        if reply is None:  # dropped connection after receiving the request
            return
        code, payload, extra = reply
        self.send_response(code)
        self.send_header('Content-Length', str(len(payload)))
        for name, value in {'X-Scope-Device': BOARD, **extra}.items():
            if value is not None:
                self.send_header(name, value)
        self.end_headers()
        self.wfile.write(payload)

    do_GET = do_POST = handle_request


class LanClient(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.server = TCPServer(('127.0.0.1', 0), Board)
        cls.worker = threading.Thread(target=cls.server.serve_forever, args=(.025,), daemon=True)
        cls.worker.start()

    @classmethod
    def tearDownClass(cls):
        cls.server.shutdown()
        cls.worker.join()
        cls.server.server_close()

    def setUp(self):
        self.server.requests = self.requests = []
        self.server.responses = self.responses = {
            '/control': (200, b'{"enabled":1,"io":1,"ticket":57,"pending":0,"session":7,"frame":41,"ack":8}', {}),
            '/io': (202, b'{"id":9}', {}),
            '/answer': (200, answer(), {'X-Scope-Ticket': '58'}),
            '/watch': (200, b'', {'X-Scope-View': '{"control":{},"kind":0}'}),
            '/': (200, connect.expected_page(), {}),
        }
        self.names = []
        self.addresses = [LEASE]
        self.header = self.patch(scopeair, 'SITE_HEADER')
        self.header.read_text.return_value = CONFIG
        self.patch(socket, 'getaddrinfo', self.resolve)
        self.opened = self.patch(os, 'startfile', create=True)
        env = patch.dict(os.environ, HTTP_PROXY='http://proxy.invalid:9000', NO_PROXY='')
        env.start()
        self.addCleanup(env.stop)

    def patch(self, *args, **kwargs):
        item = patch.object(*args, **kwargs)
        self.addCleanup(item.stop)
        return item.start()

    def resolve(self, host, port, family=0, type=0, *args, **kwargs):
        if host == NAME:
            self.names.append(host)
            self.assertEqual((port, family, type), (80, socket.AF_INET, socket.SOCK_STREAM))
            endpoints = [(ip, 80) for ip in self.addresses]
        else:
            self.assertIn((host, port), [(FIXED, 80), (LEASE, 80), self.server.server_address])
            endpoints = [self.server.server_address]
        return [(socket.AF_INET, socket.SOCK_STREAM, 6, '', address) for address in endpoints]

    def test_default_query_ticket_and_pending_reply(self):
        self.assertEqual(Scope().query(':RUN?'), '1')
        self.assertEqual(self.names, [])
        self.assertEqual(self.requests, [
            (FIXED, 'GET', '/status', None, b''),
            (FIXED, 'GET', '/control', None, b''),
            (FIXED, 'POST', '/io?session=7&frame=41', '57', b':RUN?'),
            (FIXED, 'GET', '/answer?session=7&id=9', None, b''),
        ])

    def test_wrong_fixed_device_then_pin_mdns(self):
        self.responses[FIXED, '/status'] = (200, status(FIXED, device='other'), {})
        scope = Scope()
        self.assertEqual(scope.status()['link'], 'dhcp')
        self.assertEqual(scope.host, LEASE)
        self.addresses = [FIXED]
        self.assertEqual(scope.query(':RUN?'), '1')
        self.assertEqual(scope.status()['ip'], LEASE)
        self.assertEqual(self.names, [NAME])
        self.assertEqual(self.requests[0], (FIXED, 'GET', '/status', None, b''))
        self.assertTrue(all(r[0] == LEASE for r in self.requests[1:]))

    def test_explicit_address_and_cli(self):
        self.patch(sys, 'argv', ['air.py', '--host', LEASE, 'status'])
        with redirect_stdout(io.StringIO()) as log:
            self.assertEqual(air.main(), 0)
        self.assertEqual(json.loads(log.getvalue())['board']['ip'], LEASE)
        self.assertNotIn('ticket', log.getvalue())
        self.assertEqual(self.names, [])
        self.assertEqual([r[0] for r in self.requests], [LEASE, LEASE])

    def test_ambiguous_or_invalid_mdns_is_never_fetched(self):
        for addresses in ([], [FIXED, LEASE], ['198.18.0.1'], ['127.0.0.1'], [PREFIX+'253']):
            self.addresses = addresses
            with self.subTest(addresses=addresses), self.assertRaises(InstrumentError):
                Scope(NAME).write(':RUN')
        self.assertEqual(self.requests, [])

    def test_reject_other_networks_urls_and_ports(self):
        for host in ('10.1.2.3', '0.0.0.0', PREFIX+'0', PREFIX+'255', PREFIX+'253',
                     'http://' + FIXED, NAME + ':80', 'localhost', '::1', '8.8.8.8', '127.0.0.2', ''):
            with self.subTest(host=host), self.assertRaises(ValueError):
                Scope(host)
        with self.assertRaises(ValueError):
            Scope(FIXED, 8080)
        with self.assertRaises(ValueError):
            Scope('127.0.0.1').control()
        self.assertEqual(self.requests, [])

    def test_dhcp_only_uses_mdns_or_explicit_address(self):
        self.header.read_text.return_value = CONFIG.replace('HOST 17', 'HOST 0')
        self.assertEqual(Scope().status()['ip'], LEASE)
        self.assertEqual(Scope(LEASE).status()['ip'], LEASE)
        self.assertEqual(self.names, [NAME])
        self.assertEqual([r[0] for r in self.requests], [LEASE, LEASE])

    def test_invalid_or_missing_site_does_not_contact_any_host(self):
        for bad in ('', CONFIG.replace('NET_A 10', 'NET_A 127'), CONFIG.replace('NET_A 10', 'NET_A 8'),
                    CONFIG.replace('NET_B 23', 'NET_B 999'), CONFIG.replace('HOST 17', 'HOST 253'),
                    CONFIG.replace('test-scope', 'other.example'), CONFIG + '#define SCOPE_HOST 9',
                    CONFIG.replace(BOARD, 'short')):
            self.header.read_text.return_value = bad
            with self.assertRaises(InstrumentError):
                Scope().status()
        self.header.read_text.side_effect = FileNotFoundError()
        with self.assertRaises(InstrumentError):
            Scope(FIXED).control()
        self.assertFalse(self.requests)
        self.assertFalse(self.names)
        self.assertEqual(Scope(*self.server.server_address).watch()[0]['kind'], 0)

    def test_explicit_host_rejects_wrong_identity_or_redirect(self):
        cases = [
            (200, status(LEASE), {}), (200, status(FIXED, version='0.7.0-live'), {}),
            (200, status(FIXED, link='other'), {}), (200, status(FIXED, device='other'), {}),
            (200, status(FIXED), {'X-Scope-Device': None}), (200, b'not json', {}),
            (302, b'', {'Location': 'http://' + LEASE + '/'}),
        ]
        for reply in cases:
            self.responses['/status'] = reply
            with self.subTest(reply=reply), self.assertRaises(InstrumentError):
                Scope(FIXED).write(':RUN')
        self.assertEqual(self.requests, [(FIXED, 'GET', '/status', None, b'')] * len(cases))
        self.assertEqual(self.names, [])

    def test_changed_identity_after_status_stops_before_submit(self):
        scope = Scope()
        scope.status()
        self.responses['/control'] = (200, self.responses['/control'][1], {'X-Scope-Device': 'other'})
        with self.assertRaises(InstrumentError):
            scope.write(':RUN')
        self.assertEqual([r[2] for r in self.requests], ['/status', '/control'])
        self.assertEqual(self.names, [])

    def test_dropped_write_is_never_repeated(self):
        self.responses['/io'] = None
        with self.assertRaises(InstrumentError):
            Scope().write(':RUN')
        self.assertEqual(self.requests[-1], (FIXED, 'POST', '/io?session=7&frame=41', '57', b':RUN'))
        self.assertEqual(len(self.requests), 3)
        self.assertEqual(self.names, [])

    def test_loopback_fixture_has_no_discovery_and_one_watch_request(self):
        self.responses['/watch'][2]['X-Scope-Device'] = None
        scope = Scope(*self.server.server_address)
        self.assertEqual(scope.watch(), ({'control': {}, 'kind': 0}, None))
        self.assertEqual([r[2] for r in self.requests], ['/watch?boot=0&frame=0'])
        self.assertEqual(self.names, [])

    def test_launcher_opens_verified_numeric_url(self):
        self.responses[FIXED, '/status'] = None
        with redirect_stdout(io.StringIO()):
            self.assertEqual(connect.main([]), 0)
        self.opened.assert_called_once_with(f'http://{LEASE}/')
        self.assertEqual([r[2] for r in self.requests], ['/status', '/status', '/', '/control'])
        self.assertTrue(all(r[1] == 'GET' for r in self.requests))

    def test_launcher_check_disconnect_and_changed_page(self):
        with redirect_stdout(io.StringIO()), redirect_stderr(io.StringIO()):
            self.assertEqual(connect.main(['--disconnect']), 0)
            self.assertFalse(self.requests)
            self.assertEqual(connect.main(['--check']), 0)
            self.assertEqual(connect.main(['--join']), 0)
            self.responses['/'] = (200, b'wrong page', {})
            self.assertEqual(connect.main([]), 2)
        self.opened.assert_not_called()


if __name__ == '__main__':
    unittest.main(verbosity=2)
