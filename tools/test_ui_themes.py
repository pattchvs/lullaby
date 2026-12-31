"""The three interface themes (dark, light, calm) must define every colour the
shared stylesheet uses, and the bundled interface fonts must be listed for install."""
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
RES = ROOT / "synfig-studio" / "src" / "gui" / "resources"
CSS = RES / "css"
THEMES = ["dark", "light", "calm"]


def defined(text):
    return set(re.findall(r"@define-color\s+([a-z0-9_]+)", text))


def used(text):
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    return set(re.findall(r"@([a-z][a-z0-9_]*)", text)) - {"define", "import"}


def test_each_theme_defines_every_used_colour():
    shared = (CSS / "lullaby.css").read_text(encoding="utf-8")
    shared_defs = defined(shared)
    for theme in THEMES:
        text = (CSS / f"lullaby-{theme}.css").read_text(encoding="utf-8")
        assert '@import url("lullaby.css")' in text, theme
        have = defined(text) | shared_defs
        missing = (used(shared) | used(text)) - have
        assert not missing, f"{theme}: {sorted(missing)}"


def test_themes_share_the_same_tokens():
    sets = {t: defined((CSS / f"lullaby-{t}.css").read_text(encoding="utf-8")) for t in THEMES}
    assert sets["dark"] == sets["light"] == sets["calm"]


def test_theme_files_are_installed():
    cmake = (CSS / "CMakeLists.txt").read_text(encoding="utf-8")
    for theme in THEMES:
        assert f"lullaby-{theme}.css" in cmake


def test_fonts_are_bundled_with_licences():
    cmake = (RES / "fonts" / "CMakeLists.txt").read_text(encoding="utf-8")
    listed = set(re.findall(r"([A-Za-z]+-[A-Za-z]+\.(?:ttf|txt))", cmake))
    on_disk = {p.name for p in (RES / "fonts").iterdir() if p.suffix in (".ttf", ".txt") and p.name != "CMakeLists.txt"}
    assert listed == on_disk
    assert {"Fredoka-OFL.txt", "Nunito-OFL.txt"} <= on_disk
    assert any(n.startswith("Fredoka-") and n.endswith(".ttf") for n in on_disk)
    assert any(n.startswith("Nunito-") and n.endswith(".ttf") for n in on_disk)
