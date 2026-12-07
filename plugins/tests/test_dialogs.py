import pytest
from lullaby_sif import Cancelled
from lullaby_sif.dialogs import Check, Choice, File, Form, Number, Text, ask

tkinter = pytest.importorskip("tkinter")


@pytest.fixture(autouse=True)
def english(monkeypatch):
    monkeypatch.setenv("LANGUAGE", "en")


@pytest.fixture
def display():
    try:
        tkinter.Tk().destroy()
    except tkinter.TclError:
        pytest.skip("no display")


def test_number():
    whole = Number("n", "Frames", 10, 1, 20)
    assert whole.parse(" 5 ") == 5
    assert Number("n", "Percent", 0.5).parse("1,5") == 1.5
    for text, message in (("x", "type a number"), ("1.5", "type a number"), ("0", "at least 1"), ("21", "at most 20")):
        with pytest.raises(ValueError, match=message):
            whole.parse(text)
    assert File("opt", "Optional", optional=True).parse("  ") == ""


def test_form(display, monkeypatch):
    form = Form("Title", [Text("name", "Name", "Ana"), Number("n", "Frames", 10), Choice("mode", "Mode", options=("a", "b")),
                          Check("loop", "Loop", True), File("file", "File")])
    form.accept()
    assert form.answers is None
    assert "choose a file" in form.error.cget("text")
    monkeypatch.setattr("tkinter.filedialog.askopenfilename", lambda **options: "/tmp/a.gpl")
    form.browse(form.fields[-1])
    form.accept()
    assert form.answers == {"name": "Ana", "n": 10, "mode": "a", "loop": True, "file": "/tmp/a.gpl"}


def test_ask(display, monkeypatch):
    monkeypatch.setattr(tkinter.Tk, "mainloop", lambda root, n=0: root.event_generate("<Escape>") or root.destroy())
    with pytest.raises(Cancelled):
        ask("Title", [Text("name", "Name")])
