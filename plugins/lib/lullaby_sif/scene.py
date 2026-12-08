"""Scenes, layers and the values inside them."""
import gzip
import io
import zipfile
from pathlib import Path

from . import nodes, xml
from .nodes import BoneRef, Ref, Waypoint
from .times import EPSILON, parse_time

# Versions Synfig 1.4 and Lullaby both read.
LAYER_VERSIONS = {"group": "0.3", "switch": "0.0", "lullaby_node_graph": "1.0", "lullaby_node_params": "1.0",
                  "lullaby_curve_deform": "0.1",
                  "sound": "0.1", "import": "0.1",
                  "solid_color": "0.1", "circle": "0.2", "polygon": "0.1", "blur": "0.3", "translate": "0.1",
                  "rotate": "0.1", "zoom": "0.1", "region": "0.1", "outline": "0.3", "advanced_outline": "0.3"}


class Value:
    """A layer parameter or an exported value. Get one from a layer or a scene."""

    def __init__(self, scene, parent, node=None):
        self._scene = scene
        self._parent = parent  # the <param>, or <defs> for an exported value
        self._node = node  # only for exported values

    @property
    def ref(self):
        """Ref when this parameter is linked to an exported value, else None."""
        use = None if self._node is not None else self._parent.get("use")
        return Ref.from_path(use) if use else None

    @property
    def node(self):
        """The XML element, following a link to an exported value."""
        if self._node is not None:
            return self._node
        if self.ref is not None:
            return self._scene.exported(self.ref).node
        return xml.elements(self._parent)[0]

    @property
    def type(self):
        return nodes.node_type(self.node)

    @property
    def is_animated(self):
        return self.node.tag == "animated"

    @property
    def is_constant(self):
        return nodes.is_constant(self.node)

    def get(self):
        """Python value of a fixed value. Use waypoints() for an animation."""
        if not self.is_constant:
            raise ValueError(f"The value is not fixed, it is <{self.node.tag}>")
        return nodes.read(self.node, self._scene.fps)

    def set(self, value, type=None):
        """Replace the value, or link it when given a Ref.

        On a linked parameter this breaks the link; to change the exported value
        itself, use scene.exported(name).set(...).

        >>> layer.param("color").set((1, 0, 0, 1))
        >>> layer.param("color").set(Ref("Skin"))
        """
        if isinstance(value, Ref):
            if self._node is not None:
                raise ValueError("An exported value cannot be a link to another one")
            self._clear()
            self._parent.set("use", value.path)
            return
        self._replace(nodes.constant(value, type or self.type))

    def waypoints(self):
        """List of Waypoint; empty when the value is not animated."""
        if not self.is_animated:
            return []
        return [nodes.read_waypoint(item, self._scene.fps) for item in self.node.findall("waypoint")]

    def set_waypoints(self, waypoints):
        """Replace the whole animation."""
        self._target()._replace(nodes.animated(self.type, waypoints))

    def set_waypoint(self, time, value, before="clamped", after=None):
        """Add one key, or replace the one at the same time. Time is in seconds.

        >>> layer.param("origin").set_waypoint(scene.seconds(12), (1, 0), "linear")
        """
        target = self._target()
        if not (target.is_animated or target.is_constant):
            raise ValueError(f"Cannot animate a converter (<{target.node.tag}>)")
        new = nodes.make_waypoint(Waypoint(time, value, before, after or before), target.type)
        if not target.is_animated:
            target._replace(nodes.animated(target.type, []))
        node, position = target.node, 0
        for index, item in enumerate(list(node)):
            if item.tag != "waypoint":
                continue
            distance = parse_time(item.get("time"), self._scene.fps) - time
            if abs(distance) < EPSILON:
                node.remove(item)
                position = index
                break
            if distance > 0:
                break
            position = index + 1
        node.insert(position, new)

    def export(self, name):
        """Move the value to the Library, link this parameter to it and return the Ref."""
        if self.ref is not None:
            return self.ref
        ref = self._scene.export(name, self.node)
        self.set(ref)
        return ref

    def _target(self):
        return self if self.ref is None else self._scene.exported(self.ref)

    def _clear(self):
        for child in list(self._parent):
            self._parent.remove(child)
        self._parent.text = None
        self._parent.attrib.pop("use", None)

    def _replace(self, new):
        if self._node is not None:
            old = self._node
            for name in ("id", "guid"):
                if old.get(name):
                    new.set(name, old.get(name))
            new.tail = old.tail
            self._parent[list(self._parent).index(old)] = new
            self._node = new
            return
        self._clear()
        self._parent.append(new)


class Canvas:
    """Something that holds layers: the scene, or the inside of a group."""

    def __init__(self, scene, element):
        self._scene = scene
        self.element = element

    @property
    def children(self):
        """Direct layers, from the bottom to the top."""
        return [Layer(self._scene, item) for item in self.element.findall("layer")]

    def layers(self, name=None, type=None):
        """Every matching layer, including the ones inside groups.

        >>> scene.layers(type="circle")
        """
        found = (Layer(self._scene, item) for item in self.element.iter("layer"))
        return [layer for layer in found
                if (name is None or layer.name == name) and (type is None or layer.type == type)]

    def find(self, path):
        """Layer by path: "Body/Arm/Hand", or a list when names contain a slash."""
        canvas, layer = self, None
        for name in path.split("/") if isinstance(path, str) else path:
            layer = next((item for item in canvas.children if item.name == name), None) if canvas else None
            if layer is None:
                raise KeyError(f"No layer {name!r} in path {path!r}")
            canvas = layer.canvas
        return layer

    def add_layer(self, type, name="", params=None, index=None, version=None):
        """Add a layer on top, or at a position counted from the bottom.

        Numbers follow Python types: write 1.0, not 1, for a real parameter.

        >>> scene.add_layer("circle", "Moon", {"radius": 1.5, "origin": (0.0, 0.0)})
        """
        version = version or LAYER_VERSIONS.get(type)
        if version is None:
            raise ValueError(f"Say the version of the {type!r} layer")
        element = xml.Element("layer", {"type": type, "active": "true", "version": version, "desc": name})
        element.tail = "\n"
        layers = self.element.findall("layer")
        if index is not None and index < len(layers):
            self.element.insert(list(self.element).index(layers[index]), element)
        else:
            self.element.append(element)
        layer = Layer(self._scene, element)
        for key, value in (params or {}).items():
            layer.set(key, value)
        return layer

    def add_group(self, name, layers=(), type="group", index=None):
        """Add a group and move the given direct layers of this canvas into it."""
        for layer in layers:
            if layer.element not in list(self.element):
                raise ValueError(f"{layer.name!r} is not directly in this canvas")
        group = self.add_layer(type, name, index=index)
        canvas = xml.SubElement(xml.SubElement(group.element, "param", {"name": "canvas"}), "canvas")
        for layer in layers:
            self.element.remove(layer.element)
            canvas.append(layer.element)
        group.set("transformation", nodes.composite("transformation"))
        return group

    def add_switch(self, name, active="", layers=(), index=None):
        """Add a Switch Group that shows only the layer called `active`.

        >>> mouth = scene.add_switch("Mouth", "closed", [closed, open])
        >>> mouth.param("layer_name").set_waypoint(0.5, "open", "constant")
        """
        group = self.add_group(name, layers, "switch", index)
        group.set("layer_name", active, "string")
        return group

    def add_node_graph(self, name="Node Graph", graph_xml="", layers=(), index=None):
        """Add a Lullaby Node Graph layer (Harmony-style compositing and transform DAG)."""
        group = self.add_group(name, layers, "lullaby_node_graph", index)
        group.set("graph_xml", graph_xml, "string")
        return group

    def add_sound(self, name, filename, delay=0.0, volume=1.0):
        """Add a sound layer. Use a path relative to the scene; delay is in seconds."""
        layer = self.add_layer("sound", name, {"filename": Path(filename).as_posix()})
        layer.set("delay", delay, "time")
        layer.set("volume", volume, "real")
        return layer

    def add_image(self, name, filename, top_left=None, bottom_right=None):
        """Add an image. It fills the scene unless the corners are given."""
        left, top, right, bottom = self._scene.view_box
        return self.add_layer("import", name, {
            "filename": Path(filename).as_posix(),
            "tl": nodes.constant(top_left or (left, top), "vector"),
            "br": nodes.constant(bottom_right or (right, bottom), "vector")})


class Layer:
    """One layer. `element` gives access to the XML for anything not covered here."""

    def __init__(self, scene, element):
        self._scene = scene
        self.element = element

    def __eq__(self, other):
        return isinstance(other, Layer) and self.element is other.element

    def __hash__(self):
        return hash(self.element)

    def __repr__(self):
        return f"<Layer {self.type} {self.name!r}>"

    @property
    def type(self):
        return self.element.get("type")

    @property
    def name(self):
        return self.element.get("desc", "")

    @name.setter
    def name(self, value):
        self.element.set("desc", value)

    @property
    def active(self):
        return self.element.get("active", "true") != "false"

    @active.setter
    def active(self, value):
        self.element.set("active", "true" if value else "false")

    @property
    def exclude_from_rendering(self):
        return self.element.get("exclude_from_rendering", "false") == "true"

    @exclude_from_rendering.setter
    def exclude_from_rendering(self, value):
        self.element.set("exclude_from_rendering", "true" if value else "false")

    @property
    def canvas(self):
        """What is inside a group or switch; None for other layers and linked files."""
        element = self.element.find("param[@name='canvas']/canvas")
        return None if element is None else Canvas(self._scene, element)

    @property
    def params(self):
        """Parameters written in the file, by name."""
        return {item.get("name"): Value(self._scene, item) for item in self.element.findall("param")}

    def param(self, name):
        """A parameter as a Value. KeyError when the file leaves it at its default."""
        try:
            return self.params[name]
        except KeyError:
            raise KeyError(f"{self!r} has no parameter {name!r}") from None

    def set(self, name, value, type=None):
        """Set a parameter, creating it when the file does not have it.

        >>> layer.set("amount", 0.5)
        """
        existing = self.params.get(name)
        if existing is None:
            # Check the value first, so that an error leaves the layer untouched.
            node = None if isinstance(value, Ref) else nodes.constant(value, type)
            param = xml.SubElement(self.element, "param", {"name": name})
            if node is None:
                param.set("use", value.path)
            else:
                param.append(node)
        else:
            existing.set(value, type)


class Scene(Canvas):
    """A scene file.

    >>> scene = Scene.open("shot.sifz")
    >>> scene.find("Body/Arm").active = False
    >>> scene.save()
    """

    def __init__(self, root, path=None, kind=".sif", container=None):
        super().__init__(self, root)
        self.path = path
        self._kind = kind
        self._container = container  # other files of an .sfg: [(ZipInfo, bytes)]

    @classmethod
    def open(cls, path):
        """Open a .sif, .sifz or .sfg file."""
        path = Path(path)
        data = path.read_bytes()
        kind, container = ".sif", None
        if data[:2] == b"PK":
            kind, container = ".sfg", []
            with zipfile.ZipFile(io.BytesIO(data)) as archive:
                # Synfig keeps old copies in the file; the last one counts.
                files = {info.filename: info for info in archive.infolist()}
                project = next((name for name in ("project.sif", "project.sifz") if name in files), None)
                if project is None:
                    raise ValueError(f"{path} has no project inside")
                data = archive.read(files[project])
                container = [(info, archive.read(info)) for name, info in files.items()
                             if name not in ("project.sif", "project.sifz")]
        if data[:2] == b"\x1f\x8b":
            data = gzip.decompress(data)
            kind = kind if container is not None else ".sifz"
        root = xml.parse(data)
        if root.tag != "canvas":
            raise ValueError(f"{path} is not a scene")
        return cls(root, path, kind, container)

    @classmethod
    def new(cls, width=1920, height=1080, fps=24, frames=120):
        """An empty scene, with the same units as a new scene in the studio."""
        half_height = 2.25
        half_width = half_height * width / height
        root = xml.Element("canvas", {
            "version": "1.2", "width": str(width), "height": str(height),
            "xres": "2834.645669", "yres": "2834.645669",
            "view-box": f"{-half_width:.6f} {half_height:.6f} {half_width:.6f} {-half_height:.6f}",
            "antialias": "1", "fps": f"{fps:.3f}", "begin-time": "0f", "end-time": f"{frames - 1}f",
            "bgcolor": "0.500000 0.500000 0.500000 1.000000"})
        root.text = "\n"
        return cls(root)

    def save(self, path=None):
        """Save, by default over the original file. The extension picks the format."""
        path = Path(path or self.path)
        kind = path.suffix.lower() if path.suffix.lower() in (".sif", ".sifz", ".sfg") else self._kind
        if self._container and kind != ".sfg":
            raise ValueError("This scene has files embedded in it and can only be saved as .sfg")
        data = xml.serialize(self.element)
        if kind != ".sif":
            data = gzip.compress(data, mtime=0)
        if kind == ".sfg":
            buffer = io.BytesIO()
            with zipfile.ZipFile(buffer, "w") as archive:
                for info, content in self._container or []:
                    archive.writestr(info, content)
                archive.writestr(zipfile.ZipInfo("project.sifz"), data)
            data = buffer.getvalue()
        path.write_bytes(data)
        self.path = path

    # Canvas settings

    @property
    def fps(self):
        return float(self.element.get("fps", 24))

    @property
    def width(self):
        return int(self.element.get("width"))

    @property
    def height(self):
        return int(self.element.get("height"))

    @property
    def view_box(self):
        """Left, top, right and bottom in canvas units."""
        return tuple(float(number) for number in self.element.get("view-box").split())

    @property
    def begin(self):
        """Time of the first frame, in seconds."""
        return parse_time(self.element.get("begin-time", "0"), self.fps)

    @property
    def end(self):
        """Time of the last frame, in seconds."""
        return parse_time(self.element.get("end-time", "0"), self.fps)

    @property
    def frame_count(self):
        return self.frame(self.end) - self.frame(self.begin) + 1

    @property
    def duration(self):
        """Seconds on screen, counting the last frame."""
        return self.frame_count / self.fps

    def seconds(self, frame):
        """Time of a frame number."""
        return frame / self.fps

    def frame(self, seconds):
        """Frame number nearest to a time."""
        return round(seconds * self.fps)

    # Library

    def library(self):
        """Exported values by name."""
        defs = self.element.find("defs")
        found = [] if defs is None else xml.elements(defs)
        return {item.get("id"): Value(self, defs, item) for item in found if item.tag != "canvas"}

    def exported(self, name):
        """An exported value.

        >>> scene.exported("Skin").set((0.8, 0.5, 0.4, 1))  # changes every linked layer
        """
        try:
            return self.library()[name]
        except KeyError:
            raise KeyError(f"No exported value {name!r}") from None

    def export(self, name, value, type=None):
        """Add a value to the Library and return its Ref.

        >>> skin = scene.export("Skin", (0.8, 0.5, 0.4, 1.0))
        >>> layer.set("color", skin)
        """
        if name != _valid_name(name):
            raise ValueError(f"{name!r} cannot name an exported value; try {_valid_name(name)!r}")
        if name in self.library():
            raise ValueError(f"{name!r} is already in the Library")
        node = nodes.constant(value, type)
        node.set("id", name)
        node.tail = "\n"
        defs = self.element.find("defs")
        if defs is None:
            defs = xml.Element("defs")
            defs.tail = "\n"
            layers = self.element.findall("layer")
            position = list(self.element).index(layers[0]) if layers else len(self.element)
            self.element.insert(position, defs)
        # Synfig's order: fixed values, then the ones that may use them, then canvases.
        found = list(defs)
        position = next((i for i, item in enumerate(found) if item.tag == "canvas"
                         or (nodes.is_constant(node) and isinstance(item.tag, str)
                             and not nodes.is_constant(item))), len(found))
        defs.insert(position, node)
        return Ref(name)

    def free_name(self, name):
        """A valid name that is not in the Library yet, based on any text."""
        base = candidate = _valid_name(name)
        number = 2
        while candidate in self.library():
            candidate = f"{base}_{number}"
            number += 1
        return candidate

    # Bones and selection

    def bones(self):
        """Every bone, in file order, as BoneRef."""
        return [BoneRef(item.findtext("name/string", ""), item.get("guid"))
                for item in self.element.findall("bones/bone")]

    def bone(self, name):
        for bone in self.bones():
            if bone.name == name:
                return bone
        raise KeyError(f"No bone {name!r}")

    def layer_at(self, path):
        """Layer for a path given by the studio, such as "/layer[2]/param[@name='canvas']/canvas/layer[1]"."""
        canvas_path, _, rest = path.partition("/")
        element = self.element
        for name in filter(None, canvas_path.split(":")):
            element = next((item for item in element.findall("defs/canvas") if item.get("id") == name), None)
            if element is None:
                break
        layer = None if element is None else element.find(rest)
        if layer is None:
            raise KeyError(f"No layer at {path!r}")
        return Layer(self, layer)


def _valid_name(name):
    # Synfig compares bytes, so it also refuses some accented letters.
    bad = b" :#@$^&()*\t\n\r\v\f\x85\xa0"
    text = "".join("_" if any(byte in bad for byte in char.encode("utf-8")) else char for char in name)
    return "_" + text if not text or text[0] in "0123456789" else text
