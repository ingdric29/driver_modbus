"""MailCheck 1.0.0: real executable and isolated SMTP fixtures, no external network."""
import json
from datetime import datetime
import os
from pathlib import Path
import pty
import select
import shutil
import subprocess
import tempfile
import unittest
from smtp_fixture import Server, certificate

BINARY = os.environ.get('MAILCHECK', Path(__file__).resolve().parents[1] / 'bin/automonitor-mailcheck')
USER = 'fixture@example.invalid'
PASS = 'fixture-SECRET-123'


class MailcheckTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.cert, self.key = certificate(tmp.name)
        self.env = dict(os.environ, SSL_CERT_FILE=str(self.cert))
        self.binary = self.root / 'bin/check'
        self.binary.parent.mkdir()
        shutil.copy(BINARY, self.binary)
        self.cfg = self.root / 'configdb.cfg'

    def server(self, implicit=True, **kwargs):
        s = Server(self.cert, self.key, implicit=implicit, **kwargs)
        self.addCleanup(s.close)
        proto = 'smtps' if implicit else 'smtp'
        self.cfg.write_text(f'[mail]\nsmtp_servidor={proto}://127.0.0.1:{s.port}\n'
                            f'smtp_usuario={USER}\nsmtp_pass={PASS}\nsmtp_from={USER}\n')
        return s

    def call(self, *args, code=0):
        old = self.cfg.read_bytes() if self.cfg.exists() else None
        result = subprocess.run([self.binary, *args], env=self.env, capture_output=True,
                                text=True, timeout=10, stdin=subprocess.DEVNULL)
        out = result.stdout + result.stderr
        self.assertEqual(result.returncode, code, out)
        for secret in (PASS, USER):
            self.assertNotIn(secret, out)
        self.assertEqual(old, self.cfg.read_bytes() if self.cfg.exists() else None)
        return out

    def test_endpoints(self):
        for url in ['https://example.invalid', 'smtp://user:secret@example.invalid',
                    'smtp://host/?password=secret', 'smtp://', 'smtp://bad host']:
            self.call('--server', url, code=3)
        self.call('--server', 'smtp://host:99999', code=2)
        for url, port in [('smtp://[::1]:587', 587), ('smtps://localhost', 465)]:
            self.assertIn(str(port), self.call('--show-config', '--server', url))

    def test_connection_only(self):
        for tls in (True, False):
            s = self.server(tls)
            self.assertIn('certificado verificado', self.call('--check', '--verbose'))
            self.assertEqual(s.commands, [b'EHLO'] if tls else [b'EHLO', b'STARTTLS', b'EHLO'])
            self.assertFalse(s.messages)

    def test_certificate(self):
        s = self.server()
        del self.env['SSL_CERT_FILE']
        self.assertIn('certificado no válido', self.call('--auth', code=6))
        self.assertFalse(s.commands)

    def test_auth_and_send(self):
        for tls in (True, False):
            s = self.server(tls, expected_auth=(USER, PASS))
            for mode in ['--auth', '--full']:
                self.assertIn('smtp=235', self.call(mode))
            self.assertFalse(s.messages or s.envelopes)
            self.assertIn('smtp=250', self.call('--send', '--to', USER))
            self.assertEqual(len(s.messages), 1)
            self.assertIn(b'MailCheck', s.messages[0])

    def test_sender_fallback(self):
        server = self.server(expected_auth=(USER, PASS))
        base = self.cfg.read_text().split('smtp_from=')[0]
        for value in ['smtp_from=Automonitor-A030\n', 'smtp_from=\n', '', 'smtp_from=bad@@host\n']:
            self.cfg.write_text(base + value)
            self.assertIn('alternativo', self.call('--show-config'))
            out = self.call('--send', '--to', 'dest@example.invalid')
            self.assertIn('[ AVISO ]', out)
            self.assertIn(f'MAIL FROM:<{USER}>'.encode(), server.envelopes[-2])
            self.assertIn(f'From: {USER}\r\n'.encode(), server.messages[-1])
            self.assertNotIn(b'Automonitor-A030', server.messages[-1])
        self.assertEqual(len(server.messages), 4)

    def test_sender_priority_and_invalid_override(self):
        server = self.server()
        self.cfg.write_text(self.cfg.read_text().replace(f'smtp_from={USER}',
                                                        'smtp_from=alias@example.invalid'))
        self.call('--send', '--from', 'invalid', '--to', USER, code=3)
        self.assertFalse(server.commands)
        self.assertNotIn('[ AVISO ]', self.call('--send', '--to', USER))
        self.assertIn(b'MAIL FROM:<alias@example.invalid>', server.envelopes[-2])
        self.call('--send', '--from', 'other@example.invalid', '--to', USER)
        self.assertIn(b'MAIL FROM:<other@example.invalid>', server.envelopes[-2])

    def test_non_address_login_and_device_name(self):
        server = self.server()
        self.cfg.write_text(self.cfg.read_text().replace(USER, 'device'))
        self.assertIn('Ni smtp_from', self.call('--send', '--to', USER, code=3))
        self.assertFalse(server.commands)

    def test_menu_sender_fallback(self):
        server = self.server()
        self.cfg.write_text(self.cfg.read_text().replace(f'smtp_from={USER}', 'smtp_from=A030'))
        before = self.cfg.read_bytes()
        r = subprocess.run([self.binary], input='6\ndest@example.invalid\ns\n0\n',
                           env=self.env, capture_output=True, text=True, timeout=8, check=True)
        self.assertIn('[ AVISO ]', r.stdout)
        self.assertIn(f'MAIL FROM:<{USER}>'.encode(), server.envelopes[0])
        self.assertEqual(self.cfg.read_bytes(), before)

    def test_envelope(self):
        for verb, code in [(b'MAIL', 8), (b'RCPT', 9)]:
            s = self.server(reject_envelope=verb)
            self.call('--send', '--to', USER, code=code)
            self.assertFalse(s.messages)

    def test_local_relay(self):
        s = self.server(False, authenticate=False, offer_starttls=False)
        self.call('--manual', '--server', f'smtp://127.0.0.1:{s.port}', '--security', 'none',
                  '--send', '--from', USER, '--to', USER)
        self.assertEqual(len(s.messages), 1)
        self.assertNotIn(b'AUTH', s.commands)

    def test_auth_summary_and_detail(self):
        s = self.server(reject_auth=True)
        phrase = '535 5.7.8 Username and Password not accepted.'
        s.auth_error = (phrase + '\r\n').encode()
        r = subprocess.run([self.binary], input='5\n8\n9\nmd\n9\njson\n0\n',
                           env=self.env, text=True, capture_output=True, timeout=8, check=True)
        self.assertEqual(s.commands.count(b'AUTH'), 1)
        self.assertFalse(s.messages)
        summary, detail = r.stdout.split('Opción [0-9/H]', 1)
        self.assertIn('Autenticación rechazada', summary)
        self.assertIn('codigo=7  curl=67  smtp=535', summary)
        for word in ['COMPROBACIONES', 'Posibles causas', phrase, 'SISTEMA']:
            self.assertNotIn(word, summary)
            self.assertIn(word, detail)
        self.assertNotIn('min/media/max', r.stdout)
        md = next((self.root/'log').glob('*.md')).read_text()
        self.assertIn(phrase, md)
        row = json.loads(next((self.root/'log').glob('*.json')).read_text())['intentos'][0]
        self.assertEqual(row['codigo_extendido'], '5.7.8')
        self.assertEqual(row['respuesta_smtp'], phrase)
        for field in ('tipo', 'descripcion', 'posibles_causas', 'recomendacion'):
            self.assertTrue(row[field])
            self.assertIn(row[field], md)

    def test_private_reply(self):
        s = self.server(reject_auth=True)
        s.auth_error = f'535 5.7.8 {USER} {PASS} \x1b[31m tokenXYZ\r\n'.encode()
        for name in ('a.json','b.md'):
            out = self.call('--auth', '--verbose', '--export', name, code=7)
            text = (self.root/'log'/name).read_text()
            for secret in (USER, PASS, 'tokenXYZ', '\x1b'):
                self.assertNotIn(secret, text+out)
            self.assertIn('5.7.8', text)
        self.assertEqual(json.loads((self.root/'log/a.json').read_text())['intentos'][0]['respuesta_smtp'], '')

    def test_unsupported_and_temporary_auth(self):
        s = self.server(authenticate=False)
        self.assertIn('sin confirmar', self.call('--auth', code=7))
        s = self.server(reject_auth=True)
        s.auth_error = b'454 4.7.0 Service unavailable\r\n'
        self.assertIn('temporalmente', self.call('--auth', code=7))

    def test_rejections(self):
        self.server(reject_auth=True)
        self.assertIn('535', self.call('--auth', code=7))
        self.server(authenticate=False)
        self.call('--auth', code=7)
        self.server(reject_data=True)
        self.call('--send', '--to', USER, code=10)
        self.server(False, offer_starttls=False)
        self.call('--auth', code=6)

    def test_no_secrets_or_unrequested_network(self):
        s = self.server()
        self.call('--show-config')
        self.call('--auth', '--security', 'none', code=3)
        self.call('--auth', '--user', 'new', code=3)
        self.call('--auth', '--config', self.cfg, '--server', 'localhost', code=3)
        self.call('--send', '--to', 'x@y\r\nBCC:x@y', code=3)
        self.call('--auth', '--repeat', '2', code=2)
        self.call('--send', '--ports', '465,587', code=2)
        self.call('--password', PASS, code=2)
        self.assertFalse(s.commands)

    def test_reports(self):
        self.server()
        for name in ('a.json', 'b.md'):
            self.call('--full', '--export', name)
            file = self.root / 'log' / name
            self.assertEqual(file.stat().st_mode & 0o777, 0o600)
            text = file.read_text()
            for secret in (PASS, USER):
                self.assertNotIn(secret, text)
            self.call('--export', name, code=12)
            self.assertEqual(text, file.read_text())
        data = json.loads((self.root / 'log/a.json').read_text())
        datetime.strptime(data['fecha'], '%Y-%m-%d %H:%M:%S %z')
        self.assertEqual(data['intentos'][0]['smtp'], 235)
        self.call('--export', '../bad.md', code=12)
        self.assertFalse((self.root / 'bad.md').exists())

    def test_repeat_and_compare(self):
        s = self.server(False)
        self.call('--ports', f'{s.port},1', '--repeat', '2', '--interval', '1',
                  '--export', '--format', 'json', code=13)
        report = next((self.root / 'log').glob('*.json'))
        self.assertRegex(report.name, r'^mailcheck_\d{8}_\d{6}_\d+\.json$')
        data = json.loads(report.read_text())
        self.assertEqual((data['exitos'], data['fallos']), (2, 2))
        self.assertNotIn(b'AUTH', s.commands)

    def test_server_change_drops_stored_password(self):
        old = self.server()
        other = Server(self.cert, self.key)
        self.addCleanup(other.close)
        self.call('--auth', '--port', str(other.port), code=3)
        self.call('--manual', '--server', f'smtps://127.0.0.1:{other.port}',
                  '--ask-pass', '--send', '--from', USER, '--to', USER, code=3)
        self.assertFalse(old.commands or other.commands)

    def test_refuses_log_symlink(self):
        self.server()
        (self.root / 'log').symlink_to(self.root, target_is_directory=True)
        self.call('--export', 'escape.md', code=12)
        self.assertFalse((self.root / 'escape.md').exists())

    def test_local_diagnostics(self):
        self.assertIn('no encontrado', self.call('--config', self.cfg, code=3))
        self.assertIn('Opción desconocida', self.call('--unknown', code=2))
        self.assertIn('incompatible', self.call('--check', '--to', USER, code=2))
        self.assertIn('1 y 30', self.call('--timeout', '31', '--server', 'localhost', code=2))
        self.assertIn('Puerto fuera', self.call('--port', '65536', '--server', 'localhost', code=2))

    def test_timeout(self):
        self.server(tls_delay=1.3)
        self.assertIn('Tiempo de espera agotado', self.call('--timeout', '1', code=11))

    def test_help_without_configuration(self):
        quick = self.call('--help')
        full = self.call('--help', 'all')
        self.assertLessEqual(len(quick.splitlines()), 24)
        self.assertTrue(full.startswith(quick))
        self.assertTrue(all(len(line) < 80 for line in full.splitlines()))
        self.assertNotIn('\033', full)
        for key in ('config','auth','send','network','export','examples','errors','security'):
            self.assertIn(key, quick)
            self.assertIn(self.call('--help', key), full)
        codes = self.call('--help', 'errors')
        for code in ('codigo=7', 'curl=67', 'smtp=535', '235', '250', '5.7.8'):
            self.assertIn(code, codes)
        self.call('--help', 'unknown', code=2)
        self.call('--help', 'errors', 'extra', code=2)
        self.assertFalse(self.cfg.exists())
        self.assertFalse((self.root / 'log').exists())

    def test_help_never_sends(self):
        s = self.server()
        self.call('--send', '--to', USER, '--help', 'send')
        self.call('--auth', '--help', 'auth')
        r = subprocess.run([self.binary], input='h\n1\n\nerrors\n0\n9\n0\n0\n0\n',
                           env=self.env, capture_output=True, text=True, timeout=5, check=True)
        for text in ('[H]', 'smtp_servidor', 'smtp=535', 'Guía rápida', 'Enter para continuar'):
            self.assertIn(text, r.stdout)
        self.assertFalse(s.commands)
        self.assertNotIn(PASS, r.stdout+r.stderr)

    def test_help_preserves_last_result(self):
        s = self.server()
        r = subprocess.run([self.binary], input='5\nH\nauth\n\n0\n8\n0\n',
                           env=self.env, capture_output=True, text=True, timeout=5, check=True)
        self.assertEqual(s.commands.count(b'AUTH'), 1)
        self.assertEqual(r.stdout.count('smtp=235'), 2)
        self.assertNotIn(PASS, r.stdout+r.stderr)

    def test_menu_layout(self):
        s = self.server()
        r = subprocess.run([self.binary], input='1\n\n0\n', env=self.env,
                           capture_output=True, text=True, timeout=5, check=True)
        self.assertEqual(r.stdout.count('AUTOMONITOR   /   MailCheck'), 2)
        first = r.stdout.split('Elige una opción')[0].splitlines()
        self.assertLessEqual(len(first), 24)
        self.assertTrue(all(len(line) < 80 for line in first))
        self.assertNotIn('\033', r.stdout)
        self.assertNotIn(USER, r.stdout)
        self.assertNotIn(PASS, r.stdout)
        self.assertEqual([line.strip()[:3] for line in first if line.strip().startswith('[')],
                         [f'[{i}]' for i in [1,2,3,4,5,6,7,8,9,'H',0]])
        self.assertFalse(s.commands)

    def test_menu(self):
        s = self.server()
        r = subprocess.run([self.binary], input='1\n3\n8\n9\nmd\n0\n', env=self.env,
                           capture_output=True, text=True, timeout=5, check=True)
        self.assertNotIn(PASS, r.stdout + r.stderr)
        self.assertEqual(s.commands, [b'EHLO'])
        self.assertTrue(list((self.root / 'log').glob('*.md')))

    def test_hidden_password(self):
        s = self.server(expected_auth=(USER, 'temporary'))
        master, slave = pty.openpty()
        self.addCleanup(os.close, master)
        self.addCleanup(os.close, slave)
        with subprocess.Popen([self.binary, '--auth', '--ask-pass'], env=self.env,
                              stdin=slave, stdout=slave, stderr=slave) as p:
            try:
                self.assertTrue(select.select([master], [], [], 3)[0])
                os.read(master, 4096)
                os.write(master, b'temporary\n')
                self.assertEqual(p.wait(timeout=4), 0)
                self.assertNotIn(b'temporary', os.read(master, 4096))
                self.assertTrue(s.auth_payloads)
            finally:
                if p.poll() is None:
                    p.kill()


if __name__ == '__main__':
    unittest.main()
