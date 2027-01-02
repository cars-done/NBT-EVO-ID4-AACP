"""Host test of CarPlay's own sound on iDrive 4 (nbt-carplay --sound): plays the iPhone over "Wi-Fi" against the real
nbt-carplay, with the real nbt-aad end of the link (carplay_link_host) and a stand-in for the car's sound library (fake_a2i.c).

SPDX-License-Identifier: GPL-3.0-only

  python3 tests/test_carplay_sound_host.py NBT_CARPLAY LINK_HOST OPUS_TOOL FAKE_A2I_FOLDER RAM_PREFIX
Music (AAC, one packet lost), the connection asked for and given back, Siri, a call both ways with the echo kept down,
another source chosen in iDrive, a car that refuses, a car without a usable output. Everything over ONE UDP port. Needs ffmpeg.
"""
import math
import os
import plistlib
import socket
import struct
import subprocess
import sys
import tempfile
import threading
import time

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import carplay_test as ct
from carplay_test import check, hkdf, Cipher2, Rtsp, nonce_counter
from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305

CARPLAY, LINK, OPUS, A2I, RAM = sys.argv[1:6]
HOST, UDP = "127.0.0.2", 18053


def tone(freq, seconds, rate, level=8000, channels=1):
    return b"".join(struct.pack("<h", int(level * math.sin(2 * math.pi * freq * i / rate))) * channels
                    for i in range(int(seconds * rate)))


def power(pcm, freq, rate, channels=1):
    """level of one tone in 16-bit sound (first channel)"""
    v = struct.unpack("<%dh" % (len(pcm) // 2), pcm)[::channels]
    if not v:
        return 0
    c = sum(x * math.cos(2 * math.pi * freq * i / rate) for i, x in enumerate(v))
    s = sum(x * math.sin(2 * math.pi * freq * i / rate) for i, x in enumerate(v))
    return 2 * math.hypot(c, s) / len(v)


def aac(freq, seconds):
    adts = subprocess.run(["ffmpeg", "-v", "error", "-f", "s16le", "-ar", "44100", "-ac", "2", "-i", "-", "-c:a", "aac", "-b:a",
                           "192k", "-f", "adts", "-"], input=tone(freq, seconds, 44100, channels=2), stdout=subprocess.PIPE,
                          check=True).stdout
    out = []
    while adts:
        n = (adts[3] & 3) << 11 | adts[4] << 3 | adts[5] >> 5
        out.append(adts[7 if adts[1] & 1 else 9:n])
        adts = adts[n:]
    return out


def opus(freq, seconds, rate, level=8000):
    b, out = subprocess.run([OPUS, "enc", str(rate)], input=tone(freq, seconds, rate, level), stdout=subprocess.PIPE, check=True).stdout, []
    while b:
        n = b[0] << 8 | b[1]
        out.append(b[2:2 + n])
        b = b[2 + n:]
    return out


class Lines:
    """a program's lines, and what they are waited for with"""

    def __init__(self, proc):
        self.proc, self.all, self.at = proc, [], 0
        threading.Thread(target=self.read, daemon=True).start()

    def read(self):
        for ln in self.proc.stdout:
            self.all.append((time.time(), ln.rstrip("\n")))

    def wait(self, what, t=5):
        end = time.time() + t
        while time.time() < end:
            while self.at < len(self.all):
                when, ln = self.all[self.at]
                self.at += 1
                if what in ln:
                    return when
            time.sleep(0.01)
        check("line %r" % what, False)

    def has(self, what):
        return any(what in ln for _, ln in self.all)


class Stream:
    """one sound stream of the iPhone: a socket of its own for the packets, one for the control port, one for the microphone"""

    def __init__(self, phone, kind, audio_type, fmt, frames, conn, mic=False):
        self.phone, self.kind, self.frames, self.conn = phone, kind, frames, conn
        self.data, self.control, self.mic = [socket.socket(socket.AF_INET, socket.SOCK_DGRAM) for _ in range(3)]
        for s in (self.data, self.control, self.mic):
            s.bind(("127.0.0.1", 0))
            s.settimeout(0.2)
        d = {"type": kind, "audioType": audio_type, "audioFormat": fmt, "streamConnectionID": conn, "framesPerPacket": frames,
             "controlPort": self.control.getsockname()[1]}
        if mic:
            d["dataPort"] = self.mic.getsockname()[1]
        st, body = phone.r.request("SETUP", "/1", plistlib.dumps({"streams": [d]}, fmt=plistlib.FMT_BINARY))
        a = plistlib.loads(body)["streams"]
        check("%s: taken, data and control on port %d" % (audio_type, UDP), st == 200 and len(a) == 1 and
              a[0]["dataPort"] == UDP and a[0]["controlPort"] == UDP)
        self.key = hkdf(phone.shared, "DataStream-Salt%d" % conn, "DataStream-Output-Encryption-Key")
        self.mic_key = hkdf(phone.shared, "DataStream-Salt%d" % conn, "DataStream-Input-Encryption-Key")
        self.seq, self.sent = 0, {}
        if phone.r.request("RECORD", "/1")[0] != 200:
            check("RECORD", False)

    def packet(self, payload):
        head = struct.pack(">BBHII", 0x80, 0x60, self.seq & 0xffff, self.seq * self.frames, 0)
        p = head + ChaCha20Poly1305(self.key).encrypt(nonce_counter(self.seq), payload, head[4:12]) + struct.pack("<Q", self.seq)
        self.sent[self.seq] = p
        self.seq += 1
        return p

    def play(self, packets, each, lose=()):
        """in real time, 0.2 s ahead; lose: these are not sent"""
        t = time.time() - 0.2
        for i, x in enumerate(packets):
            p = self.packet(x)
            if i not in lose:
                self.data.sendto(p, (HOST, UDP))
            time.sleep(max(0, t + i * each - time.time()))

    def close(self):
        check("TEARDOWN", self.phone.r.request("TEARDOWN", "/1", plistlib.dumps({"streams": [{"type": self.kind}]},
                                                                               fmt=plistlib.FMT_BINARY))[0] == 200)


class Phone:
    def __init__(self, host=HOST, port=18082):
        self.s = socket.create_connection((host, port))
        self.r = Rtsp(self.s)
        self.info = plistlib.loads(self.r.request("GET", "/info")[1])
        self.shared = ct.pair(self.r)
        st = plistlib.loads(self.r.request("SETUP", "/1", plistlib.dumps({"timingPort": 9, "name": "iPhone"}, fmt=plistlib.FMT_BINARY))[1])
        self.ev = socket.create_connection((host, st["eventPort"]))
        self.evc = Cipher2(hkdf(self.shared, "Events-Salt", "Events-Write-Encryption-Key"),
                           hkdf(self.shared, "Events-Salt", "Events-Read-Encryption-Key"))
        self.reports = []
        threading.Thread(target=self.events, daemon=True).start()

    def events(self):
        plain = b""
        try:
            while True:
                d = self.ev.recv(4096)
                if not d:
                    return
                plain += self.evc.open(d)
                while b"\r\n\r\n" in plain:
                    h, _, rest = plain.partition(b"\r\n\r\n")
                    n = [int(x.split(":")[1]) for x in h.decode().split("\r\n") if x.lower().startswith("content-length")] or [0]
                    n = n[0]
                    if len(rest) < n:
                        break
                    if n:
                        self.reports.append(plistlib.loads(rest[:n]))
                    plain = rest[n:]
        except OSError:
            pass

    def speech(self, mode):
        """Siri at work (1, 2) or not (-1)"""
        body = plistlib.dumps({"type": "modesChanged", "params": {"appStates": [
            {"appStateID": 1, "entity": 1 if mode > 0 else 0, "speechMode": mode}]}}, fmt=plistlib.FMT_BINARY)
        self.ev.sendall(self.evc.seal(b"POST /command RTSP/1.0\r\nCSeq: 9\r\nContent-Length: %d\r\n\r\n" % len(body) + body))

    def gone(self, t=5):
        self.s.settimeout(t)
        try:
            return self.s.recv(1) == b""
        except ConnectionError:
            return True
        except socket.timeout:
            return False


def listen(stream, seconds):
    """the microphone's packets as the iPhone hears them: 16-bit mono at 48 kHz"""
    end, raw, n = time.time() + seconds, b"", 0
    key = ChaCha20Poly1305(stream.mic_key)
    while time.time() < end:
        try:
            p = stream.mic.recv(4096)
        except socket.timeout:
            continue
        x = key.decrypt(b"\0" * 4 + p[-8:], p[12:-8], p[4:12])
        raw += struct.pack(">H", len(x)) + x
        n += 1
    pcm = subprocess.run([OPUS, "dec", "24000"], input=raw, stdout=subprocess.PIPE, check=True).stdout
    return pcm, n


def start(d, extra=(), env=()):
    link = subprocess.Popen([LINK, "18569", "sound"], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    car = subprocess.Popen([CARPLAY, "--cfg", d + "/cfg", "--state", d + "/state", "--dev", d + "/none", "--if", "lo", "--port", "18082",
                            "--link-port", "18569"] + list(extra), stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, cwd=d,
                           env=dict(os.environ, LD_LIBRARY_PATH=A2I, A2I_DIR=d, **dict(env)))
    return link, car, Lines(link), Lines(car)


def looks(d, brand, env, right, label, icon=None):
    """the menu's Settings page: the driver's side by aa.sh, the brand as the file car.brand in the working folder"""
    with open(d + "/car.brand", "w") as f:
        f.write(brand)
    link, car, L, C = start(d, (), env)
    try:
        C.wait("ready, waiting for an iPhone")
        s = socket.create_connection(("127.0.0.1", 18082))
        info = plistlib.loads(Rtsp(s).request("GET", "/info")[1])
        s.close()
        want = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "../src/carplay/icons", icon), "rb").read() if icon else None
        disp, mini = info["displays"][0], ("NBT_MINI", "1") in env
        area = disp["viewAreas"][0]
        check("the picture for %s screen" % ("a MINI's" if mini else "a BMW's"), (area["originXPixels"], area["widthPixels"], area["heightPixels"]) ==
              ((40, 1200, 480) if mini else (0, 1280, 480)) and ("safeArea" in area) is not mini)
        check("%s, driver on the %s" % (label, "right" if right else "left"), info["rightHandDrive"] is right and info["oemIconLabel"] == label and
              info["name"] == "BMW 12345" and (want is None or [i["imageData"] for i in info["oemIcons"]] == [want]))
    finally:
        car.kill()
        link.kill()
        car.wait()
        link.wait()


def main():
    d = tempfile.mkdtemp()
    with open(d + "/cfg", "w") as f:
        f.write("ssid=Car\nkey=abcdefgh12345678\nchannel=6\nbt=02:AB:CD:00:07:64\nname=BMW 12345\n")
    out = d + "/input_stereo_3.pcm"
    sound = ("--sound", "--sound-address", HOST, "--sound-port", str(UDP))
    link, car, L, C = start(d, sound)

    def tell(what):
        link.stdin.write(what + "\n")
        link.stdin.flush()

    def mic(level):
        with open(d + "/mic.tmp", "w") as f:
            f.write(str(level))
        os.rename(d + "/mic.tmp", d + "/mic")

    def played(since, seconds=None):
        with open(out, "rb") as f:
            f.seek(since)
            return f.read() if seconds is None else f.read(int(seconds * 48000) * 4)
    try:
        music, words, far = aac(440, 4), opus(700, 1.5, 24000), opus(1000, 9, 24000)
        C.wait("ready, waiting for an iPhone")
        check("the sound output was tried and closed again", open(d + "/log").read().split("\n")[:2] == ["open input_stereo_3", "close input_stereo_3"])
        p = Phone()
        formats = {(f["type"], f["audioType"]): f for f in p.info["audioFormats"]}
        check("/info: music, calls and the microphone, wireless formats", formats[(102, "media")]["audioOutputFormats"] == 0xc00000 and
              formats[(100, "telephony")]["audioOutputFormats"] == 0x70000000 and formats[(100, "telephony")]["audioInputFormats"] == 0x10000000)
        L.wait("up 1")
        check("the Bluetooth helper is told", os.path.exists(RAM + "sound"))

        # music: the car is asked first, one packet is lost and asked for again
        m = Stream(p, 102, "media", 0x400000, 1024, 0xfedcba9876543210)
        th = threading.Thread(target=m.play, args=(music, 1024 / 44100, (60,)))
        th.start()
        L.wait("sound 1")
        time.sleep(0.3)
        check("silence until the car has switched", not any(played(0)))
        tell("answer 2")
        ask, who = None, None
        end = time.time() + 5
        while not ask and time.time() < end:
            try:
                ask, who = m.control.recvfrom(100)
            except socket.timeout:
                pass
        check("the lost packet is asked for from port %d" % UDP, ask and ask[1] & 0x7f == 85 and struct.unpack(">HH", ask[4:8]) == (60, 1) and who == (HOST, UDP))
        m.control.sendto(struct.pack(">BBH", 0x80, 0xd6, 1) + m.sent[60], (HOST, UDP))
        th.join()
        ended = time.time()
        gone = L.wait("sound 0", 6)
        check("nothing to hear: the car's own source is back, %.1f s later" % (gone - ended), 2.5 < gone - ended < 5 and C.has("nothing to hear"))
        x = played(0)
        i = next(k for k in range(0, len(x), 4) if abs(struct.unpack_from("<h", x, k)[0]) > 1000)
        y = x[i + 48000 * 4 // 2:i + 48000 * 4 * 3]
        level = power(y, 440, 48000, 2)
        v = struct.unpack("<%dh" % (len(y) // 2), y)[::2]
        longest = run = 0
        for a in v:
            run = run + 1 if abs(a) < 300 else 0
            longest = max(longest, run)
        check("music at the output: 440 Hz, level %d, no gap (%d samples)" % (level, longest), 7000 < level < 9000 and longest < 60)
        check("the output is closed", open(d + "/log").read().split("\n")[-2] == "close input_stereo_3")
        m.close()

        # the car's volume goes down to 25 only: the music fades out above that, and starts silent without a click
        at = os.path.getsize(out)
        m = Stream(p, 102, "media", 0x400000, 1024, 40)
        th = threading.Thread(target=m.play, args=(music, 1024 / 44100))
        th.start()
        L.wait("sound 1")
        tell("level 25 25")
        tell("answer 2")
        time.sleep(1.5)
        quiet = played(at)
        check("the car at its minimum: the music is silent", len(quiet) > 48000 * 4 and not any(quiet))
        for lv, want in ((28, 2000), (33, 8000)):
            tell("level %d 25" % lv)
            time.sleep(0.7)
            v = power(played(at)[-48000:], 440, 48000, 2)
            check("the car at %d: level %d of 8000" % (lv, v), want * 0.85 < v < want * 1.15)
        th.join()
        L.wait("sound 0", 6)
        m.close()
        tell("level 25 25")   # Siri and what follows is heard at the minimum too

        # Siri: heard at once, with the microphone
        mic(2000)
        at = os.path.getsize(out)
        s = Stream(p, 100, "speechRecognition", 0x20000000, 480, 21, True)
        L.wait("sound 1", 2)
        check("asked for with the stream, not with the first sound", True)
        tell("answer 2")
        pcm, n = listen(s, 1.5)
        check("Siri hears the microphone: %d packets of 20 ms, level %d" % (n, power(pcm[24000:], 440, 48000)), 60 < n < 90 and power(pcm[48000:], 440, 48000) > 6000)
        s.play(words, 0.02)
        time.sleep(0.4)
        check("Siri is heard: 700 Hz, level %d" % power(played(at)[-48000 * 4:], 700, 48000, 2), power(played(at)[-48000 * 4:-48000 * 2], 700, 48000, 2) > 5000)
        # directions while Siri speaks: both at once, neither behind the other
        nav = Stream(p, 101, "default", 0x20000000, 480, 31)
        at = os.path.getsize(out)
        both = [threading.Thread(target=x.play, args=(y, 0.02)) for x, y in ((s, words), (nav, far[:75]))]
        for x in both:
            x.start()
        for x in both:
            x.join()
        time.sleep(0.5)
        x = played(at)
        v = struct.unpack("<%dh" % (len(x) // 2), x)[::2]
        i = next(k for k in range(len(v)) if abs(v[k]) > 1000)
        n = next(k for k in range(len(v) - 1, 0, -1) if abs(v[k]) > 1000) - i
        x = x[(i + 14400) * 4:(i + 48000) * 4]
        a, b = power(x, 700, 48000, 2), power(x, 1000, 48000, 2)
        check("Siri (%d) and directions (%d) at the same time, %.1f s" % (a, b, n / 48000), a > 5000 and b > 5000 and n < 48000 * 1.9)
        nav.close()
        s.close()
        L.wait("sound 0", 5)

        # Siri thinks: no stream for some seconds, but the iPhone still says it is at work. The car's own source stays away
        def back():
            return any("sound 0" in ln for _, ln in L.all[L.at:])
        p.speech(1)
        s = Stream(p, 100, "speechRecognition", 0x20000000, 480, 23, True)
        L.wait("sound 1", 2)
        tell("answer 2")
        s.play(words[:25], 0.02)
        s.close()
        time.sleep(6)
        check("Siri thinks for 6 s: the car's own source does not play in between", not back())
        at = os.path.getsize(out)
        s = Stream(p, 100, "speechRecognition", 0x20000000, 480, 24, True)
        s.play(words, 0.02)
        time.sleep(0.3)
        check("and the answer is heard from its start", power(played(at)[-48000 * 4:-48000 * 2], 700, 48000, 2) > 5000 and not back())
        s.close()
        time.sleep(4)
        check("still at work: kept", not back())
        p.speech(-1)
        t = time.time()
        L.wait("sound 0", 3)
        check("Siri is over: the car's own source after %.1f s" % (time.time() - t), 0.7 < time.time() - t < 2)
        p.speech(1)
        s = Stream(p, 100, "speechRecognition", 0x20000000, 480, 25, True)
        L.wait("sound 1", 2)
        tell("answer 2")
        s.close()
        t = time.time()
        L.wait("sound 0", 25)
        check("an iPhone that never says Siri is over: given back after %.0f s" % (time.time() - t), 19 < time.time() - t < 23)
        p.speech(-1)

        # a call: both ways; the microphone hears the speakers a little, then the driver
        mic(300)
        at = os.path.getsize(out)
        c = Stream(p, 100, "telephony", 0x20000000, 480, 22, True)
        L.wait("sound 1", 2)
        tell("answer 2")
        quiet, n = listen(c, 1)
        check("the call hears the driver, level %d" % power(quiet[48000:], 440, 48000), power(quiet[48000:], 440, 48000) > 900)
        th = threading.Thread(target=c.play, args=(far, 0.02))
        th.start()
        time.sleep(3)
        listen(c, 0.1)
        echo = power(listen(c, 1)[0], 440, 48000)
        mic(6000)
        time.sleep(0.6)
        listen(c, 0.1)
        both = power(listen(c, 1)[0], 440, 48000)
        check("echo kept down (%d instead of about 1200), the driver gets through (%d)" % (echo, both), echo < 400 and both > 8000)
        th.join()
        v = power(played(at)[-48000 * 4 * 3:-48000 * 4 * 2], 1000, 48000, 2)
        check("the call is heard: 1000 Hz, level %d" % v, v > 5000)
        for name, words_ in (("mic-lost", "nothing came any more: opened again"),):
            mic(6000)
            open(d + "/" + name, "w").close()
            time.sleep(2.2)
            listen(c, 0.1)
            pcm, n = listen(c, 1)
            check("the microphone taken away in a call comes back: %d packets" % n, n > 40 and C.has(words_) and power(pcm[48000:], 440, 48000) > 6000)
        check("the car stays switched in a silent call", not any(ln == "sound 0" for t, ln in L.all[L.at:]))
        time.sleep(4)
        check("also after 4 s of silence", not any(ln == "sound 0" for t, ln in L.all[L.at:]))
        c.close()
        L.wait("sound 0", 5)

        # the microphone cannot be opened at first
        open(d + "/mic-refuse", "w").close()
        c = Stream(p, 100, "telephony", 0x20000000, 480, 32, True)
        L.wait("sound 1", 2)
        tell("answer 2")
        time.sleep(1.2)
        listen(c, 0.1)
        pcm, n = listen(c, 1)
        check("a microphone refused at first is tried again: %d packets" % n, n > 40 and C.has("tried again"))
        c.close()
        L.wait("sound 0", 5)

        # the output breaks in the middle of the music: opened again after a second, and one line in the log about it
        tell("level 60 25")
        at = os.path.getsize(out)
        m = Stream(p, 102, "media", 0x400000, 1024, 26)
        th = threading.Thread(target=m.play, args=(music, 1024 / 44100))
        th.start()
        L.wait("sound 1")
        tell("answer 2")
        time.sleep(1)
        open(d + "/out-lost", "w").close()
        time.sleep(0.5)
        opens, lost = open(d + "/log").read().count("open input_stereo_3"), os.path.getsize(out)
        time.sleep(1.5)
        v = power(played(at)[-48000:], 440, 48000, 2)
        check("an output that broke is opened again, once: the music is back, level %d" % v, v > 5000 and os.path.getsize(out) > lost
              and open(d + "/log").read().count("open input_stereo_3") == opens + 1)
        check("the car is not asked again, and the log has it once", not back() and sum("write failed" in ln for _, ln in C.all) == 1)
        th.join()
        L.wait("sound 0", 6)
        m.close()

        # the same, and for some seconds none opens at all: no refusal of the car's, the session and its sound go on
        m = Stream(p, 102, "media", 0x400000, 1024, 27)
        th = threading.Thread(target=lambda: [m.play(music, 1024 / 44100) for _ in range(3)])
        th.start()
        L.wait("sound 1")
        tell("answer 2")
        time.sleep(1)
        open(d + "/out-refuse", "w").close()
        open(d + "/out-lost", "w").close()
        L.wait("sound 0", 3)
        time.sleep(3.5)
        check("an output that is away for some seconds is no refusal", not any("(3 of 3)" in ln or "does not open (" in ln for _, ln in C.all))
        os.unlink(d + "/out-refuse")
        L.wait("sound 1", 5)
        at = os.path.getsize(out)
        tell("answer 2")
        time.sleep(1.5)
        v = power(played(at)[-24000:], 440, 48000, 2)
        check("and the music is back after it, level %d" % v, v > 5000)
        th.join()
        L.wait("sound 0", 6)
        m.close()

        # another source chosen in iDrive while music plays
        m = Stream(p, 102, "media", 0x400000, 1024, 23)
        th = threading.Thread(target=m.play, args=(music, 1024 / 44100))
        th.start()
        L.wait("sound 1")
        tell("answer 2")
        time.sleep(0.8)
        p.reports.clear()
        tell("answer 4")
        L.wait("sound 0", 1)
        time.sleep(0.3)
        hid = [r["hidReport"] for r in p.reports if r["type"] == "hidSendReport"]
        check("another source in iDrive: the iPhone is told to pause %s" % [h.hex() for h in hid], hid[:2] == [b"\2", b"\0"])
        th.join()
        time.sleep(0.5)
        check("and its music does not come back by itself", not any(ln == "sound 1" for t, ln in L.all[L.at:]))
        m.close()

        # the car refuses three times: this session ends, the next one leaves everything to Bluetooth
        c = Stream(p, 100, "telephony", 0x20000000, 480, 24, True)
        for i in range(3):
            L.wait("sound 1", 4)
            tell("answer 3")
        check("refused three times: the session ends", p.gone())
        L.wait("down")
        check("the Bluetooth helper is told that too", not os.path.exists(RAM + "sound"))
        p.s.close()
        p.ev.close()
        p = Phone()
        check("the next session has no sound: Bluetooth", "audioFormats" not in p.info)
        L.wait("up 1")
        check("and no flag", not os.path.exists(RAM + "sound"))
        car.terminate()
        check("ends when told", car.wait(8) == 0)
        link.kill()
        link.wait()

        link, car, L, C = start(d, sound, (("A2I_BROKEN", "1"),))
        C.wait("sound and calls stay with the car's Bluetooth")
        C.wait("ready, waiting for an iPhone")
        p = Phone("127.0.0.1")
        check("no usable output: CarPlay on the hotspot's own address, without sound", "audioFormats" not in p.info)
        car.terminate()
        check("ends when told", car.wait(8) == 0)
    except BaseException:
        print("--- nbt-aad:\n" + "\n".join(x[:150] for _, x in L.all[-20:]) + "\n--- nbt-carplay:\n" + "\n".join(x[:200] for _, x in C.all[-60:]))
        raise
    finally:
        car.kill()
        link.kill()
    car.wait()
    link.wait()
    looks(d, "", (), False, "BMW")
    looks(d, "mini\n", (("NBT_DRIVER_SIDE", "right"), ("NBT_MINI", "1")), True, "MINI", "carplay-icon-mini.png")
    looks(d, "rr\n", (("NBT_DRIVER_SIDE", "left"), ("NBT_MINI", "0")), False, "Rolls-Royce", "carplay-icon-rr.png")
    print("ALL OK")


main()
