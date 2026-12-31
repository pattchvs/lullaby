"""Every interface string of synfig-studio/src/gui has a Brazilian Portuguese translation."""
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
GUI = ROOT / "synfig-studio" / "src" / "gui"
PO = ROOT / "synfig-studio" / "po" / "pt_BR.po"

# Not words: sizes, codecs, acronyms, links and a Windows file filter
NOT_TEXT = re.compile(r"^(%s|\d+x\d+ \w+|3D|GL|GPU|WebM VP\d|https?://\S+|All Files \(\*\.\*\)\\0\*\.\*\\0\\0)$")


def translations():
    found = {}
    for block in PO.read_text(encoding="utf-8").split("\n\n"):
        def joined(key):
            out, on = [], False
            for line in block.split("\n"):
                if line.startswith(key + " "):
                    on = True
                    out.append(line[len(key) + 1:].strip()[1:-1])
                elif on and line.startswith('"'):
                    out.append(line[1:-1])
                elif on:
                    break
            return "".join(out)
        if "msgid " in block:
            found[joined("msgid")] = joined("msgstr")
    return found


def test_every_gui_string_is_translated():
    po = translations()
    missing = set()
    for path in GUI.rglob("*.cpp"):
        text = path.read_text(encoding="utf-8", errors="replace")
        for s in re.findall(r'\b(?:N_|_)\("((?:[^"\\]|\\.)*)"\)', text):
            if s and not NOT_TEXT.match(s) and not po.get(s.replace("\\u0394", "Δ")):
                missing.add(s)
    assert not missing, sorted(missing)


def test_onion_skin_stays_in_english():
    # docs: animation terms keep their English names in pt_BR
    assert "papel vegetal" not in PO.read_text(encoding="utf-8").lower()
