# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Kordoff @ Cars Done
"""What the installer does on an NBT Evo with iDrive 4, over SSH. No window here: see app.py.

SSH ends on the processor hu-jacinto. iDrive and our programs are on hu-omap: its files are under OMAP, and "on -f OMAP CMD" runs
a command there. Everything goes into two folders in iDrive's writable data. Nothing of BMW's is changed, with one exception, and only
after a yes: the navigation's recorded trips are moved to the hard disk if they fill the disk our files go to (move_trips)."""
import hashlib
import json
import os
import re
import shlex
import socket
import time
import zipfile
from pathlib import Path

import paramiko

OMAP = '/net/hu-omap'
DATA = '/fs/sda1/opt/hmi/data/ID4'          # on hu-omap this is also /var/opt/hmi/data/rw
PLUGINS = DATA + '/Plugins'
FOLDERS = ('NbtAad4', 'NbtCarPlay4')
SCRIPT = PLUGINS + '/NbtAad4/aa.sh'
HOTSPOT_COPY = PLUGINS + '/NbtAad4/ap.bak'  # there while the car's own hotspot settings are not back
TICKS = PLUGINS + '/NbtAad4/phone-ticks.off'  # there while an iPhone's Telephone and Audio are off for CarPlay's own sound
MARKER = '.installed-by-nbt-aad'            # the same as menu.sh's: only folders with it are ours
RAM = '/dev/shmem'
KEPT = PLUGINS + '/NbtAad4/logs'            # logs on the disk, of this start of the head unit and the two before
SOFTWARE = '/fs/sda0/opt/sys/etc/nbt_version.txt'
DISK = '/fs/sda1'                           # where DATA is
SPARE = 1024                                # KB that stay free after copying: settings, and what iDrive writes itself
TRIPS = DISK + '/opt/nav'                   # here the navigation records the trips; the files can fill the disk
TRIP_FILES = re.compile(r'^-.*\s(\d+)\s+\w{3}\s+\d+\s+[\d:]+\s+((?:trails|trips)\.sqlite(?:-journal|-wal|-shm)?)\s*$', re.M)     # of ls -l
HARD_DISK = '/mnt/quota/mm'
TRIPS_COPY = HARD_DISK + '/nbt-backup-nav'  # if it is there already: with a number behind it
HARD_DISK_SPARE = 200 * 1024                # KB that stay free there
KNOWN_SOFTWARE = ('NBTevo_C14484J', 'NBTevo_D15182I', 'NBTevo_D15252I', 'NBTevo_E15351B', 'NBTevo_E15413A', 'NBTevo_E15501A',
                  'NBTevo_E16072A', 'NBTevo_E16202A', 'NBTevo_E16382A', 'NBTevo_E17235A')      # head unit software this project ran on

ENTRY = ('lib%s.so', '%s.xml', '%s_ALL_Texts.zip', '%s_ALL_Images.zip', '%s.manifest')
# in the order in which they are switched over: iDrive looks for .manifest, so those two come last
OLD_FIRMWARE = ('mt7610u.bin', 'mt7662.bin', 'mt7662_rom_patch.bin', 'rtl8188eufw.bin', 'rtl8821aufw.bin', 'rtw8812a_fw.bin',
                'rtw8814a_fw.bin', 'rtw8821c_fw.bin', 'rtw8822b_fw.bin', 'rtw8822c_fw.bin')    # up to 1.7 beta; now all in one file
WIFI = ['NbtAad4/nbt-wifi', 'NbtAad4/wifi/wifi-firmware.pack']      # for USB Wi-Fi adapters: left out when there is no room, or by choice
NO_WIFI = PLUGINS + '/NbtAad4/no-wifi-files'                        # there: left out by choice. The next update asks about it
FILES = ['NbtAad4/nbt-aad-id4', 'NbtAad4/nbt-carplay'] + WIFI + ['NbtAad4/aa.sh']
FILES += ['%s/%s' % (folder, name % folder) for name in ENTRY for folder in FOLDERS]


class Problem(Exception):
    """Something the person at the laptop has to know. The text is shown as it is."""


class DiskFull(Problem):
    """missing: the KB that are too few"""
    missing = 0


def is_program(name):
    return name.endswith(('.so', '.sh', '/nbt-aad-id4', '/nbt-carplay', '/nbt-wifi'))


def load_package(folder):
    """(version, {name: bytes}). Refuses a package that is not complete or was damaged."""
    try:
        listing = json.loads((Path(folder) / 'package.json').read_text(encoding='utf-8'))
        if sorted(listing['files']) != sorted(FILES):
            raise Problem('The package does not have the files it should have.')
        files = {}
        for name in FILES:
            files[name] = (Path(folder) / name).read_bytes()
            if hashlib.sha256(files[name]).hexdigest() != listing['files'][name]:
                raise Problem('The package is damaged: ' + name)
        return re.sub(r'[^\w. -]', '', listing['version']), files
    except (OSError, ValueError, KeyError, TypeError, AttributeError) as error:
        raise Problem('The package cannot be read: %s' % error) from error


class Report:
    """Where a job tells how far it is. The window has its own."""

    def log(self, text):
        print(text)

    def progress(self, fraction, text):     # fraction None: busy, for an unknown time
        pass


# the SSH keys of the head units that passed check() from this PC, one line each
SEEN = Path(os.environ.get('LOCALAPPDATA') or Path.home()) / 'NBT-EVO-ID4-AACP' / 'head-units.txt'


def seen():
    try:
        return SEEN.read_text(encoding='utf-8').splitlines()
    except (OSError, ValueError):
        return []


def key_name(key):
    return '%s %s' % (key.get_name(), hashlib.sha256(key.asbytes()).hexdigest())


class KeyCheck(paramiko.MissingHostKeyPolicy):
    """Asked before the password goes out. The first head unit is taken as it is: there is nothing to compare with. After that a key that
    was never seen needs a yes"""

    def __init__(self, trust):
        self.trust = trust

    def missing_host_key(self, client, hostname, key):
        known = seen()
        if known and key_name(key) not in known and not self.trust():
            raise Problem('Stopped: this head unit was not used from this PC before. The password was not sent, and nothing was changed.')


class HeadUnit:
    def __init__(self, host, password, port=22, user='root', own='', trust=lambda: False, other_way=lambda: False):
        """own: this PC's address on the car's cable, so that nothing on another network (Wi-Fi, a VPN) gets the password instead.
        trust(): go on although this SSH key was never seen here?
        other_way(): own was only a guess and nobody answers there. Try without it, over whatever network leads to host?"""
        self.client = paramiko.SSHClient()
        self.client.set_missing_host_key_policy(KeyCheck(trust))
        # its OpenSSH is from 2009: of the checks that paramiko offers, only hmac-sha1 worked in the car
        other_macs = [mac for mac in paramiko.Transport._preferred_macs if mac != 'hmac-sha1']
        try:
            line = None
            if own:
                try:
                    line = socket.create_connection((host, port), 15, (own, 0))
                except ConnectionRefusedError:      # it is there, only SSH is closed: another way does not help
                    raise
                except OSError:
                    if not other_way():
                        raise
            self.client.connect(host, port=port, username=user, password=password, look_for_keys=False, allow_agent=False, sock=line,
                                timeout=15, banner_timeout=60, auth_timeout=60, disabled_algorithms={'macs': other_macs})
        except Problem:
            self.close()
            raise
        except paramiko.AuthenticationException as error:
            self.close()
            raise Problem('The head unit did not accept the password.') from error
        except (paramiko.SSHException, OSError, EOFError) as error:
            self.close()
            raise Problem('No connection to %s. Check the cable, the ignition and the IP address, and that SSH is open on the '
                          'head unit.\n(%s)' % (host, error)) from error
        self.client.get_transport().set_keepalive(15)

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self.close()

    def close(self):
        self.client.close()

    def fingerprint(self):
        return key_name(self.client.get_transport().get_remote_server_key())

    def remember(self):
        """it is a head unit: its key is known from now on"""
        known, name = seen(), self.fingerprint()
        if name not in known:
            try:
                SEEN.parent.mkdir(parents=True, exist_ok=True)
                SEEN.write_text('\n'.join(known + [name]) + '\n', encoding='utf-8')
            except OSError:
                pass                        # then the next one is a first one again

    def run(self, command, data=b'', timeout=120, check=True, last_word=None):
        """(exit status, output, errors). The status is None if the connection ended first.
        last_word: after this output the head unit goes down, so silence is no fault any more."""
        try:
            channel = self.client.get_transport().open_session(timeout=20)
            channel.exec_command(command)
            channel.settimeout(timeout)
            if data:
                channel.sendall(data)
            channel.shutdown_write()
        except (AttributeError, paramiko.SSHException, OSError, EOFError) as error:
            raise Problem('The connection to the head unit was lost. (%s)' % error) from error
        out, errors, heard, limit = bytearray(), bytearray(), time.monotonic(), timeout
        while True:
            news = False
            while channel.recv_ready():
                out += channel.recv(65536)
                news = True
            while channel.recv_stderr_ready():
                errors += channel.recv_stderr(65536)
                news = True
            if news:
                heard = time.monotonic()
                if last_word and last_word in out:
                    limit = 10
                continue
            quiet = time.monotonic() - heard
            if channel.eof_received or channel.closed:
                if channel.recv_ready() or channel.recv_stderr_ready():
                    continue                # came in between the two looks
                break
            # the status comes before the last output, so the end of the output counts. A command that leaves a program running never
            # ends it: then five quiet seconds after the status
            if channel.exit_status_ready() and quiet > 5:
                break
            if quiet > limit:
                channel.close()
                if limit != timeout:
                    return None, bytes(out), bytes(errors)
                raise Problem('The head unit did not answer in time: ' + command)
            time.sleep(0.01)
        ended = time.monotonic()
        while not channel.exit_status_ready() and not channel.closed and time.monotonic() - ended < 10:
            time.sleep(0.01)
        status = channel.recv_exit_status() if channel.exit_status_ready() else -1
        status = None if status == -1 else status
        channel.close()
        if check and status is None:
            raise Problem('The connection to the head unit was lost.')
        if check and status != 0:
            what = (errors or out).decode('utf-8', 'replace').strip()
            raise Problem('The head unit refused a step (%s): %s\n%s' % (status, command, what))
        return status, bytes(out), bytes(errors)

    # Paths below are as hu-omap sees them
    def on_omap(self, command, **options):
        return self.run('on -f %s %s' % (OMAP, command), **options)

    def has(self, path, kind='e'):
        return self.run('[ -%s %s ]' % (kind, shlex.quote(OMAP + path)), check=False)[0] == 0

    def read(self, path):
        """the bytes of a file, None without it"""
        status, data, _ = self.run('cat ' + shlex.quote(OMAP + path), check=False)
        return data if status == 0 else None

    def write(self, path, data):
        self.run('cat > ' + shlex.quote(OMAP + path), data=data)

    def remove(self, *paths, check=True):
        self.run('rm -f ' + ' '.join(shlex.quote(OMAP + path) for path in paths), check=check)


def words(data):
    return (data or b'').decode('utf-8', 'replace')


def software(unit):
    found = re.search(r'NBT\w+', words(unit.read(SOFTWARE)))
    return found.group(0) if found else 'unknown'


def check(unit, report):
    """Only reads. Returns the head unit's software version, or raises Problem if this is another head unit."""
    report.log('Connected. SSH key %s' % unit.fingerprint()[:40])
    if not words(unit.run('uname -a', check=False)[1]).startswith('QNX'):
        raise Problem('This is not a BMW head unit. Nothing was changed.')
    if not unit.has('/fs/sda0', 'd'):
        raise Problem('This is not an NBT Evo. Nothing was changed.')
    if not unit.has('/fs/sda0/opt/hmi/ID4', 'd'):
        raise Problem('This NBT Evo does not run iDrive 4. Nothing was changed.')
    if not unit.has(DATA, 'd') or not unit.has('/fs/sda0/lib/libdce.so.1'):
        raise Problem("This head unit lacks iDrive 4's data folder or the video decoder. Nothing was changed.")
    unit.remember()
    if unit.on_omap('ls /dev/i2c/i2c_1/acp', check=False)[0] != 0:
        report.log('Note: the Apple chip was not seen. Apple CarPlay needs it.')
    version = software(unit)
    there = words(unit.read(PLUGINS + '/NbtAad4/VERSION')).strip()
    report.log('Head unit software: ' + version)
    report.log('Installed now: ' + (there or ('yes, version unknown' if unit.has(SCRIPT) else 'nothing')))
    return version


def free_space(unit, disk=DISK):
    """KB free on a disk, or on the one our files go to. None: the head unit did not say"""
    found = re.search(r'^\S+\s+\d+\s+\d+\s+(\d+)\s+\d+%%\s+%s/?\s*$' % disk, words(unit.on_omap('df -k', check=False)[1]), re.M)
    return int(found.group(1)) if found else None


def check_space(unit, report, amount, extra=0):
    """amount: bytes to copy. They need room next to the old files, because those stay until all new ones are there.
    extra: bytes of it that may be left out. True: there is room for all of it, False: only without these"""
    free, needed = free_space(unit), amount // 1024 + 1 + SPARE
    if free is None:
        report.log('Note: the head unit did not say how much space is free.')
        return True
    report.log('Free space: %.1f MB' % (free / 1024))
    if extra and free < needed <= free + extra // 1024:
        return False
    needed -= extra // 1024 if free < needed else 0
    if free < needed:
        problem = DiskFull("The head unit's data disk (%s) is full: %.1f MB are free, the installation needs %.1f MB. Nothing was changed.\n"
                           "The navigation's recorded trips can fill it, see INSTALL.md. Please ask before you delete anything there."
                           % (DISK, free / 1024, needed / 1024))
        problem.missing = needed - free
        raise problem
    return True


def trip_files(unit):
    """{name: bytes} of the navigation's recorded trips. Only names and sizes: they may hold private routes and are never opened"""
    return {name: int(size) for size, name in TRIP_FILES.findall(words(unit.on_omap('ls -l ' + TRIPS, check=False)[1]))}


def move_trips(unit, report, script, missing, agree):
    """Moves the recorded trips to the head unit's hard disk, if that makes enough room and agree(MB) says yes. False: not done.
    First copied and compared, only then removed. The navigation keeps the old files open, so the room is there after a restart."""
    files = trip_files(unit)
    size, room = sum(files.values()) // 1024, free_space(unit, HARD_DISK)
    if size < missing:
        if unit.has(TRIPS_COPY):
            report.log('If the recorded trips were moved just now: the room is only there after a restart of the head unit.')
        return False
    report.log("The navigation's recorded trips take %d MB of the full disk." % (size / 1024))
    if room is None or room < size + HARD_DISK_SPARE:
        report.log("They cannot be moved: the head unit's hard disk has too little room, or did not say how much.")
        return False
    if not agree(size // 1024):
        return False

    # the restart at the end needs aa.sh. Without an installation it runs from RAM, which is empty again afterwards
    if not unit.has(SCRIPT):
        unit.write(RAM + '/aa.sh', script)
        if unit.read(RAM + '/aa.sh') != script:
            raise Problem('The restart could not be prepared. Nothing was changed. Please try again.')
    folder, number = TRIPS_COPY, 1
    while unit.has(folder):
        number += 1
        folder = '%s-%d' % (TRIPS_COPY, number)
    unit.on_omap('mkdir ' + folder)
    try:
        for step, name in enumerate(files):
            report.progress(0.05 + 0.8 * step / len(files), 'Copying %s (%d MB). This takes a minute or two' % (name, files[name] / 1024 / 1024))
            unit.on_omap('cp %s/%s %s/%s' % (TRIPS, name, folder, name), timeout=900)
            report.progress(0.05 + 0.8 * (step + 0.6) / len(files), 'Comparing ' + name)
            unit.on_omap('diff -q %s/%s %s/%s' % (TRIPS, name, folder, name), timeout=900)
        if trip_files(unit) != files:
            raise Problem('The files changed meanwhile.')
    except Problem as problem:
        try:
            unit.on_omap('rm -rf ' + folder, timeout=300, check=False)
        except Problem:
            pass                            # no connection: the next try takes another folder
        raise Problem("The recorded trips could not be copied, so they stay where they are. Nothing of the navigation's was changed. Please "
                      'try again.\n(%s)' % problem) from problem
    report.progress(0.9, 'Removing the originals')
    unit.on_omap('sync', timeout=300, check=False)      # the copies are on the hard disk before the originals go
    unit.on_omap('rm -f ' + ' '.join('%s/%s' % (TRIPS, name) for name in files), check=False)
    left = [name for name in files if name in trip_files(unit)]
    if left:
        raise Problem('Not removed: %s. The copies are in %s on the head unit.' % (', '.join(left), folder))
    report.log('Moved: %s. They are now in %s on the head unit.' % (', '.join(files), folder))
    return True


def uses_adapter(unit):
    """does the Connection row of one of the entries say Wi-Fi adapter?"""
    return any(words(unit.read('%s/%s/connection' % (PLUGINS, folder))).startswith('stick') for folder in FOLDERS)


def remove_wifi(unit):
    """what an earlier installation put there for USB Wi-Fi adapters. Other files in the folder wifi stay"""
    folder = PLUGINS + '/NbtAad4/wifi'
    unit.remove(*(PLUGINS + '/' + name for name in WIFI), *('%s/%s' % (folder, name) for name in OLD_FIRMWARE))
    status, left, _ = unit.run('ls -A ' + shlex.quote(OMAP + folder), check=False)
    if status == 0 and not left.strip():    # it said so, not only that it said nothing
        unit.on_omap('rm -rf ' + shlex.quote(folder), check=False)


def install(unit, report, package, accept_software=lambda version: False, accept_move=lambda size: False, leave_wifi=lambda before: False):
    """package: from load_package. accept_software(version): go on although nobody has tried this software?
    accept_move(MB): move the navigation's recorded trips if the disk is full? After that it returns False: nothing is installed yet, the
    head unit has to restart first.
    leave_wifi(before): leave out the files for USB Wi-Fi adapters, and remove those that are there? before: they were left out last time.
    Three steps: all new files are copied next to the old ones and read back; only then are they switched over, by renaming; then
    everything is read once more. If the cable is pulled while copying, what was installed before is untouched."""
    version, files = package
    report.log('Package: %s, %d files' % (version, len(files)))
    report.progress(None, 'Checking the head unit')
    found = check(unit, report)
    if found not in KNOWN_SOFTWARE and not accept_software(found):
        raise Problem('Stopped: nobody has tried the software %s yet. Nothing was changed.' % found)

    for folder in FOLDERS:
        if unit.has(PLUGINS + '/' + folder) and not unit.has('%s/%s/%s' % (PLUGINS, folder, MARKER)):
            raise Problem('The folder %s is there already, but it is not from this project. Nothing was changed.' % folder)
    leave = leave_wifi(unit.has(NO_WIFI))
    if leave and uses_adapter(unit):
        raise Problem('Stopped: the Connection row in the car says Wi-Fi adapter (USB), and that needs the files you want to leave out. Choose '
                      'another connection in the car first, or install with these files. Nothing was changed.')
    names = [name for name in FILES if not (leave and name in WIFI)]
    new = [name for name in names if unit.read(PLUGINS + '/' + name) != files[name]]
    if new:
        # what a copy that was cut off has left would count as used, and the disk could look full at every try
        unit.remove(*(PLUGINS + '/' + name + '.new' for name in FILES), check=False)     # the first time there are no folders yet
        size = lambda some: sum(len(files[name]) for name in some)
        extra = [] if unit.has(PLUGINS + '/' + WIFI[0]) else [name for name in new if name in WIFI]     # an old one must not stay
        try:
            all_fits = check_space(unit, report, size(new), size(extra))
        except DiskFull as problem:
            if not move_trips(unit, report, files[SCRIPT[len(PLUGINS) + 1:]], problem.missing, accept_move):
                raise
            return False
        if not all_fits:
            new, names = [name for name in new if name not in extra], [name for name in FILES if name not in extra]
            report.log('Note: no room for the USB Wi-Fi adapter files (%.1f MB). They are left out; everything else is installed.'
                       % (size(extra) / 1024 / 1024))
    for path in (PLUGINS, *(PLUGINS + '/' + folder for folder in FOLDERS)):
        if not unit.has(path, 'd'):
            there = shlex.quote(OMAP + path)
            unit.run('mkdir %s && echo nbt-aad > %s/%s' % (there, there, MARKER))

    if any(name in WIFI for name in new) and not unit.has(PLUGINS + '/NbtAad4/wifi', 'd'):
        unit.run('mkdir ' + shlex.quote(OMAP + PLUGINS + '/NbtAad4/wifi'))

    amount, done = sum(len(files[name]) for name in new), 0
    try:
        for name in new:
            report.progress(0.05 + 0.7 * done / amount, 'Copying ' + name.split('/')[1])
            path, data = PLUGINS + '/' + name, files[name]
            done += len(data)
            unit.write(path + '.new', data)
            if unit.read(path + '.new') != data:
                raise Problem('A copy on the head unit is not the same as the original: %s. What was installed before is still '
                              'there. Please try again.' % name)
            unit.on_omap('chmod %s %s' % ('755' if is_program(name) else '644', shlex.quote(path + '.new')))
    except Problem:
        try:
            unit.remove(*(PLUGINS + '/' + name + '.new' for name in new))
        except Problem:
            pass                            # no connection: the next installation writes over them
        raise
    report.log('Copied: %d files. Already there: %d' % (len(new), len(names) - len(new)))

    # iDrive keeps the old library open, so it cannot be written over ("Resource busy"). Renaming works
    report.progress(0.78, 'Switching over')
    wrong = []
    try:
        for name in new:
            path = shlex.quote(PLUGINS + '/' + name)
            unit.on_omap('mv -f %s %s' % (shlex.quote(PLUGINS + '/' + name + '.new'), path))
        for number, name in enumerate(names):
            report.progress(0.8 + 0.18 * number / len(names), 'Comparing')
            path = PLUGINS + '/' + name
            if is_program(name):
                unit.on_omap('chmod 755 ' + shlex.quote(path))
            if unit.read(path) != files[name]:
                wrong.append(name)
    except Problem as problem:              # some files may be new and some old
        raise Problem('Stopped while the files were switched over, so the installation may be incomplete.\nDo not restart the head unit. Connect '
                      'again and press Install once more.\n(%s)' % problem) from problem
    if wrong:
        raise Problem('Not the same as the original: %s.\nDo not restart the head unit. Press Install again.' % ', '.join(wrong))
    try:
        if leave:
            remove_wifi(unit)
            unit.write(NO_WIFI, b'left out in the installer\n')
            report.log('Left out, as you chose: the files for USB Wi-Fi adapters.')
        else:
            unit.remove(NO_WIFI)
        if WIFI[0] in names:                # only now: until here the old nbt-wifi may still have needed them
            unit.remove(*('%s/NbtAad4/wifi/%s' % (PLUGINS, name) for name in OLD_FIRMWARE))
        # an entry that once failed to start has switched itself off with these files. Now it gets a new try
        unit.remove(*('%s/%s/%s' % (PLUGINS, folder, name) for folder in FOLDERS
                      for name in ('loading', 'crashed', 'keyhold-crashed', 'keyhold-try', 'keyhold-try2')))
        unit.write(PLUGINS + '/NbtAad4/VERSION', (version + '\n').encode())
    except Problem as problem:
        raise Problem('All files are in place, but the last step did not finish. Connect again and press Install once more.\n(%s)' % problem) from problem
    report.log('Installed. All %d files were read back and are the same as in the package.' % len(names))
    return True


def restart(unit, report):
    """aa.sh stops both programs, puts the car's hotspot settings back and asks BMW's own OnOffDSICommander for a planned restart.
    It refuses while a software update runs. Never use /sbin/shutdown."""
    script = SCRIPT
    if not unit.has(script):
        script = RAM + '/aa.sh'             # from move_trips
        if not unit.has(script):
            raise Problem('The restart needs the programs on the head unit. Install first, or restart it the way you normally do.')
    unit.remember()                         # with our files on it: it is a head unit
    report.progress(None, 'Restarting the head unit')
    status, out, errors = unit.on_omap('sh %s reboot' % shlex.quote(script), timeout=300, check=False, last_word=b'ecureset')
    text = words(out + errors)
    if 'ecureset' not in text or 'no reboot' in text or status not in (0, None):
        raise Problem('The head unit did not restart. It said:\n' + (text.strip() or 'nothing'))
    report.log('The head unit is restarting. It is back in about a minute.')


def uninstall(unit, report):
    ours = [folder for folder in FOLDERS if unit.has('%s/%s/%s' % (PLUGINS, folder, MARKER))]
    if not ours:
        raise Problem('Nothing of this project is on the head unit.')
    unit.remember()
    if unit.has(SCRIPT):
        report.progress(None, 'Stopping Android Auto and Apple CarPlay')
        script = 'sh ' + shlex.quote(SCRIPT)
        unit.on_omap(script + ' stop-all', timeout=300, check=False)
        if unit.has(HOTSPOT_COPY):
            unit.on_omap(script + ' restore', timeout=120, check=False)
    if unit.has(HOTSPOT_COPY):
        raise Problem("Not removed: the car's own hotspot settings could not be put back. Restart the head unit and press Uninstall "
                      'again.')
    ticks = unit.has(TICKS)
    report.progress(0.6, 'Removing the files')
    # first both .manifest files: without them iDrive ignores the folders, whatever happens to the rest
    unit.remove(*('%s/%s/%s.manifest' % (PLUGINS, folder, folder) for folder in ours))
    for folder in ours:
        # the marker, a hidden file, goes last: if this is cut off, Install and Uninstall still know the folder
        unit.run('rm -rf %s/*' % shlex.quote(OMAP + PLUGINS + '/' + folder), check=False)
        unit.on_omap('rm -rf ' + shlex.quote(PLUGINS + '/' + folder), check=False)
        if unit.has(PLUGINS + '/' + folder):
            raise Problem('The menu entries are switched off, but the folder %s could not be removed. Restart the head unit and press '
                          'Uninstall again.' % folder)
    left = words(unit.run('ls -A ' + shlex.quote(OMAP + PLUGINS), check=False)[1]).split()
    if left == [MARKER]:                    # made by us, and nobody else uses it
        unit.on_omap('rm -rf ' + shlex.quote(PLUGINS), check=False)
    report.log('Removed. The menu entries are gone after the next restart of the head unit.')
    if ticks:
        report.log("Note: Telephone and Audio of your iPhone may still be off in the car. Tick them again in the car's Bluetooth settings.")


PRIVATE = [
    (re.compile(rb'(?i)((?:pass(?:word|phrase)?|psk|wpa_passphrase)["\']?\s*[=:]\s*)("[^"]*"|\'[^\']*\'|[^\s,;]+)'), rb'\1***'),
    (re.compile(rb'\b(?:[0-9A-Fa-f]{2}[:-]){5}([0-9A-Fa-f]{2})\b'), rb'xx:xx:xx:xx:xx:\1'),     # network and Bluetooth addresses
    (re.compile(rb'(?i)(\b\w*key(?:list)?\s*=\s*)(\{[^}\r\n]*\}|"[^"\r\n]*"|\'[^\'\r\n]*\'|[^\s,;]{8,})'), rb'\1***'),      # the hotspot's key
    (re.compile(rb"(?i)(\b(?:ssid|hotspot|network)\s*=?\s*)'(?!')[^\r\n]*?'(?=[\s,;}]|$)", re.M), rb"\1'***'"),        # a name the owner gave the hotspot
    (re.compile(rb'(?i)(\b(?:hotspot|wifi:) )"[^\r\n]*"(?=,? \(?channel )'), rb'\1"***"'),      # the same, as CarPlay and nbt-wifi write it
    (re.compile(rb'(access point )"[^\r\n]*"(?= (?:up )?on channel )'), rb'\1"***"'),
    (re.compile(rb"(\bname=)'(?!(?:AndroidAuto|CarPlay)[^'\r\n]*')[^\r\n]*?'(?=[\s,;}]|$)", re.M), rb"\1'***'"),        # a phone's
    (re.compile(rb'(?i)(MAC)[0-9a-f]{10}([0-9a-f]{2})(?![0-9a-f])'), rb'\1**********\2'),    # the same in the name the head unit gives itself on the network
    (re.compile(rb'(BMW|MINI|Rolls-Royce)( ?)(?=[A-Z]*[0-9])[A-Z0-9]{5}(?![A-Za-z0-9])'), rb'\1\2*****'),      # the end of the VIN in the car's and the hotspot's name
    (re.compile(rb'\b(?:WB|WM|SC|NM|4U|5U|5Y|3M|LB|X4)[A-HJ-NPR-Z0-9]{15}\b'), rb'***VIN***'),
    (re.compile(rb"(\[cluster\] (?:street|big arrow: [^'\r\n]*) ?')(?!'(?:, distance '|\r?$))[^\r\n]+?('(?:, distance '|\r?$))", re.M), rb'\1***\2'),         # street names (until 1.6)
    # what versions up to 1.7.6 wrote about an iPhone: its device number and addresses in three dumps, its pairing name, its owner's name
    (re.compile(rb'((?:iap2: wireless CarPlay|iap2: CarPlay availability|iap2: route guidance 5201|iap2: manoeuvre 5202|iap2: lanes|ncm: transfer in) \(\d+ bytes\):)(?:\r?\n {8}[0-9a-f ]+)+'), rb'\1 (left out)'),
    (re.compile(rb'\A(?:[0-9a-f ]{2,}\r?\n)+'), b'(left out)\n'),                  # the rest of such a dump where a kept log begins
    (re.compile(rb'(?i)(iPhone )[0-9a-f]{8}(?:-[0-9a-f]{4}){3}-[0-9a-f]{10}([0-9a-f]{2})\b'), rb'\1..\2'),
    (re.compile(rb'(airplay: iPhone ")[^\r\n]*(" \()'), rb'\1***\2'),
    (re.compile(rb'(\bname: ")[^\r\n]*?("[,}])'), rb'\1***\2'),
    (re.compile(rb'(\bsession(?:Correlation)?UUID: ")[^"\r\n]*'), rb'\1***'),
    (re.compile(rb'(?i)\bfe80::(?:[0-9a-f]{0,4}:)*[0-9a-f]{0,2}?([0-9a-f]{1,2})(?![0-9a-f:])'), rb'fe80::..\1'),     # by cable made from the iPhone's address
    (re.compile(rb'(NCM MAC address )[0-9A-Fa-f]{10}(?=[0-9A-Fa-f]{2}\b)'), rb'\1..'),
]


# In RAM our programs hand each other the next turn and the song: of the street names, song titles and the like only that there is one.
STATE_TEXT = re.compile(rb'(?m)^((?:road2?|title|artist|album|source|name|number)=)[^\r\n]+')


def without_private(data):
    for pattern, instead in PRIVATE:
        data = pattern.sub(instead, data)
    return data


# The choices of the menu and of the installer: each is a small file, and most are only there when it is not as at first. By name, so that no
# password can come along: ap.key, ap.bak and wifi.psk are in the same folder. `settings` is a file an owner can write himself.
CHOICE = re.compile(r'connection|autostart|settings|no-wifi-files|logs\.off|day\.night|car\.brand|picture\.size|driver\.right|voice-button\.car|phone\.front|cluster\.(type|auto|noeta|third)|'
                    r'[a-z]+(-[a-z]+)+\.(on|off)|hold\.off|touchpad\.on|start\.early|sound-bluetooth|keys-idrive|no-key-hold|keyhold-crashed')


def choices(unit):
    """Lines for the overview: what the owner has chosen, one line for each file."""
    lines = []
    for folder in FOLDERS:
        for name in words(unit.run('ls ' + shlex.quote(OMAP + PLUGINS + '/' + folder), check=False)[1]).split():
            if CHOICE.fullmatch(name):
                text = words(unit.read('%s/%s/%s' % (PLUGINS, folder, name)))[:2000].split()
                lines.append('%s/%s: %s' % (folder, name, ' '.join(text) or '(empty)'))
    return lines or ['Nothing chosen, all as at first']


USB_FOLDERS = ('/proc/boot', '/boot/bin', '/bin', '/sbin', '/usr/bin', '/usr/sbin', '/fs/sda0/bin', '/fs/sda0/sbin', '/fs/sda0/boot/bin')
USB_SEARCH = ('/boot/', '/bin/', '/sbin/', '/usr/', '/opt/sys/', '/fs/sda0/bin/', '/fs/sda0/sbin/', '/fs/sda0/boot/')     # with /: also through a link
USB_CHECK = b'Endpoint has wMaxPacketSize of zero'
# the io-usb of 2014-11-12, looked at instruction by instruction: it writes USB_CHECK into the system log and goes on. The original NBT's
# writes the same and then refuses the adapter. The words alone do not tell which one it is
USB_TAKES = ('94057acee27d0b7bf40194cd8ca36e3147a0bae33244825fc12ae9899ede5624',)
USB_LINES = re.compile(r'wMaxPacketSize|CLASS_ResolveConfiguration|bad device|hub_insertion|io-usb')


def usb_file(unit):
    """(place, bytes) of the head unit's USB program, or (None, None). Read on its own side: a folder that is a link there, as /opt is,
    leads elsewhere over /net."""
    def first(places):
        for path in places:
            status, data, _ = unit.on_omap('cat ' + shlex.quote(path), check=False)
            if status == 0 and data:
                return path, data
        return None, None

    path, data = first(folder + '/io-usb' for folder in USB_FOLDERS)
    if not path:
        found = unit.on_omap('find %s -name io-usb' % ' '.join(USB_SEARCH), check=False, timeout=60)[1]
        path, data = first(line.strip() for line in words(found).splitlines() if line.startswith('/'))
    return path, data


def usb_program(unit):
    """Lines for the overview: does the head unit's USB program refuse adapters with Wi-Fi and Bluetooth in one, as the original
    NBT's does? Only reads. Of BMW's file its size, its hash and its version go into the logs, never the file."""
    lines = []
    try:
        path, data = usb_file(unit)
        if path:
            marks = re.findall(rb'(?:DATE|VERSION)=[\w./: -]{1,40}', data)
            known = hashlib.sha256(data).hexdigest()
            lines += ['%s: %d bytes, SHA-256 %s' % (path, len(data), known), words(b', '.join(marks[:4])),
                      'Adapters with Bluetooth in them: ' + ('taken, this USB program is known' if known in USB_TAKES else
                                                             'not known, it looks at them' if USB_CHECK in data else 'taken, it has no check')]
        else:                               # what the folders are, for the next search
            lines += ['io-usb was not found', words(unit.on_omap('ls -ld ' + ' '.join(USB_FOLDERS), check=False)[1]).rstrip()]
        found = [line.strip() for line in words(unit.on_omap('sloginfo', check=False, timeout=30)[1]).splitlines() if USB_LINES.search(line)]
        lines += ['System log: ' + ('nothing about USB' if not found else '')] + found[-100:]
    except Problem as error:                # the logs themselves matter more
        lines.append('Not all could be read: %s' % error)
    return lines


def idrive_places(unit):
    """Lines for the overview: where this iDrive has what the key hold needs. Our own program on the head unit looks (since 1.7.3) and
    only reads iDrive's file; addresses and checksums come back, nothing of BMW's program."""
    try:
        text = words(unit.on_omap('sh %s idrive-places' % shlex.quote(SCRIPT), check=False, timeout=90)[1]).strip()
    except Problem as error:                # the logs themselves matter more
        return ['Not all could be read: %s' % error]
    return text.splitlines()[:400] if text.startswith('iDrive') else ['The version on the head unit cannot look for them']


def save_logs(unit, report, target):
    """One zip with what our programs wrote. Files that hold the hotspot's password are never read."""
    report.progress(None, 'Collecting the logs')
    if unit.has(SCRIPT):
        unit.remember()
    part = Path('%s.part' % target)         # half a zip would look like a whole one
    try:
        saved = write_logs(unit, part)
        os.replace(part, target)
    finally:
        part.unlink(missing_ok=True)
    report.log('Saved %d logs: %s' % (saved, target))
    report.log('Passwords, addresses and the VIN are taken out as far as the installer knows them. Look through the logs before you post '
               'them.')


def write_logs(unit, target):
    """The zip itself. Returns how many logs are in it."""
    lines = ['Head unit software: ' + software(unit),
             'Installed: ' + (words(unit.read(PLUGINS + '/NbtAad4/VERSION')).strip() or 'unknown')]
    names = words(unit.run('ls ' + OMAP + RAM, check=False)[1]).split()
    names = [name for name in names if re.fullmatch(r'nbt-[\w.-]+\.(log|state)|nbt-aad-state', name)]
    kept = []                                # the starts of the head unit before: nbt-aad --keep-logs
    for folder in ('now', '1', '2'):
        there = KEPT + '/' + folder
        found = words(unit.run('ls ' + OMAP + there, check=False)[1]).split()
        kept += ['%s/%s' % (folder, name) for name in found if re.fullmatch(r'nbt-[a-z0-9.-]+\.log(\.[ab])?', name)]
    with zipfile.ZipFile(target, 'w', zipfile.ZIP_DEFLATED) as archive:
        saved = 0
        for name in names:
            data = unit.read(RAM + '/' + name)
            if data is not None:
                archive.writestr(name, without_private(STATE_TEXT.sub(rb'\1***', data) if name.endswith('.state') else data))
                saved += 1
        for name in kept:
            data = unit.read(KEPT + '/' + name)
            if data is not None:
                archive.writestr('kept/' + name, without_private(data))
                saved += 1
        lines += ['', '--- Settings'] + choices(unit)
        for title, command in (('Files', 'ls -l %s' % ' '.join(OMAP + PLUGINS + '/' + folder for folder in FOLDERS)),
                               ('System', 'uname -a'), ('Programs', 'on -f %s pidin ar' % OMAP)):
            lines += ['', '--- ' + title, words(unit.run(command, check=False)[1]).rstrip()]
        lines += ['', '--- USB program'] + usb_program(unit)
        lines += ['', '--- Places for the buttons in iDrive'] + idrive_places(unit)
        archive.writestr('overview.txt', without_private('\n'.join(lines).encode('utf-8')))
    return saved
