#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Kordoff @ Cars Done
"""Tests with a pretend head unit: a real SSH server on this PC whose commands run in a folder that looks like the car's disk.

    python tests/test_installer.py          needs paramiko and a shell (Git Bash on Windows)"""
import hashlib
import logging
import os
import re
import shutil
import socket
import struct
import subprocess
import sys
import tempfile
import threading
import time
import unittest
import zipfile
from pathlib import Path
from unittest import mock

import paramiko

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import app  # noqa: E402
import finder  # noqa: E402
import headunit  # noqa: E402
import make_package  # noqa: E402
import make_zip  # noqa: E402
from headunit import DATA, FILES, PLUGINS, Problem  # noqa: E402

PASSWORD = 'only-for-this-test'
SSH = '''import sys
import paramiko
client = paramiko.SSHClient()
client.set_missing_host_key_policy(paramiko.AutoAddPolicy())
client.connect('127.0.0.1', int(sys.argv[1]), 'root', sys.argv[2], look_for_keys=False, allow_agent=False)
channel = client.get_transport().open_session()
channel.exec_command(sys.argv[3])
channel.sendall(sys.stdin.buffer.read())
channel.shutdown_write()
sys.stdout.buffer.write(channel.makefile('rb').read())
sys.stdout.buffer.flush()
sys.exit(channel.recv_exit_status())
'''
SHELL = r'C:\Program Files\Git\usr\bin\sh.exe' if sys.platform == 'win32' else '/bin/sh'
KEY = paramiko.RSAKey.generate(2048)
QNX = 'SSH-2.0-OpenSSH_5.2 QNX_Secure_Shell-20090621'          # what a head unit's SSH says first
# df -k as an NBT Evo prints it: long names are cut, and one that is mounted below /fs/sda1 comes after it
DF = '''/dev/hd0t177           138596336  42038740  96557596      31%%  /mnt/data/      
/dev/sda0t177             204768     82128    122640      41%%  /fs/sda31/      
/dev/sda0t178             503776    %6d    %6d     %3d%%  /fs/sda1/       
/mnt/data/nav/MISC_          386       386         0     100%%  /fs/sda1/opt/nav
/dev/sda0t179            6655968   3790072   2865896      57%%  /fs/sda0/       
/dev/hd0t179            41943040   1048576  %8d       3%%  /mnt/quota/mm/  
'''
# the head unit's own commands. aa.sh is not run: its answers are in the files answer-*
PRELUDE = '''PATH=/usr/bin:/bin:$PATH
uname() { cat "$ROOT/uname"; }
pidin() { echo "programs"; }
sloginfo() { cat "$ROOT/slog" 2>/dev/null; }
df() { cat "$ROOT/df"; }
sync() { :; }
cp() { [ -f "$ROOT/no-cp" ] && return 1; command cp "$@" && { [ ! -f "$ROOT/bad-cp" ] || echo x >> "$2"; }; }
on() { shift 2; "$@"; }
sh() { echo "$2" >> "$ROOT/calls"; [ "$2" = restore ] && [ ! -f "$ROOT/stuck" ] && rm -f "${1%/*}/ap.bak"; cat "$ROOT/answer-$2" 2>/dev/null; }
'''


class Server(paramiko.ServerInterface):
    def __init__(self, car):
        self.car = car

    def get_allowed_auths(self, username):
        return 'password'

    def check_auth_password(self, username, password):
        good = (username, password) == ('root', PASSWORD)
        return paramiko.AUTH_SUCCESSFUL if good else paramiko.AUTH_FAILED

    def check_channel_request(self, kind, number):
        return paramiko.OPEN_SUCCEEDED

    def check_channel_exec_request(self, channel, command):
        threading.Thread(target=self.car.run, args=(channel, command.decode()), daemon=True).start()
        return True


class Car:
    """The pretend head unit. damage(command, data) may change what arrives; pull(command): the cable comes off at this command"""

    def __init__(self, folder, address='127.0.0.1'):
        self.root = Path(folder)
        self.commands, self.transports = [], []
        self.damage, self.pull = lambda command, data: data, lambda command: False
        self.silent_restart = False
        for path in (DATA, '/fs/sda0/opt/hmi/ID4', '/fs/sda0/opt/sys/etc', '/fs/sda0/lib', '/dev/i2c/i2c_1/acp', '/dev/shmem'):
            self.path(path).mkdir(parents=True)
        self.path('/fs/sda0/lib/libdce.so.1').write_text('decoder')
        self.path('/fs/sda0/opt/sys/etc/nbt_version.txt').write_text('version NBTevo_D15252I\n')
        (self.root / 'uname').write_text('QNX hu-jacinto 6.5.0\n')
        (self.root / 'answer-reboot').write_text('reboot: on hu-jacinto /opt/car/bin/OnOffDSICommander ecureset\n')
        self.free(474516)
        self.door = socket.create_server((address, 0))
        self.port = self.door.getsockname()[1]
        threading.Thread(target=self.serve, daemon=True).start()

    def free(self, amount, hard_disk=40894464):
        (self.root / 'df').write_text(DF % (503776 - amount, amount, 100 - amount * 100 // 503776, hard_disk))

    def path(self, path):
        return self.root / path.lstrip('/')

    def plugin(self, name):
        return self.path(PLUGINS + '/' + name)

    def calls(self):
        return (self.root / 'calls').read_text().split() if (self.root / 'calls').exists() else []

    def files(self):
        return {p.relative_to(self.root).as_posix(): p.read_bytes() for p in self.root.rglob('*') if p.is_file() and p.name != 'calls'}

    def serve(self):
        while True:
            try:
                connection = self.door.accept()[0]
            except OSError:
                return
            # as old as the car's: only ssh-rsa and hmac-sha1
            transport = paramiko.Transport(connection, disabled_algorithms={
                'keys': ['rsa-sha2-512', 'rsa-sha2-256'], 'macs': [m for m in paramiko.Transport._preferred_macs if m != 'hmac-sha1']})
            transport.add_server_key(KEY)
            transport.local_version = QNX
            self.transports.append(transport)
            try:
                transport.start_server(server=Server(self))
            except (paramiko.SSHException, EOFError):
                pass

    def run(self, channel, command):
        self.commands.append(command)
        if self.pull(command):
            channel.get_transport().close()
            return
        data = bytearray()
        while True:
            part = channel.recv(65536)
            if not part:
                break
            data += part
        root = self.root.as_posix()
        if sys.platform == 'win32':
            root = '/%s%s' % (root[0].lower(), root[2:])
        there = command
        if command.startswith('on -f /net/hu-omap '):
            there = re.sub(r"(^|[\s'])/(fs|dev|proc/boot|boot|bin|sbin|usr|opt|mnt/quota)(?=[/\s]|$)", r'\1%s/\2' % root, command[len('on -f /net/hu-omap '):])
            there = there.replace('find ', '/usr/bin/find ', 1)     # not Windows' own
        there = there.replace('/net/hu-omap', root)
        done = subprocess.run([SHELL, '-c', PRELUDE + there], input=self.damage(command, bytes(data)), capture_output=True,
                              env={**os.environ, 'ROOT': root})
        try:
            channel.sendall(done.stdout)
            channel.sendall_stderr(done.stderr)
            if command.endswith(' reboot') and b'ecureset' in done.stdout:
                if not self.silent_restart:
                    channel.get_transport().close()
                return
            channel.send_exit_status(done.returncode)
            channel.close()
        except (OSError, EOFError):
            pass

    def close(self):
        self.door.close()
        for transport in self.transports:
            transport.close()


class Quiet(headunit.Report):
    def __init__(self):
        self.lines, self.steps = [], []

    def log(self, text):
        self.lines.append(text)

    def progress(self, fraction, text):
        self.steps.append(fraction)


def build_output(folder, version='9.9 test', filling=b''):
    """a folder like ../out after the build, with stand-ins for the programs"""
    program = b'\x7fELF' + bytes(14) + b'\x28\x00' + filling
    for name in FILES:
        target = folder / 'menu' / name
        if name.endswith('/nbt-aad-id4'):
            target = folder / 'daemon' / 'nbt-aad'
        elif name.endswith('/nbt-carplay'):
            target = folder / 'carplay' / 'nbt-carplay'
        elif name.endswith('/nbt-wifi'):
            target = folder / 'wifi' / 'nbt-wifi'
        elif name.endswith('.sh') or '/wifi/' in name:            # these come from the repository
            continue
        target.parent.mkdir(parents=True, exist_ok=True)
        if name.endswith('_Texts.zip'):
            with zipfile.ZipFile(target, 'w') as texts:
                texts.writestr('en-UK.txt', '100000=English\n12=Version: %s\n' % version)
        else:
            target.write_bytes((program if name.endswith('.so') or 'menu' not in target.parts else b'text ') + name.encode() + os.urandom(50000))
    return folder


class Base(unittest.TestCase):
    def setUp(self):
        self.folder = Path(tempfile.mkdtemp(prefix='nbt-id4-test-'))
        self.addCleanup(shutil.rmtree, self.folder, ignore_errors=True)
        self.package = self.new_package('1.0 test')
        self.car = Car(self.folder / 'car')
        self.addCleanup(self.check_commands)
        self.addCleanup(self.car.close)
        self.report = Quiet()
        patch = mock.patch.object(headunit, 'SEEN', self.folder / 'pc' / 'head-units.txt')     # not this PC's own list
        patch.start()
        self.addCleanup(patch.stop)

    def new_package(self, version, name='package'):
        folder = self.folder / name
        make_package.make(build_output(self.folder / (name + '-built'), version), folder)
        return headunit.load_package(folder)

    moved = ()                              # what a test with the navigation's files may write besides

    def check_commands(self):
        """after every test: nothing was written outside the two folders, and the forbidden restart was never used"""
        inside = '/net/hu-omap' + PLUGINS
        for command in self.car.commands:
            self.assertNotIn('shutdown', command)
            for path in re.findall(r"(?:>|rm -f|rm -rf|mkdir|mv -f \S+|cp \S+|chmod \d+) '?(/\S+)", command):
                self.assertTrue(path.startswith((inside, PLUGINS, *self.moved)), command)

    def connect(self, password=PASSWORD, **more):
        unit = headunit.HeadUnit('127.0.0.1', password, self.car.port, **more)
        self.addCleanup(unit.close)
        return unit

    def install(self, package=None, **options):
        headunit.install(self.connect(), self.report, package or self.package, **options)

    def assert_installed(self, package):
        for name, data in package[1].items():
            self.assertEqual(self.car.plugin(name).read_bytes(), data, name)
            if sys.platform != 'win32':         # Windows has no such modes
                self.assertEqual(self.car.plugin(name).stat().st_mode & 0o777, 0o755 if headunit.is_program(name) else 0o644, name)
        self.assertEqual(self.car.plugin('NbtAad4/VERSION').read_text().strip(), package[0])
        self.assertEqual([p for p in self.car.files() if p.endswith('.new')], [])

    def refused(self, words, job):
        """the job stops with these words, and nothing on the head unit has changed"""
        before = self.car.files()
        with self.assertRaisesRegex(Problem, words):
            job()
        self.assertEqual(self.car.files(), before)

    def stops(self, words, job):
        """the job stops with these words"""
        with self.assertRaisesRegex(Problem, words):
            job()

    def job(self, name, **options):
        """what a button of the window does"""
        app.do(name, self.connect(), self.report, None, self.package, lambda version: False, **options)


class Install(Base):
    def test_new(self):
        self.install()
        self.assert_installed(self.package)
        for folder in ('', 'NbtAad4/', 'NbtCarPlay4/'):
            self.assertTrue(self.car.plugin(folder + headunit.MARKER).exists())
        moves = [command for command in self.car.commands if ' mv -f ' in command]
        self.assertEqual(len(moves), len(FILES))
        self.assertTrue(all('.manifest' in command for command in moves[-2:]))      # iDrive never finds half an entry
        self.assertLess(max(i for i, c in enumerate(self.car.commands) if '.new' in c and 'cat ' in c), self.car.commands.index(moves[0]))
        steps = [step for step in self.report.steps if step is not None]
        self.assertEqual(steps, sorted(steps))
        self.assertLessEqual(steps[-1], 1)

    def test_update_keeps_the_settings(self):
        self.install()
        self.car.plugin('NbtAad4/settings').write_text('NBT_WAZE=0\n')
        for name in ('crashed', 'keyhold-crashed', 'keyhold-try', 'keyhold-try2', 'no-key-hold'):
            self.car.plugin('NbtAad4/' + name).write_text('x')
        newer = self.new_package('1.1 test', 'newer')
        self.install(newer)
        self.assert_installed(newer)
        self.assertEqual(self.car.plugin('NbtAad4/settings').read_text(), 'NBT_WAZE=0\n')
        for name in ('crashed', 'keyhold-crashed', 'keyhold-try', 'keyhold-try2'):
            self.assertFalse(self.car.plugin('NbtAad4/' + name).exists(), name)
        self.assertTrue(self.car.plugin('NbtAad4/no-key-hold').exists())    # the owner's own choice

    def test_firmware_in_one_file(self):
        """up to 1.7 beta every adapter's firmware was a file of its own: gone after an update, other files there stay"""
        self.install()
        wifi = self.car.plugin('NbtAad4/wifi')
        for name in headunit.OLD_FIRMWARE + ('rtw8851b_fw-1.bin',):
            (wifi / name).write_bytes(b'x')
        newer = self.new_package('1.1 test', 'newer')
        self.car.pull = lambda command: 'NbtAad4.xml.new' in command
        with self.assertRaises(Problem):
            self.install(newer)
        self.assertEqual(len(list(wifi.glob('*.bin'))), 11)      # not before all the new files are there
        self.car.pull = lambda command: False
        self.install(newer)
        self.assert_installed(newer)
        self.assertEqual(sorted(path.name for path in wifi.iterdir()), ['rtw8851b_fw-1.bin', 'wifi-firmware.pack'])

    def test_same_again_copies_nothing(self):
        self.install()
        self.car.commands.clear()
        self.install()
        self.assertFalse([command for command in self.car.commands if '.new' in command])

    def test_damaged_copy(self):
        self.install()
        self.car.damage = lambda command, data: data[:-1] if 'aa.sh.new' in command or 'nbt-carplay.new' in command else data
        self.refused('not the same as the original', lambda: self.install(self.new_package('1.1 test', 'newer')))

    def test_cable_pulled(self):
        self.install()
        before = {name: self.car.plugin(name).read_bytes() for name in FILES}
        newer = self.new_package('1.1 test', 'newer')
        self.car.pull = lambda command: 'NbtAad4.xml.new' in command
        with self.assertRaisesRegex(Problem, 'connection'):
            self.install(newer)
        self.assertEqual({name: self.car.plugin(name).read_bytes() for name in FILES}, before)
        self.car.pull = lambda command: False
        self.install(newer)
        self.assert_installed(newer)

    def test_cable_pulled_while_switching(self):
        self.install()
        newer = self.new_package('1.1 test', 'newer')
        self.car.pull = lambda command: ' mv -f ' in command and 'nbt-carplay' in command
        self.stops('Do not restart the head unit', lambda: self.install(newer))
        self.car.pull = lambda command: False
        self.install(newer)
        self.assert_installed(newer)

    def small_disk(self, spare):
        """a disk that shows what our files take: this many KB more than a first installation needs"""
        room = sum(map(len, self.package[1].values())) // 1024 + 1 + headunit.SPARE + spare
        run = self.car.run

        def with_disk(channel, command):
            self.car.free(room - sum(path.stat().st_size for path in self.car.path(DATA).rglob('*') if path.is_file()) // 1024)
            run(channel, command)
        self.car.run = with_disk

    def test_cut_off_copy_takes_no_room(self):
        """What a copy that was cut off left there does not fill the disk for the next try"""
        self.small_disk(50)
        self.car.pull = lambda command: 'cat > ' in command and 'NbtCarPlay4.manifest.new' in command
        self.stops('connection', self.install)
        left = [path for path in self.car.files() if path.endswith('.new')]
        self.assertEqual(len(left), len(FILES) - 1)
        self.car.plugin('NbtAad4/somebody.new').write_text('not ours')
        self.car.pull = lambda command: False
        self.install()
        self.assertEqual(self.car.plugin('NbtAad4/somebody.new').read_text(), 'not ours')
        self.car.plugin('NbtAad4/somebody.new').unlink()
        self.assert_installed(self.package)

    def test_cable_pulled_at_the_end(self):
        """All files are switched over, only the last notes are missing: it says so, and the next try writes them"""
        self.install()
        newer = self.new_package('1.1 test', 'newer')
        for place in ('no-wifi-files', 'crashed', '/VERSION'):
            self.car.plugin('NbtAad4/crashed').write_text('x')
            self.car.pull = lambda command: place in command and ('rm -f' in command or 'cat >' in command)
            self.stops('All files are in place.*press Install once more', lambda: self.install(newer))
        self.car.pull = lambda command: False
        self.install(newer)
        self.assert_installed(newer)
        self.assertFalse(self.car.plugin('NbtAad4/crashed').exists())

    def test_key_of_the_head_unit(self):
        """A key that was never seen: asked before the password goes out, once this PC knows a head unit"""
        asked = []
        trust = lambda answer: lambda: asked.append(1) or answer
        self.connect(trust=trust(False))      # the first of all: nothing to compare with
        self.assertEqual((asked, headunit.seen()), ([], []))                 # and not known before it has shown what it is
        headunit.check(self.connect(), self.report)
        self.assertEqual(len(headunit.seen()), 1)
        self.connect(trust=trust(False))
        self.assertEqual(asked, [])
        headunit.SEEN.write_text('ssh-rsa another\n', encoding='utf-8')
        with mock.patch.object(Server, 'check_auth_password', side_effect=AssertionError('the password was sent')) as password:
            self.refused('password was not sent', lambda: self.connect(trust=trust(False)))
            self.assertFalse(password.called)
        self.assertEqual(len(asked), 1)
        headunit.check(self.connect(trust=trust(True)), self.report)
        self.assertEqual(len(headunit.seen()), 2)                           # both are known now
        self.connect(trust=trust(False))
        self.assertEqual(len(asked), 2)
        self.install()                          # the other jobs know it too, once something of ours is on it
        for job in ('logs', 'restart', 'uninstall'):
            headunit.SEEN.write_text('ssh-rsa another\n', encoding='utf-8')
            app.do(job, self.connect(trust=trust(True)), self.report, self.folder / 'logs.zip')
            self.assertEqual(len(headunit.seen()), 2, job)
        headunit.SEEN.write_text('ssh-rsa another\n', encoding='utf-8')
        headunit.save_logs(self.connect(trust=trust(True)), self.report, self.folder / 'logs.zip')
        self.assertEqual(len(headunit.seen()), 1)                           # nothing of ours there any more

    def test_from_the_cable(self):
        """The connection leaves from this PC's address on the cable, as the search does"""
        unit = self.connect(own='127.0.0.5')
        self.assertEqual(unit.client.get_transport().sock.getsockname()[0], '127.0.0.5')
        self.stops('No connection', lambda: self.connect(own='203.0.113.9'))        # the cable is out: not over another network
        for here, ways in (([('169.254.7.7', 3)], [('169.254.7.7', 3), ('', 0), ('', 0)]), ([], [('', 0)] * 3),
                           ([('169.254.7.7', 3), ('169.254.8.8', 4)], [('', 0)] * 3)):
            with mock.patch.object(finder, 'cables', lambda: here):
                self.assertEqual([finder.way(host) for host in ('169.254.199.99', '192.168.1.5', 'car.local')], ways)

    def test_another_way(self):
        """An adapter that was only a guess and leads nowhere: asked before it is tried without it"""
        asked = []
        answer = lambda yes: lambda: asked.append(1) or yes
        self.stops('No connection', lambda: self.connect(own='203.0.113.9', other_way=answer(False)))
        self.assertFalse(self.car.transports)                               # nobody was called without a yes
        self.connect(own='203.0.113.9', other_way=answer(True))
        self.connect(own='127.0.0.1', other_way=answer(True))               # it answers: no question
        self.assertEqual(len(asked), 2)
        self.car.close()                                                    # there, but SSH is closed
        with mock.patch.object(socket, 'create_connection', side_effect=ConnectionRefusedError):
            self.stops('No connection', lambda: self.connect(own='127.0.0.1', other_way=answer(True)))
        self.assertEqual(len(asked), 2)

    def test_wrong_password(self):
        self.refused('did not accept the password', lambda: self.connect('wrong'))

    def test_nobody_there(self):
        self.car.close()
        with self.assertRaisesRegex(Problem, 'No connection'):
            self.connect()

    def test_another_head_unit(self):
        for change, words in ((lambda: shutil.rmtree(self.car.path('/fs/sda0/opt/hmi/ID4')), 'does not run iDrive 4'),
                              (lambda: shutil.rmtree(self.car.path('/fs/sda0')), 'not an NBT Evo'),
                              (lambda: (self.car.root / 'uname').write_text('Linux\n'), 'not a BMW head unit')):
            change()
            self.refused(words, self.install)

    def test_untried_software(self):
        self.car.path(headunit.SOFTWARE).write_text('NBTevo_X99999Z\n')
        self.refused('NBTevo_X99999Z', self.install)
        self.install(accept_software=lambda version: version == 'NBTevo_X99999Z')
        self.assert_installed(self.package)

    def test_tried_software(self):
        for version in ('NBTevo_C14484J', 'NBTevo_D15182I', 'NBTevo_D15252I', 'NBTevo_E15351B', 'NBTevo_E15413A', 'NBTevo_E15501A', 'NBTevo_E16072A', 'NBTevo_E16202A', 'NBTevo_E16382A',
                        'NBTevo_E17235A'):
            self.car.path(headunit.SOFTWARE).write_text('version %s\n' % version)
            self.install(accept_software=lambda found: self.fail('asked about ' + found))
            self.assert_installed(self.package)

    def test_disk_full(self):
        self.car.free(300)
        self.refused('0.3 MB are free.*Nothing was changed', self.install)
        self.assertFalse(self.car.path(PLUGINS).exists())
        self.car.free(474516)
        self.install()
        self.assertIn('Free space: 463.4 MB', self.report.lines)
        self.car.free(300)
        self.refused('0.3 MB are free', lambda: self.install(self.new_package('1.1 test', 'newer')))
        self.install()                              # nothing to copy needs no space

    def test_space_needed(self):
        needed = sum(map(len, self.package[1].values())) // 1024 + 1 + headunit.SPARE
        without = needed - sum(len(self.package[1][name]) for name in headunit.WIFI) // 1024
        self.car.free(without - 2)
        self.refused('Nothing was changed', self.install)
        self.car.free(needed - 1)                   # room for all but the USB Wi-Fi adapter's files
        self.install()
        self.assertTrue([line for line in self.report.lines if 'left out' in line])
        self.assertFalse(self.car.plugin('NbtAad4/nbt-wifi').exists() or self.car.plugin('NbtAad4/wifi').exists())
        self.assertTrue(self.car.plugin('NbtCarPlay4/NbtCarPlay4.manifest').exists())
        self.car.free(needed)
        self.install()
        self.assert_installed(self.package)
        newer = self.new_package('1.1 test', 'newer')
        size = sum(len(newer[1][name]) for name in FILES if self.package[1][name] != newer[1][name])
        self.car.free(size // 1024 + headunit.SPARE)            # an old nbt-wifi does not stay next to new programs
        self.refused('Nothing was changed', lambda: self.install(newer))

    def test_without_wifi_adapter(self):
        """The files for USB Wi-Fi adapters left out by choice: old ones go, the next update knows it, and they can come back."""
        self.install()
        plugin, asked = self.car.plugin, []
        plugin('NbtAad4/connection').write_text('wired\n')
        for name in headunit.OLD_FIRMWARE:
            (plugin('NbtAad4/wifi') / name).write_bytes(b'x')

        def leave(answer):
            return lambda before: asked.append(before) or answer
        for folder in headunit.FOLDERS:       # an entry that uses an adapter needs them
            before = plugin(folder + '/connection').read_bytes() if plugin(folder + '/connection').exists() else b'wired\n'
            plugin(folder + '/connection').write_text('stick\n')
            self.refused('says Wi-Fi adapter.*Nothing was changed', lambda: self.install(leave_wifi=leave(True)))
            plugin(folder + '/connection').write_bytes(before)
        self.install(leave_wifi=leave(True))
        self.assertFalse(plugin('NbtAad4/nbt-wifi').exists() or plugin('NbtAad4/wifi').exists())
        self.assertTrue(plugin('NbtAad4/nbt-aad-id4').exists() and plugin('NbtAad4/aa.sh').exists())
        self.assertIn('Left out, as you chose: the files for USB Wi-Fi adapters.', self.report.lines)

        newer = self.new_package('1.1 test', 'newer')
        needed = sum(len(newer[1][name]) for name in FILES if name not in headunit.WIFI and self.package[1][name] != newer[1][name])
        self.car.free(needed // 1024 + 1 + headunit.SPARE)      # they need no room either
        self.install(newer, leave_wifi=leave(True))
        self.assertFalse(plugin('NbtAad4/nbt-wifi').exists() or plugin('NbtAad4/wifi').exists())
        self.assertEqual(plugin('NbtAad4/VERSION').read_text().strip(), '1.1 test')
        self.car.free(474516)
        self.install(newer, leave_wifi=leave(False))            # wanted again
        self.assert_installed(newer)
        self.install(newer, leave_wifi=leave(False))
        self.assertEqual(asked, [False, False, False, True, True, False])

        (plugin('NbtAad4/wifi') / 'rtw8851b_fw-1.bin').write_bytes(b'x')       # somebody's own file stays
        self.install(newer, leave_wifi=leave(True))
        self.assertEqual([path.name for path in plugin('NbtAad4/wifi').iterdir()], ['rtw8851b_fw-1.bin'])

    def test_without_wifi_adapter_cable_pulled(self):
        """If the cable is pulled while copying, the old adapter files are still there."""
        self.install()
        before = {name: self.car.plugin(name).read_bytes() for name in FILES}
        self.car.pull = lambda command: 'NbtAad4.xml.new' in command
        with self.assertRaises(Problem):
            self.install(self.new_package('1.1 test', 'newer'), leave_wifi=lambda before: True)
        self.assertEqual({name: self.car.plugin(name).read_bytes() for name in FILES}, before)

    def test_space_unknown(self):
        for answer in ('', 'df: cannot execute\n', '/dev/x 386 386 0 100% /fs/sda1/opt/nav\n'):
            (self.car.root / 'df').write_text(answer)
            self.assertIsNone(headunit.free_space(self.connect()))
        self.install()
        self.assert_installed(self.package)
        self.assertTrue([line for line in self.report.lines if 'did not say' in line])

    def trips(self, *names, size=1200000):
        """the navigation's recorded trips on a full disk"""
        self.moved = (headunit.TRIPS_COPY, headunit.TRIPS + '/tr', '/net/hu-omap/dev/shmem/aa.sh')
        folder = self.car.path(headunit.TRIPS)
        folder.mkdir(parents=True, exist_ok=True)
        self.car.path(headunit.HARD_DISK).mkdir(parents=True, exist_ok=True)
        (folder / 'map.sqlite').write_text('not to be touched')
        for name in names or ('trails.sqlite', 'trips.sqlite'):
            (folder / name).write_bytes(os.urandom(size))
        self.car.free(300)
        return {name: (folder / name).read_bytes() for name in names or ('trails.sqlite', 'trips.sqlite')}

    def assert_not_moved(self, trips):
        for name, data in trips.items():
            self.assertEqual(self.car.path(headunit.TRIPS + '/' + name).read_bytes(), data)
        self.assertFalse(list(self.car.path(headunit.HARD_DISK).iterdir()))
        self.assertFalse(self.car.path(PLUGINS).exists())

    def test_move_trips(self):
        """With a yes the trips go to the hard disk and the head unit restarts; the installation is the next press of the button."""
        trips, asked = self.trips('trails.sqlite', 'trips.sqlite', 'trips.sqlite-journal'), []
        self.job('install', move=lambda size: not asked.append(size))
        self.assertEqual(asked, [1200000 * 3 // 1024 // 1024])
        self.assertEqual({p.name: p.read_bytes() for p in self.car.path(headunit.TRIPS_COPY).iterdir()}, trips)
        self.assertEqual([p.name for p in self.car.path(headunit.TRIPS).iterdir()], ['map.sqlite'])
        self.assertFalse(self.car.path(PLUGINS).exists())
        order = [next(i for i, c in enumerate(self.car.commands) if word in c) for word in (' cp ', ' diff -q ', ' sync', ' rm -f ', ' reboot')]
        self.assertEqual(order, sorted(order))
        self.assertEqual(self.car.calls(), ['reboot'])
        self.assertEqual(self.car.path('/dev/shmem/aa.sh').read_bytes(), self.package[1]['NbtAad4/aa.sh'])
        self.assertTrue([line for line in self.report.lines if 'NOT installed yet' in line])
        self.assertFalse([line for line in self.report.lines if line.startswith('Installed.')])
        self.refused('0.3 MB are free', self.install)       # before the restart: still full, and nothing to ask
        self.assertTrue([line for line in self.report.lines if 'only there after a restart' in line])
        self.car.free(474516)
        self.install()
        self.assert_installed(self.package)
        self.trips()                                        # years later: the first copy stays
        newer = self.new_package('1.1 test', 'newer')
        self.assertFalse(headunit.install(self.connect(), self.report, newer, accept_move=lambda size: True))
        self.assertTrue(self.car.path(headunit.TRIPS_COPY + '-2/trips.sqlite').exists())
        self.assertEqual(self.car.path(headunit.TRIPS_COPY + '/trips.sqlite').read_bytes(), trips['trips.sqlite'])

    def test_move_trips_not_wanted(self):
        trips = self.trips()
        before = self.car.files()
        self.refused('Nothing was changed', self.install)
        self.refused('Nothing was changed', lambda: self.install(accept_move=lambda size: False))
        self.assertEqual(self.car.files(), before)
        never = lambda size: self.fail('asked')
        self.car.free(300, hard_disk=headunit.HARD_DISK_SPARE)      # no room there either
        self.refused('Nothing was changed', lambda: self.install(accept_move=never))
        self.assert_not_moved(trips)
        for name in trips:                                  # too small to help
            self.car.path(headunit.TRIPS + '/' + name).write_text('new')
        self.car.free(300)
        self.refused('Nothing was changed', lambda: self.install(accept_move=never))

    def test_move_trips_goes_wrong(self):
        """The originals are only removed when both copies are right."""
        trips = self.trips()
        for fault in ('bad-cp', 'no-cp'):
            (self.car.root / fault).write_text('')
            self.stops('stay where they are', lambda: self.install(accept_move=lambda size: True))
            (self.car.root / fault).unlink()
            self.assert_not_moved(trips)
        self.car.pull = lambda command: ' diff -q ' in command
        self.stops('stay where they are', lambda: self.install(accept_move=lambda size: True))
        for name, data in trips.items():
            self.assertEqual(self.car.path(headunit.TRIPS + '/' + name).read_bytes(), data)
        self.car.pull = lambda command: False
        (self.car.root / 'answer-reboot').write_text('OnOffDSICommander not found: no reboot\n')
        self.stops('are moved, but the head unit was not restarted', lambda: self.job('install', move=lambda size: True))
        self.assertTrue(self.car.path(headunit.TRIPS_COPY + '-2/trips.sqlite').exists())

    def test_folder_of_somebody_else(self):
        self.car.plugin('NbtCarPlay4').mkdir(parents=True)
        self.car.plugin('NbtCarPlay4/theirs').write_text('x')
        self.car.plugin('NbtCarPlay4/NbtCarPlay4.xml.new').write_text('x')
        self.refused('not from this project', self.install)


class Others(Base):
    def test_restart(self):
        self.install()
        headunit.restart(self.connect(), self.report)
        self.assertEqual(self.car.calls(), ['reboot'])

    def test_restart_without_a_goodbye(self):
        self.install()
        self.car.silent_restart = True
        started = time.monotonic()
        headunit.restart(self.connect(), self.report)
        self.assertLess(time.monotonic() - started, 30)

    def test_restart_refused(self):
        self.refused('Install first', lambda: headunit.restart(self.connect(), self.report))
        self.install()
        for answer in ('a software update is running: no reboot\n', ''):
            (self.car.root / 'answer-reboot').write_text(answer)
            self.refused('did not restart', lambda: headunit.restart(self.connect(), self.report))

    def test_uninstall(self):
        self.refused('Nothing of this project', lambda: headunit.uninstall(self.connect(), self.report))
        self.install()
        self.car.plugin('NbtAad4/ap.bak').write_text('x')
        headunit.uninstall(self.connect(), self.report)
        self.assertEqual(self.car.calls(), ['stop-all', 'restore'])
        self.assertFalse(self.car.path(PLUGINS).exists())

    def test_uninstall_cut_off(self):
        """The folder keeps its marker to the end, so that a second try still knows it"""
        self.install()
        self.car.pull = lambda command: 'rm -rf ' in command and '/*' not in command
        self.stops('connection', lambda: headunit.uninstall(self.connect(), self.report))
        self.assertEqual([path.name for path in self.car.plugin('NbtAad4').iterdir()], [headunit.MARKER])
        self.car.pull = lambda command: False
        headunit.uninstall(self.connect(), self.report)
        self.assertFalse(self.car.path(PLUGINS).exists())

    def test_uninstall_ticks(self):
        """An iPhone whose Telephone and Audio are still off in the car: the owner is told, since our program can no longer do it"""
        self.install()
        self.car.plugin('NbtAad4/phone-ticks.off').write_text('x')
        headunit.uninstall(self.connect(), self.report)
        self.assertIn('Telephone and Audio', ''.join(self.report.lines))

    def test_uninstall_leaves_other_entries(self):
        self.install()
        self.car.plugin('Other').mkdir()
        self.car.plugin('Other/file').write_text('x')
        headunit.uninstall(self.connect(), self.report)
        self.assertEqual(sorted(p.name for p in self.car.path(PLUGINS).iterdir()), [headunit.MARKER, 'Other'])

    def test_uninstall_waits_for_the_hotspot(self):
        self.install()
        self.car.plugin('NbtAad4/ap.bak').write_text('x')
        (self.car.root / 'stuck').write_text('x')
        self.refused('hotspot settings', lambda: headunit.uninstall(self.connect(), self.report))

    def test_logs(self):
        self.install()
        ram = self.car.path('/dev/shmem')
        vin = 'WBA' + '1A' * 7
        (ram / 'nbt-aad.log').write_text('hello psk=secret1 "password": "secret2" from 00:11:22:33:44:55 in %s, hotspot Direct-BMW 1A2B3\n' % vin)
        (ram / 'nbt-aad-id4-ap.cfg').write_text('secret3')
        (ram / 'other.log').write_text('not ours')
        kept = self.car.path(headunit.KEPT + '/now')
        kept.mkdir(parents=True)
        (kept / 'nbt-aad.log').write_text('before the restart psk=secret4 from 00:11:22:33:44:55\n')
        (kept / 'notes.txt').write_text('not ours')
        target = self.folder / 'logs.zip'
        headunit.save_logs(self.connect(), self.report, target)
        with zipfile.ZipFile(target) as archive:
            self.assertEqual(sorted(archive.namelist()), ['kept/now/nbt-aad.log', 'nbt-aad.log', 'overview.txt'])
            text = ''.join(archive.read(name).decode() for name in archive.namelist())
        self.assertIn('hello', text)
        self.assertIn('before the restart', text)
        self.assertIn('NBTevo_D15252I', text)
        for private in ('secret', '00:11:22', vin, '1A2B3'):
            self.assertNotIn(private, text)

    def test_logs_cut_off(self):
        """Half a zip is not left behind as if it were a whole one, and one that is there already stays"""
        self.install()
        for name in ('nbt-a.log', 'nbt-b.log'):
            (self.car.path('/dev/shmem') / name).write_text('x')
        target = self.folder / 'zips' / 'logs.zip'
        target.parent.mkdir()
        self.car.pull = lambda command: 'nbt-b.log' in command
        self.stops('connection', lambda: headunit.save_logs(self.connect(), self.report, str(target)))
        self.assertEqual(list(target.parent.iterdir()), [])
        target.write_text('an older one')
        self.stops('connection', lambda: headunit.save_logs(self.connect(), self.report, str(target)))
        self.assertEqual(target.read_text(), 'an older one')
        self.car.pull = lambda command: False
        headunit.save_logs(self.connect(), self.report, str(target))
        self.assertEqual([path.name for path in target.parent.iterdir()], ['logs.zip'])
        with zipfile.ZipFile(target) as archive:
            self.assertIn('overview.txt', archive.namelist())

    def test_logs_settings(self):
        """What the owner has chosen is in the overview, by name; the passwords in the same folder are not."""
        self.install()
        for name, text in (('NbtAad4/connection', 'cable\n'), ('NbtAad4/song-info.on', 'on\n'), ('NbtAad4/day.night', 'night\n'), ('NbtAad4/phone.front', 'off\n'), ('NbtAad4/cluster.noeta', 'on\n'),
                           ('NbtAad4/settings', 'NBT_CLUSTER=0\nNBT_AP_PSK=secret5\n'), ('NbtAad4/volume-bar.off', ''),
                           ('NbtCarPlay4/connection', 'bt\n'), ('NbtAad4/ap.key', 'secret6'), ('NbtAad4/ap.bak', 'secret7'),
                           ('NbtAad4/wifi.psk', 'secret8'), ('NbtAad4/start.guard', '1\n'),
                           ('NbtAad4/touchpad.on', ''), ('NbtAad4/start.early', ''), ('NbtAad4/keys-idrive', ''), ('NbtAad4/no-key-hold', ''),
                           ('NbtAad4/keyhold-crashed', ''), ('NbtAad4/cluster.third', 'yes\n'), ('NbtCarPlay4/sound-bluetooth', ''), ('NbtAad4/start.name', 'secret9')):
            self.car.plugin(name).write_text(text)
        text = self.overview()
        for line in ('NbtAad4/connection: cable', 'NbtAad4/song-info.on: on', 'NbtAad4/day.night: night', 'NbtAad4/phone.front: off', 'NbtAad4/cluster.noeta: on', 'NbtAad4/volume-bar.off: (empty)',
                     'NbtCarPlay4/connection: bt', 'NBT_CLUSTER=0', 'NbtAad4/touchpad.on:', 'NbtAad4/start.early:', 'NbtAad4/keys-idrive:',
                     'NbtAad4/no-key-hold:', 'NbtAad4/keyhold-crashed:', 'NbtAad4/cluster.third: yes', 'NbtCarPlay4/sound-bluetooth:'):
            self.assertIn(line, text)
        for private in ('secret', 'ap.key:', 'wifi.psk:', 'start.guard:'):
            self.assertNotIn(private, text)

    def test_logs_without_settings(self):
        self.assertIn('Nothing chosen', self.overview())

    def test_logs_network_name(self):
        """The program list shows the name the head unit gives itself on the network, with its hardware address in it."""
        line = b'4099: /bin/dhcp.client -idwc0 -anbH -hDIAGADR63BMWMAC001122334455\n'
        self.assertEqual(headunit.without_private(line), b'4099: /bin/dhcp.client -idwc0 -anbH -hDIAGADR63BMWMAC**********55\n')
        plain = b'machine 1.7.5 at 0x00112233445566, uuid 0000-0000-0000-001122334455\n'
        self.assertEqual(headunit.without_private(plain), plain)

    def test_logs_names_and_keys(self):
        """A name the owner gave the hotspot or a phone, the hotspot's key, and VINs that begin with LBV. All made up here."""
        log = (b"[Id4Bt] hotspot 'Eve's car' is on (uap0)\nresult=0 ssid='Eve's car' bssid='02:11:22:33:44:55' channel=36\n"
               b"keyindex=0 keylist={ 'abcd1234' }\nNBT_HOTSPOT_KEY=abcd1234\nkey='abcd1234' x\nname='Eve's iPhone' type=DevB\n"
               b"wifi: access point \"Eve's car\" up on channel 36, BSSID\nx LBV" + b'3A' * 7 + b" y\nname='AndroidAuto' uuidReg='1'\nkey=21 pressed\nssid='' x\n")
        clean = headunit.without_private(log)
        for private in (b'Eve', b'abcd1234', b'LBV'):
            self.assertNotIn(private, clean)
        for useful in (b"hotspot '***' is on (uap0)", b'channel=36', b'type=DevB', b'up on channel 36', b"name='AndroidAuto' uuidReg='1'", b'key=21 pressed', b"ssid='' x"):
            self.assertIn(useful, clean)

    def test_logs_network_name_of_the_adapter(self):
        """The name in wifi.conf, as CarPlay's log and nbt-wifi until 1.8 write it. Lines without a name stay as they are."""
        names = (b'  12.345 iap2: hotspot "%s" (channel 36) and its password for the iPhone\n   1.000 wifi: "%s", channel 6, country DE (./wifi.conf)\n'
                 b'   2.000 nbt-carplay: hotspot "%s" channel 36, 172.16.222.1:8082, up\n   3.000 wifi-link: access point "%s" on channel 36, BSSID\n')
        for name in (b"Eve's net", b'Eve "E" net', b'Eve channel 7'):
            self.assertEqual(headunit.without_private(names.replace(b'%s', name)), names.replace(b'%s', b'***'))
        plain = (b'wifi: channel 36, country DE (./wifi.conf)\nwifi: access point up on channel 36, BSSID ..55, WPA2-PSK (CCMP)\nnbt-carplay: waiting for the hotspot (./cp.cfg, uap0)\n'
                 b'[Id4Bt] ready: the hotspot is on, Android Auto is off\nwifi: radio on, channel 36 (5180 MHz) set; receiving\nwifi: line 2: unknown key "chanel"\n'
                 b'pair: asking the iPhone (answer "Trust" on it, with the passcode if it asks)\n[Id4Bt] the car\'s hotspot is in use: nothing changed\n')
        self.assertEqual(headunit.without_private(plain), plain)
        self.assertEqual(headunit.without_private(b'x X4X' + b'3A' * 7 + b' y'), b'x ***VIN*** y')

    def test_logs_iphone(self):
        """Versions up to 1.7.6 wrote an iPhone's address, device number and name into CarPlay's log. All made up here."""
        log = (b'   30.663 iap2: <- 4e0e (57 bytes)\n      iap2: wireless CarPlay (51 bytes):\n        00 16 00 00 30 30 3a 31 31 3a\n        32 32 3a 33 33 00\n'
               b'      iap2: CarPlay availability (78 bytes):\n        00 26 00 00 30 30 3a 31\n   30.664 iap2: wireless CarPlay available: yes\n'
               b'   89.368 airplay: pair-setup M5: iPhone 00000000-0000-0000-0000-0011223344ab paired\n'
               b'   89.886 airplay: SETUP {name: "Eve "E" Doe", osName: "iPhone OS", sessionUUID: "F3D9AD64-1111", model: "iPhone16,2"}\n'
               b'   89.886 airplay: iPhone "Eve "E" Doe" (iPhone16,2, 00:11:22:33:44:ab)\n   10.000 usb: NCM MAC address 0011223344ab\n'
               b'      ncm: transfer in (128 bytes):\n        4e 43 4d 48 5a 5b 5c 5d\n   10.100 ncm: up\n   10.200 airplay: connection from [fe80::211:22ff:fe33:44ab]:50123\n')
        clean = headunit.without_private(log)
        for private in (b'32 32', b'31', b'30 30', b'5a 5b', b'211:22ff', b'0011223344', b'Eve', b'Doe', b'F3D9AD64'):
            self.assertNotIn(private, clean)
        for useful in (b'wireless CarPlay (51 bytes): (left out)', b'availability (78 bytes): (left out)', b'available: yes', b'iPhone ..ab paired', b'osName: "iPhone OS"',
                       b'(iPhone16,2, xx:xx:xx:xx:xx:ab)', b'NCM MAC address ..ab', b'transfer in (128 bytes): (left out)', b'ncm: up', b'from [fe80::..ab]:50123'):
            self.assertIn(useful, clean)
        self.assertEqual(headunit.without_private(b' 30 30 3a\n        31 31\n   1.0 link up\n'), b'(left out)\n   1.0 link up\n')

    def test_logs_streets_and_songs(self):
        """Where somebody drives and what they hear is nobody's business: neither from the files in RAM nor from logs until 1.6. All made up here."""
        self.install()
        ram = self.car.path('/dev/shmem')
        for name, text in (('nbt-aad-nav.state', 'seq=4\nstatus=1\ntype=8\ndist_m=420\nroad=Long Street\ntype2=7\nroad2=Short Lane\nexit=0\n'),
                           ('nbt-carplay-nav.state', 'seq=9\nstatus=1\nroad=\nroad2=Short Lane\n'), ('nbt-carplay-media.state', 'state=1\ntitle=A Song\nartist=A Singer\nalbum=A Record\n'),
                           ('nbt-aad-id4-cluster.log', "[cluster] street 'Long 'Old' Street', distance '400'\n[cluster] street '', distance '300'\n"
                                                       "[cluster] big arrow: type 8 (420 m) exit 0, next: type 7 'Short Lane'\n[cluster] big arrow: type 9 (20 m) exit 0, next: type 0 ''\n"),
                           ('nbt-aad-id4-cp.log', '  1.0 iap2: manoeuvre 5202 (40 bytes):\n        00 0c 00 00 53 68 6f 72 74\n  1.1 iap2: route guidance state 1\n')):
            (ram / name).write_text(text)
        target = self.folder / 'logs.zip'
        headunit.save_logs(self.connect(), self.report, target)
        with zipfile.ZipFile(target) as archive:
            saved = {name: archive.read(name).decode().replace('\r', '') for name in archive.namelist()}
        text = ''.join(saved.values())
        for private in ('Long', 'Old', 'Short', 'Song', 'Singer', 'Record', '53 68'):
            self.assertNotIn(private, text)
        self.assertEqual(saved['nbt-aad-nav.state'], 'seq=4\nstatus=1\ntype=8\ndist_m=420\nroad=***\ntype2=7\nroad2=***\nexit=0\n')
        self.assertEqual(saved['nbt-carplay-nav.state'], 'seq=9\nstatus=1\nroad=\nroad2=***\n')
        self.assertEqual(saved['nbt-aad-id4-cluster.log'], "[cluster] street '***', distance '400'\n[cluster] street '', distance '300'\n"
                         "[cluster] big arrow: type 8 (420 m) exit 0, next: type 7 '***'\n[cluster] big arrow: type 9 (20 m) exit 0, next: type 0 ''\n")
        self.assertIn('(left out)', saved['nbt-aad-id4-cp.log'])
        self.assertIn('route guidance state 1', saved['nbt-aad-id4-cp.log'])

    def overview(self):
        target = self.folder / 'logs.zip'
        headunit.save_logs(self.connect(), self.report, target)
        with zipfile.ZipFile(target) as archive:
            self.assertNotIn('io-usb', ''.join(archive.namelist()))
            return archive.read('overview.txt').decode()

    def test_logs_usb_program(self):
        """Save logs says whether the head unit takes adapters with Bluetooth, gives nothing of BMW's away and changes nothing."""
        self.install()
        self.assertIn('io-usb was not found', self.overview())
        program = self.car.path('/proc/boot/io-usb')
        program.parent.mkdir(parents=True)
        program.write_bytes(b'\x7fELF BMW-CODE\0DATE=2014/11/12-13:27:36-EST\0VERSION=650SP1-1\0')
        text = self.overview()
        self.assertIn('Adapters with Bluetooth in them: taken, it has no check', text)
        self.assertIn('nothing about USB', text)
        program.write_bytes(program.read_bytes() + b'%s: Endpoint has wMaxPacketSize of zero\0')
        (self.car.root / 'slog').write_text('Dec 28 10:00:00 2 12 0 CLASS_ResolveConfiguration: Endpoint has wMaxPacketSize of zero\n'
                                            'Dec 28 10:00:00 2 12 0 bad device insert from 00:11:22:33:44:55\n'
                                            'Dec 28 10:00:01 5 99 0 phone of Somebody, Some Street 1\n')
        before = self.car.files()
        text = self.overview()
        self.assertEqual(self.car.files(), before)
        self.assertIn('Adapters with Bluetooth in them: not known, it looks at them', text)
        self.assertIn('DATE=2014/11/12-13:27:36-EST, VERSION=650SP1-1', text)
        self.assertIn('bad device insert', text)
        with mock.patch.object(headunit, 'USB_TAKES', (hashlib.sha256(program.read_bytes()).hexdigest(),)):
            self.assertIn('Adapters with Bluetooth in them: taken, this USB program is known', self.overview())
        for private in ('Somebody', '00:11:22', 'BMW-CODE'):
            self.assertNotIn(private, text)

    def test_logs_usb_program_elsewhere(self):
        """The USB program is looked for on the head unit's own side, where its links lead to the right place, and by a search at last."""
        self.install()
        for place in ('/boot/bin/io-usb', '/usr/lib/somewhere/io-usb'):
            program = self.car.path(place)
            program.parent.mkdir(parents=True)
            program.write_bytes(b'\x7fELF Endpoint has wMaxPacketSize of zero\0')
            text = self.overview()
            self.assertIn('Adapters with Bluetooth in them: not known, it looks at them', text)
            self.assertIn(place + ': ', text)
            self.assertFalse([c for c in self.car.commands if 'io-usb' in c and not c.startswith('on -f /net/hu-omap ')])
            program.unlink()

    def test_logs_idrive_places(self):
        """Save logs asks our program where the buttons' places are in this iDrive; an older version of ours cannot say, and says so."""
        self.install()
        answer = self.car.root / 'answer-idrive-places'
        answer.write_text("start usb|wlan|bt|stick [NBT_NAME=value ...], restart\n")
        self.assertIn('cannot look for them', self.overview())
        answer.write_text('iDrive: 3D1999 Build 77\na key: 1 found\n  00151c78 size 38c crc d0380771 calls 24:0010ff94 60:001334d4\n')
        before = self.car.files()
        text = self.overview()
        self.assertEqual(self.car.files(), before)
        self.assertIn('--- Places for the buttons in iDrive\niDrive: 3D1999 Build 77\na key: 1 found\n'
                      '  00151c78 size 38c crc d0380771 calls 24:0010ff94 60:001334d4', text)
        self.assertEqual(self.car.calls()[-1], 'idrive-places')
        real = headunit.HeadUnit.on_omap

        def silent(unit, command, **options):
            if command.endswith(' idrive-places'):
                raise Problem('The head unit did not answer in time')
            return real(unit, command, **options)
        with mock.patch.object(headunit.HeadUnit, 'on_omap', silent):
            self.assertIn('Not all could be read', self.overview())

    def test_logs_without_system_log(self):
        """The logs are saved also when the system log cannot be read."""
        self.install()
        real = headunit.HeadUnit.on_omap

        def silent(unit, command, **options):
            if command == 'sloginfo':
                raise Problem('The head unit did not answer in time')
            return real(unit, command, **options)
        with mock.patch.object(headunit.HeadUnit, 'on_omap', silent):
            text = self.overview()
        self.assertIn('Not all could be read', text)
        self.assertIn('--- Programs', text)


class Package(Base):
    def test_damaged(self):
        path = self.folder / 'package' / FILES[0]
        path.write_bytes(path.read_bytes() + b'x')
        with self.assertRaisesRegex(Problem, 'damaged'):
            headunit.load_package(self.folder / 'package')
        path.unlink()
        with self.assertRaisesRegex(Problem, 'cannot be read'):
            headunit.load_package(self.folder / 'package')

    def test_make_refuses(self):
        with self.assertRaisesRegex(SystemExit, 'path of this PC'):
            make_package.make(build_output(self.folder / 'a', filling=rb'C:\Users\somebody\x'), self.folder / 'p')
        built = build_output(self.folder / 'b')
        (built / 'carplay' / 'nbt-carplay').write_bytes(b'MZ')
        with self.assertRaisesRegex(SystemExit, 'Not a program'):
            make_package.make(built, self.folder / 'p')
        (built / 'carplay' / 'nbt-carplay').unlink()
        with self.assertRaisesRegex(SystemExit, 'Missing'):
            make_package.make(built, self.folder / 'p')
        self.assertFalse((self.folder / 'p').exists())


class ByHand(Base):
    def test_zip(self):
        """The download for an installation by hand: install and remove with its menu.sh, as its README.txt says."""
        with zipfile.ZipFile(make_zip.make(self.folder / 'package', self.folder)) as archive:
            archive.extractall(self.folder)
            top = self.folder / archive.namelist()[0].split('/')[0]
            modes = {entry.filename.split('/', 1)[1]: entry.external_attr >> 16 & 0o777 for entry in archive.infolist()}
        for name, data in self.package[1].items():
            self.assertEqual((top / name).read_bytes(), data, name)
            self.assertEqual(modes[name], 0o755 if headunit.is_program(name) else 0o644, name)
        self.assertEqual((top / 'NbtAad4/VERSION').read_text().strip(), self.package[0])
        (self.folder / 'ssh.py').write_text(SSH)
        (self.folder / 'bin').mkdir()
        stand_in = self.folder / 'bin' / 'ssh'
        stand_in.write_bytes(('#!/bin/sh\nfor last; do :; done\nexec "%s" "%s" %d %s "$last"\n' % (
            Path(sys.executable).as_posix(), (self.folder / 'ssh.py').as_posix(), self.car.port, PASSWORD)).encode())
        stand_in.chmod(0o755)
        path = os.pathsep.join([str(self.folder / 'bin'), str(Path(SHELL).parent), os.environ['PATH']])
        readme = (top / 'README.txt').read_text()

        def menu(*words, entry=''):
            self.assertIn('./menu.sh ' + ' '.join(words), readme)
            done = subprocess.run([str(Path(SHELL).with_name(Path(SHELL).name.replace('sh', 'bash', 1))), 'menu.sh', *words], cwd=top, text=True,
                                  env={**os.environ, 'PATH': path, 'SOCK': 'x', 'HOST': 'root@x', 'ENTRY': entry, 'MSYS_NO_PATHCONV': '1'},
                                  capture_output=True, stdin=subprocess.DEVNULL)
            self.assertEqual(done.returncode, 0, done.stdout + done.stderr)

        menu('install', 'NbtAad4')
        menu('install-aa', 'NbtAad4/nbt-aad-id4')
        menu('install', 'NbtCarPlay4')
        menu('install-carplay', 'NbtAad4/nbt-carplay')
        menu('install-wifi', 'NbtAad4/nbt-wifi', 'NbtAad4/wifi')
        for name, data in self.package[1].items():
            self.assertEqual(self.car.plugin(name).read_bytes(), data, name)
        self.car.commands.clear()
        self.install()                              # the installer knows it, and has nothing to copy
        self.assertFalse([command for command in self.car.commands if '.new' in command])
        menu('remove', entry='carplay')
        menu('remove-aa')
        menu('remove')
        self.assertFalse(self.car.path(PLUGINS).exists())


class Door:
    """something with an open SSH port that says this, and remembers what it was told"""

    def __init__(self, address, says, port=0):
        self.heard, self.visits, self.says = b'', 0, says
        self.door = socket.create_server((address, port))
        self.port = self.door.getsockname()[1]
        threading.Thread(target=self.serve, daemon=True).start()

    def serve(self):
        while True:
            try:
                visitor = self.door.accept()[0]
            except OSError:
                return
            self.visits += 1
            with visitor:
                visitor.settimeout(5)
                try:
                    visitor.sendall(self.says)
                    while part := visitor.recv(1000):
                        self.heard += part
                except OSError:
                    pass


class Search(unittest.TestCase):
    """The search for the head unit's address. The cable is this PC's own network 127.0.x.x"""
    CABLE = ('127.0.0.1', 7)

    def setUp(self):
        for name, value in (('NET', '127.0.'), ('USUAL', ('127.0.199.99', '127.0.199.119')), ('neighbours', lambda index: [])):
            patch = mock.patch.object(finder, name, value)
            patch.start()
            self.addCleanup(patch.stop)

    def door(self, address, says=QNX.encode() + b'\r\n', port=0):
        door = Door(address, says, port)
        self.addCleanup(door.door.close)
        patch = mock.patch.object(finder, 'PORT', door.port)
        patch.start()
        self.addCleanup(patch.stop)
        return door

    def test_usual_address(self):
        door = self.door('127.0.199.99')
        self.assertEqual(finder.choose(finder.near(self.CABLE)), ('127.0.199.99', 'Head unit found at 127.0.199.99'))
        time.sleep(0.2)
        self.assertEqual((door.visits, door.heard), (1, b''))       # one look, and not a byte was sent

    def test_not_far_from_it(self):
        self.door('127.0.199.7')
        self.assertEqual(finder.choose(finder.near(self.CABLE))[0], '127.0.199.7')

    def test_one_that_answered_before(self):
        self.door('127.0.44.5')
        self.assertEqual(finder.near(self.CABLE), [])
        with mock.patch.object(finder, 'neighbours', lambda index: ['127.0.44.5'] if index == 7 else []):
            self.assertEqual(finder.choose(finder.near(self.CABLE))[0], '127.0.44.5')

    def test_anywhere(self):
        self.door('127.0.2.200')
        parts = []
        self.assertEqual(finder.choose(finder.everywhere(self.CABLE, progress=parts.append))[0], '127.0.2.200')
        self.assertEqual(parts[0], 0)
        self.assertLess(len(parts), 8)                              # it stops where it finds one

    def test_all_addresses(self):
        with mock.patch.object(finder, 'knock_all', lambda own, addresses, *_: addresses):
            tried = finder.everywhere(self.CABLE)
        self.assertEqual((len(tried), len(set(tried)), tried[0], tried[-1]), (65533, 65533, '127.0.0.2', '127.0.255.254'))

    def test_stopped(self):
        self.door('127.0.2.200')
        self.assertEqual(finder.everywhere(self.CABLE, lambda: True), [])

    def test_another_computer(self):
        """a PC with SSH on the same cable is told, but not filled in: the password must not go there"""
        first = self.door('127.0.199.20', b'SSH-2.0-OpenSSH_for_Windows_9.5\r\n')
        address, text = finder.choose(finder.near(self.CABLE))
        self.assertEqual(address, '')
        self.assertIn('127.0.199.20, but it does not look like', text)
        self.door('127.0.199.30', port=first.port)
        self.assertEqual(finder.choose(finder.near(self.CABLE))[0], '127.0.199.30')

    def test_two_head_units(self):
        first = self.door('127.0.199.99')
        self.door('127.0.199.119', port=first.port)
        address, text = finder.choose(finder.near(self.CABLE))
        self.assertEqual(address, '')
        self.assertIn('More than one answers: 127.0.199.99, 127.0.199.119', text)

    def test_strange_answers(self):
        for says in (b'', b'\x1b]0;\xff\x00' * 500 + b'\n', b'x' * 70000):
            door = self.door('127.0.199.8', says)

            with mock.patch.object(finder, 'USUAL', ('127.0.199.8',)):
                found = finder.near(self.CABLE) if says else []
            if says:
                self.assertTrue(set(found[0][1]) <= set(map(chr, range(32, 127))) and len(found[0][1]) <= 80)
            door.door.close()

    @unittest.skipUnless(sys.platform == 'win32', 'asks Windows')
    def test_name_of_an_adapter(self):
        own = {socket.inet_ntoa(row[0]): row[1] for row in finder.rows(finder.windows_table('GetIpAddrTable'), '<4sIIIIHH')}
        name = finder.adapter_name(own['127.0.0.1'])
        self.assertTrue(name and name.isprintable(), name)
        self.assertEqual(finder.adapter_name(0x7ffffff0), '')
        self.assertIn('\n\n%s\n\n' % name, app.no_answer('169.254.199.99', '169.254.7.7', own['127.0.0.1']))
        self.assertIn('\n\n169.254.7.7\n\n', app.no_answer('169.254.199.99', '169.254.7.7', 0x7ffffff0))     # better than nothing

    @unittest.skipUnless(sys.platform == 'win32', 'reads the tables of Windows')
    def test_tables_of_windows(self):
        """only a wired network without a router, with its cable in; and on it only what really answered"""
        def line(address, index, state=1):
            return struct.pack('<4sIIIIHH', socket.inet_aton(address), index, 0, 0, 0, 0, state)

        def seen(address, index, kind=3, hardware=b'\x02\0\0\0\0\x01'):
            return struct.pack('<II8s4sI', index, len(hardware), hardware, socket.inet_aton(address), kind)
        places = [line('192.168.1.5', 3), line('169.254.10.1', 4), line('169.254.20.1', 5, 9), line('169.254.30.1', 6), line('169.254.40.1', 8)]
        devices = [seen('169.254.1.1', 4), seen('169.254.1.2', 4, 2), seen('169.254.1.3', 9), seen('169.254.1.4', 4, hardware=bytes(6)),
                   seen('169.254.255.255', 4, 4), seen('224.0.0.22', 4, 4), seen('192.168.1.1', 4)]
        tables = {'GetIpAddrTable': places, 'GetIpNetTable': devices}
        self.assertTrue(finder.windows_table('GetIpAddrTable'))     # the real one can be read
        self.assertIn('127.0.0.1', [socket.inet_ntoa(row[0]) for row in finder.rows(finder.windows_table('GetIpAddrTable'), '<4sIIIIHH')])
        with mock.patch.object(finder, 'NET', '169.254.'), \
                mock.patch.object(finder, 'windows_table', lambda name: struct.pack('<I', len(tables[name])) + b''.join(tables[name])), \
                mock.patch.object(finder, 'adapter_type', {4: 6, 5: 6, 6: 71, 8: 53}.get):
            self.assertEqual(finder.cables(), [('169.254.10.1', 4)])
            self.assertEqual(self.real_neighbours(4), ['169.254.1.1'])

    real_neighbours = staticmethod(finder.neighbours)


class WindowTest(Base):
    def setUp(self):
        super().setUp()
        patch = mock.patch.object(finder, 'cables', lambda: [])     # the tests never search a real network
        patch.start()
        self.addCleanup(patch.stop)

    @staticmethod
    def window():
        app.KEPT.append(app.Window())
        return app.KEPT[-1]

    def test_search(self):
        """The window fills in the address by itself, leaves a typed one alone, tries all addresses if it has to, and stops when a job starts"""
        car = Car(self.folder / 'far', '127.0.3.9')
        self.addCleanup(car.close)
        noise = logging.getLogger('paramiko')                       # the pretend head unit complains about visitors without a login
        self.addCleanup(noise.setLevel, noise.level)
        noise.setLevel(logging.CRITICAL + 1)
        cables, close = [], ['127.0.3.9']
        real = headunit.HeadUnit
        with mock.patch.object(finder, 'NET', '127.0.'), mock.patch.object(finder, 'USUAL', ('127.0.199.99',)), \
                mock.patch.object(finder, 'PORT', car.port), mock.patch.object(finder, 'cables', lambda: cables), \
                mock.patch.object(finder, 'neighbours', lambda index: close), \
                mock.patch.object(app, 'PACKAGE', self.folder / 'package'), \
                mock.patch.object(headunit, 'HeadUnit', lambda host, password, **more: real(host, password, car.port, **more)):
            window = self.window()
            window.boxes = mock.Mock()

            def until(ready):
                ends = time.monotonic() + 40
                while not ready() and time.monotonic() < ends:
                    window.root.update()
                    time.sleep(0.01)
                self.assertTrue(ready(), window.hint['text'])

            until(lambda: 'No car on the cable' in window.hint['text'])
            self.assertEqual(window.host.get(), app.HOST)
            cables.append(('127.0.0.1', 7))                         # the cable is plugged in later
            until(lambda: 'found at 127.0.3.9' in window.hint['text'])
            self.assertEqual(window.host.get(), '127.0.3.9')

            close.clear()                                           # now only the search of all addresses can find it
            window.host.delete(0, 'end')
            window.host.insert(0, '10.0.0.1')
            window.search()
            until(lambda: 'Searching all addresses' in window.hint['text'])
            until(lambda: 'you typed another address' in window.hint['text'])
            self.assertEqual(window.host.get(), '10.0.0.1')
            window.host.delete(0, 'end')                            # an empty one is filled in
            window.search()
            until(lambda: window.host.get() == '127.0.3.9')

            window.host.delete(0, 'end')                            # typed, and the search finds the same one
            window.host.insert(0, '127.0.3.9')
            window.filled = app.HOST
            window.search()
            until(lambda: 'found at' in window.hint['text'])
            self.assertNotIn('another address', window.hint['text'])

            window.password.insert(0, 'wrong')
            window.known = False
            window.search()
            window.start('install')
            self.assertTrue(window.halt.is_set())
            until(lambda: not window.busy)
            self.assertEqual(window.status['text'], 'Stopped')
            self.assertFalse(window.halt.is_set())                  # not found yet and it failed: the search goes on
            window.password.delete(0, 'end')
            window.password.insert(0, PASSWORD)
            window.start('install')
            until(lambda: not window.busy)
            self.assertEqual(window.status['text'], 'Done', window.text.get('1.0', 'end'))
            self.assertTrue(window.halt.is_set())
            self.assertEqual(car.calls(), ['reboot'])
            self.assertEqual(window.ways, {'127.0.3.9': '127.0.0.1'})

            calls = len(car.transports)                             # the cable comes out: the password goes nowhere else
            window.ways['127.0.3.9'] = '203.0.113.9'                # an address this PC does not have any more
            window.known = True
            with mock.patch.object(app.Window, 'seek', lambda window, halt: None):
                window.start('check')
                until(lambda: not window.busy)
            self.assertIn('No connection', window.text.get('1.0', 'end'))
            self.assertEqual(len(car.transports), calls)
            self.assertFalse(window.boxes.askyesno.call_args[0][0] == 'No answer')
            self.assertIn('Looking for', window.hint['text'])       # and the search starts again
            window.search()
            until(lambda: 'found at' in window.hint['text'])
            self.assertEqual(window.ways, {'127.0.3.9': '127.0.0.1'})

            window.ways.clear()                                     # only typed, and the only adapter is not the car's
            cables[:] = [('203.0.113.9', 7)]
            for yes, status in ((False, 'Stopped'), (True, 'Done')):
                window.boxes.askyesno.reset_mock()
                window.boxes.askyesno.side_effect = lambda title, *_, **__: yes if title == 'No answer' else True
                with mock.patch.object(app.Window, 'seek', lambda window, halt: None):
                    window.start('uninstall')
                    until(lambda: not window.busy)
                self.assertEqual(window.status['text'], status)
                self.assertEqual([call[0][0] for call in window.boxes.askyesno.call_args_list if 'root password' in call[0][1]], ['No answer'])
            with mock.patch.object(finder, 'cables', mock.Mock(side_effect=OSError)):
                window.search()
                until(lambda: 'Please type the address' in window.hint['text'])
            window.root.destroy()

    def test_command_line_finds_it(self):
        with mock.patch.object(finder, 'cables', lambda: [('127.0.0.1', 7)]), mock.patch('builtins.print'):
            with mock.patch.object(finder, 'near', lambda cable: [('169.254.8.8', QNX)]):
                self.assertEqual(app.find(), ('169.254.8.8', '127.0.0.1'))
            with mock.patch.object(finder, 'near', lambda cable: [('169.254.8.8', 'SSH-2.0-other')]):
                self.assertEqual(app.find(), (app.HOST, ''))
        self.assertEqual(app.find(), (app.HOST, ''))

    def test_whole_installation(self):
        try:
            import tkinter
            tkinter.Tk().destroy()
        except Exception as error:
            self.skipTest('no screen: %s' % error)
        real, port = headunit.HeadUnit, self.car.port
        with mock.patch.object(app, 'PACKAGE', self.folder / 'package'), \
                mock.patch.object(headunit, 'HeadUnit', lambda host, password, **more: real(host, password, port, **more)):
            window = self.window()
            questions = []
            window.boxes = mock.Mock()
            window.boxes.askyesno.side_effect = lambda title, *_, **__: questions.append(title) or True

            def job(name):
                window.start(name)
                ends = time.monotonic() + 60
                while window.busy and time.monotonic() < ends:
                    window.root.update()
                    time.sleep(0.01)
                return window.text.get('1.0', 'end'), window.status['text']

            window.host.delete(0, 'end')
            window.host.insert(0, '127.0.0.1')
            window.start('install')                             # without a password nothing starts
            self.assertFalse(window.busy)
            window.password.insert(0, 'wrong')
            self.assertIn('did not accept the password', job('install')[0])
            window.password.delete(0, 'end')
            window.password.insert(0, PASSWORD)
            self.car.path(headunit.SOFTWARE).write_text('NBTevo_X99999Z\n')
            text, status = job('install')
            self.assertEqual(status, 'Done', text)
            self.assertIn('New software version', questions)
            self.assert_installed(self.package)
            self.assertEqual(self.car.calls(), ['reboot'])
            self.assertNotIn(PASSWORD, text)

            window.switch.invoke()                              # without the files for USB Wi-Fi adapters
            questions.clear()
            text, status = job('install')
            self.assertEqual(status, 'Done', text)
            self.assertIn('Left out, as you chose', text)
            self.assertNotIn('USB Wi-Fi adapters', questions)
            self.assertFalse(self.car.plugin('NbtAad4/nbt-wifi').exists())
            window.switch.invoke()                              # the switch is on again, as in a new window: now it asks
            self.assertIn('Left out, as you chose', job('install')[0])
            self.assertIn('USB Wi-Fi adapters', questions)
            window.boxes.askyesno.side_effect = lambda title, *_, **__: title != 'USB Wi-Fi adapters'
            self.assertEqual(job('install')[1], 'Done')
            self.assert_installed(self.package)
            self.assertEqual(job('uninstall')[1], 'Done')
            self.assertFalse(self.car.path(PLUGINS).exists())
            window.root.destroy()

    def test_trips_moved_is_not_done(self):
        """After moving the trips nothing is installed: the window does not say Done"""
        window = self.window()
        with mock.patch.object(headunit, 'HeadUnit', mock.MagicMock()), mock.patch.object(headunit, 'load_package', lambda folder: self.package), \
                mock.patch.object(headunit, 'install', lambda *_: False), mock.patch.object(headunit, 'restart', lambda *_: None):
            window.work('install', '10.0.0.1', PASSWORD, None, False)
        while not window.inbox.empty():
            window.inbox.get()()
        self.assertEqual(window.status['text'], 'Not installed yet')
        lines = window.text.get('1.0', 'end').strip().splitlines()
        self.assertEqual(lines[-1], 'Not installed yet')
        window.root.destroy()

    def test_close(self):
        """Closed in the middle of an installation: the question says what not to do"""
        window = self.window()
        window.boxes = mock.Mock()
        window.boxes.askyesno.return_value = False
        for job, warned in (('install', True), ('logs', False)):
            window.busy = job
            window.close()
            self.assertEqual('do not restart the head unit' in window.boxes.askyesno.call_args[0][1], warned, job)
        window.busy = ''
        window.boxes.askyesno.reset_mock()
        window.close()                                              # nothing runs: no question
        self.assertFalse(window.boxes.askyesno.called)

    def test_switch(self):
        """It slides to the right for on and back for off, turns round on the way, and does nothing while a job runs."""
        window = self.window()
        switch = window.switch

        def rest():
            ends = time.monotonic() + 5
            while switch.waits and time.monotonic() < ends:
                window.root.update()
                time.sleep(0.002)
            return switch.place, window.adapters.get(), switch.word['text'], 'bold' in str(switch.text['font']), switch.text['fg'] == window.INK

        off, on = (0, False, 'Off', False, False), (switch.STEPS, True, 'On', True, True)      # on: bold; off: grey
        self.assertEqual(rest(), on)                            # a new window installs all
        switch.invoke()
        self.assertEqual(rest(), off)
        switch.invoke()
        self.assertEqual(switch.place, 1)                       # on its way, not there at once
        self.assertEqual(rest(), on)
        switch.invoke()
        switch.invoke()
        self.assertEqual(rest(), on)
        for way in ('<Button-1>', '<space>'):
            self.assertTrue(switch.frame.bind(way))
        switch.configure(state='disabled')
        switch.invoke()
        self.assertEqual(rest(), on[:-1] + (False,))
        switch.configure(state='normal')
        switch.invoke()
        self.assertEqual(rest(), off)
        colour = lambda place, x: switch.pictures[place].get(x, switch.pictures[place].height() // 2)
        width, knob = switch.pictures[0].width(), switch.pictures[0].height() // 2
        self.assertEqual((colour(0, knob), colour(switch.STEPS, width - knob - 1)), ((255, 255, 255),) * 2)
        self.assertEqual('#%02x%02x%02x' % colour(switch.STEPS, knob), window.BLUE)
        window.root.destroy()

    def test_contact(self):
        """Each button opens its chat, and one whose app is missing says so."""
        window = self.window()
        window.root.withdraw()
        window.boxes, opened = mock.Mock(), []
        with mock.patch.object(app.os, 'startfile', opened.append, create=True), mock.patch.object(app.webbrowser, 'open', opened.append):
            with mock.patch.object(app, 'can_open', lambda link: True):
                for button in window.contacts.values():
                    button.invoke()
            self.assertEqual(opened, [link for _, link, _ in app.CONTACT])
            with mock.patch.object(app, 'can_open', lambda link: not link.startswith('viber')):
                window.contacts['Viber'].invoke()
        self.assertEqual(len(opened), 3)
        self.assertIn('Viber', window.boxes.showinfo.call_args[0][1])
        self.assertTrue(app.can_open('https://example.invalid'))
        window.root.destroy()


if __name__ == '__main__':
    unittest.main()
