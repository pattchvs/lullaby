import hashlib
import importlib.util
import io
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def _load():
    spec = importlib.util.spec_from_file_location("fetch_rhubarb", ROOT / "packaging" / "fetch-rhubarb.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def test_fetch_keeps_only_the_phonetic_files(tmp_path, monkeypatch):
    fetch = _load()
    prefix = "Rhubarb-Lip-Sync-1.14.0-Linux/"
    data = io.BytesIO()
    with zipfile.ZipFile(data, "w") as zf:
        for name in ("rhubarb", "LICENSE.md", "README.adoc", "res/sphinx/acoustic-model/means",
                     "res/sphinx/en-us-phone.lm.bin", "res/sphinx/cmudict-en-us.dict",
                     "res/sphinx/en-us.lm.bin", "tests/resources/a.wav", "extras/x.jsx"):
            zf.writestr(prefix + name, name)
    archive = tmp_path / "cache" / "Rhubarb-Lip-Sync-1.14.0-Linux.zip"
    archive.parent.mkdir()
    archive.write_bytes(data.getvalue())
    digest = hashlib.sha256(data.getvalue()).hexdigest()
    monkeypatch.setitem(fetch.RELEASES, "linux", ("Linux", digest, "rhubarb"))
    monkeypatch.setattr(fetch, "ROOT", tmp_path)
    dest = fetch.fetch("linux", archive.parent)
    got = sorted(str(p.relative_to(dest)).replace("\\", "/") for p in dest.rglob("*") if p.is_file())
    assert got == ["LICENSE.md", "res/sphinx/acoustic-model/means", "res/sphinx/cmudict-en-us.dict",
                   "res/sphinx/en-us-phone.lm.bin", "rhubarb"]
    assert dest == tmp_path / "plugins" / "lipsync-audio" / "bin" / "linux"


def test_packages_run_the_fetch_before_configuring():
    ci = (ROOT / ".github" / "workflows" / "lullaby-ci.yml").read_text(encoding="utf-8")
    for os_name in ("linux", "windows", "macos"):
        assert f"packaging/fetch-rhubarb.py {os_name}" in ci
    assert "USE_SOURCE_PERMISSIONS" in (ROOT / "plugins" / "CMakeLists.txt").read_text(encoding="utf-8")
