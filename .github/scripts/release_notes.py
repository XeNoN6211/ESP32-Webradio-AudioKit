#!/usr/bin/env python3
"""Maakt release-informatie uit ESP32_webradio_audiokit.ino.

Gebruik:
  release_notes.py versie                 -> print het VERSIE nummer (bv. 1.17)
  release_notes.py notes <vorige_versie>  -> print release-tekst (markdown) met
                                             alle versies na <vorige_versie>
                                             (leeg = alleen de huidige versie)
"""
import os
import re
import sys

SKETCH = "ESP32_webradio_audiokit.ino"
REPO = os.environ.get("GITHUB_REPOSITORY", "XeNoN6211/ESP32-Webradio-AudioKit")


def versie_tuple(v):
    return tuple(int(x) for x in re.findall(r"\d+", v))


def lees_sketch():
    with open(SKETCH, encoding="utf-8") as f:
        return f.read()


def huidige_versie(src):
    m = re.search(r'#define\s+VERSIE\s+"([^"]+)"', src)
    if not m:
        sys.exit("VERSIE niet gevonden in " + SKETCH)
    return m.group(1)


def versiegeschiedenis(src):
    """Geeft [(versie, tekst), ...] uit het blok 'Versiegeschiedenis:'."""
    m = re.search(r"Versiegeschiedenis:\n(.*?)\n\s*\n", src, re.S)
    if not m:
        return []
    items = []
    for regel in m.group(1).splitlines():
        kop = re.match(r"^\s{2}(\d+\.\d+)\s+(.*)$", regel)
        if kop:
            items.append([kop.group(1), [kop.group(2)]])
        elif items:
            items[-1][1].append(regel[8:] if regel.startswith(" " * 8) else regel.strip())
    return [(v, "\n".join(r).rstrip()) for v, r in items]


def notes(src, vorige):
    huidig = huidige_versie(src)
    onder = versie_tuple(vorige) if vorige else versie_tuple(huidig)
    boven = versie_tuple(huidig)
    delen = []
    for v, tekst in versiegeschiedenis(src):
        t = versie_tuple(v)
        if (t > onder or (not vorige and t == boven)) and t <= boven:
            delen.append(f"### {v}\n{tekst}")
    uit = []
    if vorige:
        uit.append(f"Wijzigingen sinds V{vorige}:\n")
    uit.append("\n\n".join(delen) if delen else "_Geen versiegeschiedenis gevonden._")
    uit.append(
        "\n\n---\n"
        "Installatie en board-instellingen: zie de "
        f"[README](https://github.com/{REPO}/tree/master/docs#installeren-met-arduino-ide-2311).\n\n"
        "**Bijlagen:** `ESP32_webradio_audiokit.ino` (de sketch) en "
        "`SD card files.zip` (voorbeeld-zenderlijst voor de SD-kaart)."
    )
    return "\n".join(uit)


if __name__ == "__main__":
    src = lees_sketch()
    if len(sys.argv) >= 2 and sys.argv[1] == "versie":
        print(huidige_versie(src))
    elif len(sys.argv) >= 2 and sys.argv[1] == "notes":
        print(notes(src, sys.argv[2] if len(sys.argv) > 2 else ""))
    else:
        sys.exit(__doc__)
