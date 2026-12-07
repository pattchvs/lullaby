"""Small question windows for plugins, made with tkinter.

>>> answers = ask("Breakdown", [Number("percent", "Percent", 50, 0, 100), File("palette", "Palette")])
>>> answers["percent"]
"""
from dataclasses import dataclass

from .plugin import Cancelled, PluginError, tr


@dataclass
class Text:
    key: str
    label: str
    default: str = ""

    def parse(self, text):
        return text


@dataclass
class Number(Text):
    """A number. It is whole when the default is an int."""
    default: float = 0
    minimum: float = None
    maximum: float = None

    def parse(self, text):
        try:
            value = type(self.default)(text.strip().replace(",", "."))
        except ValueError:
            raise ValueError(tr(f"{self.label}: type a number", f"{self.label}: digite um número")) from None
        if self.minimum is not None and value < self.minimum:
            raise ValueError(tr(f"{self.label}: at least {self.minimum}", f"{self.label}: no mínimo {self.minimum}"))
        if self.maximum is not None and value > self.maximum:
            raise ValueError(tr(f"{self.label}: at most {self.maximum}", f"{self.label}: no máximo {self.maximum}"))
        return value


@dataclass
class Choice(Text):
    """One item of a list."""
    options: tuple = ()


@dataclass
class Check(Text):
    """Yes or no."""
    default: bool = False

    def parse(self, text):
        return text == "1"


@dataclass
class File(Text):
    """An existing file. types is like [("Palette", "*.gpl")]."""
    types: tuple = ()
    optional: bool = False

    def parse(self, text):
        text = text.strip()
        if not text:
            if self.optional:
                return ""
            raise ValueError(tr(f"{self.label}: choose a file", f"{self.label}: escolha um arquivo"))
        return text


class Form:
    """The window behind ask(). Kept apart so that tests can drive it."""

    def __init__(self, title, fields):
        try:
            import tkinter
            from tkinter import ttk
        except ImportError:
            raise PluginError(tr("This plugin needs Python with tkinter (package python3-tk or python-tk).",
                                 "Este plugin precisa do Python com tkinter (pacote python3-tk ou python-tk).")) from None
        self.answers = None
        self.fields = fields
        self.root = root = tkinter.Tk()
        root.title(title)
        root.resizable(False, False)
        frame = ttk.Frame(root, padding=16)
        frame.grid()
        self.variables = {}
        for row, item in enumerate(fields):
            default = int(item.default) if isinstance(item, Check) else item.default
            if isinstance(item, Choice) and not default:
                default = item.options[0]
            variable = self.variables[item.key] = tkinter.StringVar(root, str(default))
            if isinstance(item, Check):
                ttk.Checkbutton(frame, text=item.label, variable=variable).grid(row=row, column=1, sticky="w", pady=4)
                continue
            ttk.Label(frame, text=item.label).grid(row=row, column=0, sticky="e", padx=(0, 8), pady=4)
            if isinstance(item, Choice):
                widget = ttk.Combobox(frame, textvariable=variable, values=item.options, state="readonly")
            else:
                widget = ttk.Entry(frame, textvariable=variable, width=32)
            widget.grid(row=row, column=1, sticky="ew", pady=4)
            if isinstance(item, File):
                ttk.Button(frame, text=tr("Browse…", "Procurar…"),
                           command=lambda item=item: self.browse(item)).grid(row=row, column=2, padx=(8, 0))
        self.error = ttk.Label(frame, foreground="#b00020")
        self.error.grid(row=len(fields), column=0, columnspan=3, sticky="w")
        buttons = ttk.Frame(frame)
        buttons.grid(row=len(fields) + 1, column=0, columnspan=3, sticky="e", pady=(8, 0))
        ttk.Button(buttons, text=tr("Cancel", "Cancelar"), command=root.destroy).grid(row=0, column=0, padx=8)
        ttk.Button(buttons, text="OK", command=self.accept).grid(row=0, column=1)
        root.bind("<Return>", lambda event: self.accept())
        root.bind("<Escape>", lambda event: root.destroy())
        # The studio waits for the plugin, so the window must not open behind it.
        root.attributes("-topmost", True)

    def browse(self, item):
        from tkinter import filedialog
        path = filedialog.askopenfilename(parent=self.root, filetypes=list(item.types))
        if path:
            self.variables[item.key].set(path)

    def accept(self):
        try:
            self.answers = {item.key: item.parse(self.variables[item.key].get()) for item in self.fields}
        except ValueError as error:
            self.error.configure(text=str(error))
            return
        self.root.destroy()


def ask(title, fields):
    """Show the window and return {key: value}. Raises Cancelled when it is closed."""
    form = Form(title, fields)
    form.root.mainloop()
    if form.answers is None:
        raise Cancelled
    return form.answers
