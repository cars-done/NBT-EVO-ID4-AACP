#!/usr/bin/env python3
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# NbtAad4_ALL_Texts.zip (<lang>.txt, "id=text" lines, first line 100000=<language>, as BMW's SecurityMenu on iDrive 4)
# and NbtAad4_ALL_Images.zip (<imageId>.png from res/).
#   make_db.py FOLDER             Android Auto's two files
#   make_db.py FOLDER carplay     everything of CarPlay's entry (NbtCarPlay4) but the library: its two files, and its
#                                 page and manifest made from Android Auto's (carplay_page), so the two stay alike
import os, re, sys, zipfile
HERE = os.path.dirname(os.path.abspath(__file__))
OUT = sys.argv[1] if len(sys.argv) > 1 else HERE
CARPLAY = sys.argv[2:] == ["carplay"]
NAME, ICON = ("NbtCarPlay4", "55002") if CARPLAY else ("NbtAad4", "55001")
LANGS = {"de": "Deutsch", "en-UK": "English (UK)", "en-US": "English (US)", "es-ES": "Espanol", "es-US": "Espanol (US)",
         "fr-FR": "Francais", "fr-CA": "Francais (CA)", "it": "Italiano", "pt": "Portugues", "ru": "Русский",
         "pl": "Polski", "hu": "Hungarian", "tr": "Turkce"}
VERSION = "1.8.4 beta"   # shown on the About page; "beta" until everything on the list works in a car
sys.dont_write_bytecode = True
import menu_texts
APP, OTHER = ("Apple CarPlay", "Android Auto") if CARPLAY else ("Android Auto", "Apple CarPlay")
# the same in every language: the name, and the About page (hmiState 16)
TEXTS = [(1, APP), (10, "Developed by Kordoff @ Cars Done"), (11, "cars-done.com"), (12, "Version: " + VERSION)]
assert open(os.path.join(HERE, "menu_texts.h"), encoding="utf-8").read() == menu_texts.header(), "run menu_texts.py"


def texts(code):
    """Everything in one language: es-US and fr-CA have es's and fr's."""
    n = menu_texts.LANGS.index(code.split("-")[0])
    every = dict(TEXTS)
    for table in (menu_texts.FIXED, menu_texts.changing()):
        every.update((i, t[n].replace("{app}", APP).replace("{other}", OTHER)) for i, t in table.items())
    return sorted(every.items())


def carplay_page(xml):
    """Android Auto's page, as CarPlay's: the same rows, with "Sound and calls" after Connection and without Settings' Picture size"""
    xml = re.sub(r"<!--.*?-->\s*", "", xml, flags=re.S)
    for after, new in (('<raAction id="33"/>', '<raAction id="35"/>'),
                       ('<textIdModel id="50" textId="210"><synonyms/></textIdModel>', '<textIdModel id="51" textId="230"><synonyms/></textIdModel>'),
                       ('<button action="30" id="70" model="49" text="Connection"/>', '<button action="35" id="72" model="51" text="Sound"/>')):
        assert xml.count(after) == 1
        xml = re.sub("([ ]*)" + re.escape(after), lambda m: m.group(0) + "\n" + m.group(1) + new, xml)
    for row in ('<raAction id="105"/>', '<textIdModel id="115" textId="273"><synonyms/></textIdModel>',   # Android Auto's picture size
                '<button action="105" id="125" model="115" text="Picture size"/>'):
        assert xml.count(row) == 1
        xml = re.sub("[ ]*" + re.escape(row) + "\n", "", xml)
    return xml.replace("Android Auto", "Apple CarPlay").replace('"55001"', '"55002"').replace(
        'applicationWeight="200"', 'applicationWeight="201"')   # the row after Android Auto's


def checked(xml):
    """A button whose action is not declared above does nothing in the car"""
    known = set(re.findall(r'<(?:ra|hmi)Action id="(\d+)"', xml))
    missing = set(re.findall(r'\baction="(\d+)"', re.sub(r"<!--.*?-->", "", xml, flags=re.S))) - known
    assert not missing, "no such action in <actions>: " + ", ".join(sorted(missing))
    return xml


FIXED = (2026, 12, 15, 0, 0, 0)
def entry(z, name, data):
    i = zipfile.ZipInfo(name, FIXED); i.compress_type = zipfile.ZIP_DEFLATED; z.writestr(i, data)
checked(open(os.path.join(HERE, "NbtAad4.xml"), encoding="utf-8").read())
with zipfile.ZipFile(os.path.join(OUT, NAME + "_ALL_Texts.zip"), "w") as z:
    for code, lang in LANGS.items():
        entry(z, code + ".txt", ("100000=%s\n" % lang + "".join("%d=%s\n" % t for t in texts(code))).encode("utf-8"))
with zipfile.ZipFile(os.path.join(OUT, NAME + "_ALL_Images.zip"), "w") as z:
    for f in sorted(os.listdir(os.path.join(HERE, "res"))):
        if f == ICON + ".png":
            entry(z, f, open(os.path.join(HERE, "res", f), "rb").read())
if CARPLAY:
    read = lambda f: open(os.path.join(HERE, f), encoding="utf-8").read()
    manifest = read("NbtAad4.manifest").replace("NbtAad4", NAME)
    assert manifest.count("<id>210</id>") == 1
    for name, text in ((NAME + ".manifest", manifest.replace("<id>210</id>", "<id>212</id>")),   # one number per app
                       (NAME + ".xml", checked(carplay_page(read("NbtAad4.xml"))))):
        with open(os.path.join(OUT, name), "w", encoding="utf-8", newline="\n") as f:
            f.write(text)
