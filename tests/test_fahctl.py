import contextlib
import io
import json
import os
import runpy
import sys
import types
import unittest
from unittest import mock

SCRIPT = os.path.join(
  os.path.dirname(os.path.dirname(os.path.abspath(__file__))),
  'scripts', 'fahctl')


class FakeWebSocket:
  def __init__(self):
    self.closed = False

  def recv(self):
    return json.dumps({'groups': {'': {}}})

  def send(self, msg):
    pass

  def close(self):
    self.closed = True


class TestFahctl(unittest.TestCase):
  def run_fahctl(self, args):
    calls = []
    sockets = []

    def create_connection(url, suppress_origin = False):
      calls.append((url, suppress_origin))
      ws = FakeWebSocket()
      sockets.append(ws)
      return ws

    fake_websocket = types.ModuleType('websocket')
    fake_websocket.create_connection = create_connection

    stdout = io.StringIO()
    stderr = io.StringIO()
    code = 0

    with mock.patch.dict(sys.modules, {'websocket': fake_websocket}):
      with mock.patch.object(sys, 'argv', [SCRIPT] + args):
        with contextlib.redirect_stdout(stdout):
          with contextlib.redirect_stderr(stderr):
            try:
              runpy.run_path(SCRIPT, run_name = '__main__')
            except SystemExit as e:
              code = e.code

    return code, stdout.getvalue(), stderr.getvalue(), calls, sockets

  def test_valid_addresses(self):
    cases = [
      ([], 'ws://127.0.0.1:7396/api/websocket'),
      (['-a', '127.0.0.1'], 'ws://127.0.0.1:7396/api/websocket'),
      (['-a', '127.0.0.1:8080'], 'ws://127.0.0.1:8080/api/websocket'),
      (['-a', 'localhost'], 'ws://localhost:7396/api/websocket'),
      (['-a', 'example.com:8080'], 'ws://example.com:8080/api/websocket'),
      (['-a', '[::1]'], 'ws://[::1]:7396/api/websocket'),
      (['-a', '[::1]:8080'], 'ws://[::1]:8080/api/websocket'),
      (['-a', '[2001:db8::1]'], 'ws://[2001:db8::1]:7396/api/websocket'),
      (['-a', '[2001:db8::1]:9000'], 'ws://[2001:db8::1]:9000/api/websocket'),
    ]

    for opts, expected in cases:
      with self.subTest(opts = opts):
        code, stdout, stderr, calls, sockets = self.run_fahctl(
          opts + ['groups'])
        self.assertEqual(code, 0)
        self.assertEqual(stderr, '')
        self.assertEqual(json.loads(stdout), [''])
        self.assertEqual(calls, [(expected, True)])
        self.assertTrue(sockets[0].closed)

  def test_invalid_addresses(self):
    for address in ['[::1', '127.0.0.1:abc', '[::1]:abc']:
      with self.subTest(address = address):
        code, stdout, stderr, calls, _ = self.run_fahctl(
          ['-a', address, 'groups'])
        self.assertEqual(code, 1)
        self.assertEqual(stdout, '')
        self.assertIn(address, stderr)
        self.assertNotIn('Traceback', stderr)
        self.assertEqual(calls, [])


if __name__ == '__main__':
  unittest.main()
