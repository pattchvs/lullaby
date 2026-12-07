"""Values, animations and converters as scene XML.

Wherever a value is expected you can pass a plain Python value, an element made
by one of these functions, or a Ref to a value exported to the Library.
"""
import copy
from dataclasses import dataclass, field
from typing import Any

from .times import format_time, parse_time
from .xml import Element, SubElement, elements

INTERPOLATIONS = ("auto", "clamped", "linear", "constant", "halt", "manual")
_LIST_TAGS = ("list", "static_list", "dynamic_list", "bline", "wplist", "dilist")
_PLAIN_TAGS = ("real", "integer", "bool", "angle", "time", "string", "vector", "color", "transformation", "list",
               "gradient", "segment", "bline_point", "width_point", "dash_item", "canvas", "bone_valuenode")


class Ref(str):
    """Name of a value exported to the Library."""

    @property
    def path(self):
        """The reference as written in the file; valid inside any group."""
        return str(self) if ":" in self or "#" in self else ":" + self

    @classmethod
    def from_path(cls, path):
        return cls(path[1:] if path.startswith(":") and path.count(":") == 1 and "#" not in path else path)


@dataclass(frozen=True)
class BoneRef:
    """A bone of the scene, from Scene.bones()."""
    name: str
    guid: str


@dataclass
class Waypoint:
    """One key of an animation. Time is in seconds."""
    time: float
    value: Any
    before: str = "clamped"
    after: str = "clamped"
    extra: dict = field(default_factory=dict)  # tension, bias and similar attributes


def is_element(value):
    return hasattr(value, "tag") and hasattr(value, "attrib")


def is_constant(node):
    """False for animations and converters."""
    return node.tag in _PLAIN_TAGS


def node_type(node):
    """Type name of an element: "real", "vector", "list"..."""
    if node.tag in _LIST_TAGS:
        return "list"
    return node.tag if is_constant(node) else node.get("type")


def guess_type(value):
    """Synfig type that fits a Python value."""
    if is_element(value):
        return node_type(value)
    if isinstance(value, Ref):
        raise ValueError("Say the type when using an exported value here")
    if isinstance(value, BoneRef):
        return "bone_valuenode"
    for python_type, name in ((bool, "bool"), (int, "integer"), (float, "real"), (str, "string")):
        if isinstance(value, python_type):
            return name
    if isinstance(value, (tuple, list)) and len(value) in (2, 4):
        return "vector" if len(value) == 2 else "color"
    raise TypeError(f"No scene type for {value!r}")


def constant(value, type=None):
    """Element for a fixed value.

    Types: real, integer, bool, angle (degrees), time (seconds), string,
    vector (x, y) and color (r, g, b, a; linear light, 0 to 1).

    >>> constant(45, "angle")
    """
    type = type or guess_type(value)
    if is_element(value):
        if node_type(value) != type:
            raise TypeError(f"Expected {type}, got {node_type(value)}")
        return copy.deepcopy(value)
    node = Element(type)
    if type == "real":
        node.set("value", f"{float(value):.10f}")
    elif type == "angle":
        node.set("value", f"{float(value):.6f}")
    elif type == "integer":
        node.set("value", str(int(value)))
    elif type == "bool":
        node.set("value", "true" if value else "false")
    elif type == "time":
        node.set("value", format_time(value))
    elif type == "string":
        node.text = str(value)
    elif type in ("vector", "color"):
        names, digits = ("xy", 10) if type == "vector" else ("rgba", 6)
        if len(value) != len(names):
            raise ValueError(f"A {type} has {len(names)} numbers, got {value!r}")
        for name, number in zip(names, value):
            SubElement(node, name).text = f"{float(number):.{digits}f}"
    elif type == "bone_valuenode":
        node.set("type", "bone_object")
        node.set("guid", value.guid)
    else:
        raise TypeError(f"Cannot write a {type} from {value!r}")
    return node


def read(node, fps=24.0):
    """Python value of a fixed element; other elements are returned as a copy."""
    if node.tag in ("real", "angle"):
        return float(node.get("value"))
    if node.tag == "integer":
        return int(node.get("value"))
    if node.tag == "bool":
        return node.get("value").lower() in ("true", "1")
    if node.tag == "time":
        return parse_time(node.get("value"), fps)
    if node.tag == "string":
        return node.text or ""
    if node.tag in ("vector", "color"):
        return tuple(float(child.text) for child in elements(node))
    return copy.deepcopy(node)


def make_waypoint(waypoint, type):
    for side in (waypoint.before, waypoint.after):
        if side not in INTERPOLATIONS:
            raise ValueError(f"Unknown interpolation {side!r}; use one of {', '.join(INTERPOLATIONS)}")
    node = Element("waypoint", {"time": format_time(waypoint.time)})
    if isinstance(waypoint.value, Ref):
        node.set("use", waypoint.value.path)
    else:
        node.append(constant(waypoint.value, type))
    node.set("before", waypoint.before)
    node.set("after", waypoint.after)
    for name, value in waypoint.extra.items():
        node.set(name, value)
    return node


def read_waypoint(node, fps):
    known = ("time", "use", "before", "after")
    value = Ref.from_path(node.get("use")) if node.get("use") else read(elements(node)[0], fps)
    return Waypoint(parse_time(node.get("time"), fps), value, node.get("before", "clamped"),
                    node.get("after", "clamped"), {k: v for k, v in node.items() if k not in known})


def animated(type, waypoints):
    """Animation from a list of Waypoint.

    >>> animated("angle", [Waypoint(0, 0), Waypoint(1, 90, before="linear")])
    """
    node = Element("animated", {"type": type})
    for waypoint in sorted(waypoints, key=lambda item: item.time):
        node.append(make_waypoint(waypoint, type))
    return node


# Inputs of each converter: name -> type, where None means the converter's own type.
CONVERTERS = {
    "linear": {"slope": None, "offset": None},
    "scale": {"link": None, "scalar": "real"},
    "add": {"lhs": None, "rhs": None, "scalar": "real"},
    "subtract": {"lhs": None, "rhs": None, "scalar": "real"},
    "range": {"min": None, "max": None, "link": None},
    "vectorx": {"vector": "vector"},
    "vectory": {"vector": "vector"},
    "compare": {"lhs": "real", "rhs": "real", "greater": "bool", "equal": "bool", "less": "bool"},
    "fromreal": {"link": "real"},
    "reciprocal": {"link": None, "epsilon": "real", "infinite": "real"},
    "switch": {"link_off": None, "link_on": None, "switch": "bool"},
    "timeloop": {"link": None, "link_time": "time", "local_time": "time", "duration": "time"},
    "random": {"link": None, "radius": "real", "seed": "integer", "speed": "real", "smooth": "integer",
               "loop": "real"},
    "bone_link": {"bone": "bone_valuenode", "base_value": None, "translate": "bool", "rotate": "bool",
                  "skew": "bool", "scale_x": "bool", "scale_y": "bool"},
}
COMPOSITES = {
    "vector": {"x": "real", "y": "real"},
    "color": {"red": "real", "green": "real", "blue": "real", "alpha": "real"},
    "transformation": {"offset": "vector", "angle": "angle", "skew_angle": "angle", "scale": "vector"},
    "bline_point": {"point": "vector", "width": "real", "origin": "real", "split": "bool", "t1": "vector",
                    "t2": "vector", "split_radius": "bool", "split_angle": "bool"},
}


def convert(converter, type, inputs):
    """Any converter, with every input given. Prefer the functions below."""
    names = COMPOSITES.get(type) if converter == "composite" else CONVERTERS[converter]
    if names is None:
        raise TypeError(f"Composite does not support {type}")
    if set(inputs) != set(names):
        raise TypeError(f"{converter} of {type} takes {', '.join(names)}; got {', '.join(inputs)}")
    node = Element(converter, {"type": type})
    for name, input_type in names.items():
        if isinstance(inputs[name], Ref):
            node.set(name, inputs[name].path)
        else:
            SubElement(node, name).append(constant(inputs[name], input_type or type))
    return node


def linear(type, slope, offset):
    """slope * time in seconds + offset.

    >>> linear("angle", slope=90, offset=0)  # a quarter turn per second
    """
    return convert("linear", type, {"slope": slope, "offset": offset})


def scale(type, link, scalar):
    """link * scalar.

    >>> scale("vector", Ref("Hand"), 0.5)
    """
    return convert("scale", type, {"link": link, "scalar": scalar})


def reciprocal(link, epsilon=1e-6, infinite=999999.0):
    """1 / link for a real value.

    >>> reciprocal(Ref("cam_zoom"))
    """
    return convert("reciprocal", "real", {"link": link, "epsilon": epsilon, "infinite": infinite})


def add(type, lhs, rhs, scalar=1.0):
    """(lhs + rhs) * scalar."""
    return convert("add", type, {"lhs": lhs, "rhs": rhs, "scalar": scalar})


def subtract(type, lhs, rhs, scalar=1.0):
    """(lhs - rhs) * scalar."""
    return convert("subtract", type, {"lhs": lhs, "rhs": rhs, "scalar": scalar})


def range_clamp(type, link, minimum, maximum):
    """Clamp link between minimum and maximum."""
    return convert("range", type, {"min": minimum, "max": maximum, "link": link})


def vector_x(vector):
    """X coordinate of a vector, as real."""
    return convert("vectorx", "real", {"vector": vector})


def vector_y(vector):
    """Y coordinate of a vector, as real."""
    return convert("vectory", "real", {"vector": vector})


def compare(lhs, rhs, greater=False, equal=False, less=False):
    """Compare two real values, returning bool."""
    return convert("compare", "bool", {"lhs": lhs, "rhs": rhs, "greater": greater, "equal": equal, "less": less})


def from_real(type, link):
    """Convert a real value to time, angle, integer or bool."""
    return convert("fromreal", type, {"link": link})


def composite(type, **parts):
    """Build a vector, color, transformation or bline_point from separate parts.

    >>> composite("vector", x=Ref("Slider"), y=0)
    """
    if type == "transformation":
        parts = {"offset": (0, 0), "angle": 0, "skew_angle": 0, "scale": (1, 1), **parts}
    return convert("composite", type, parts)


def switch(type, off, on, switch):
    """`on` while switch is true, otherwise `off`.

    >>> switch("color", off=Ref("Day"), on=Ref("Night"), switch=Ref("IsNight"))
    """
    return convert("switch", type, {"link_off": off, "link_on": on, "switch": switch})


def time_loop(type, link, duration, link_time=0, local_time=0):
    """Repeat `duration` seconds of link, starting at link_time.

    >>> time_loop("angle", swing, duration=1)
    """
    return convert("timeloop", type, {"link": link, "link_time": link_time, "local_time": local_time,
                                      "duration": duration})


def random(type, link, radius=1, seed=0, speed=1, smooth=4, loop=0):
    """link plus noise of up to `radius`. The same seed always gives the same noise.

    >>> random("vector", (0, 0), radius=0.05, seed=7)  # camera shake
    """
    return convert("random", type, {"link": link, "radius": radius, "seed": seed, "speed": speed,
                                    "smooth": smooth, "loop": loop})


def bone_link(type, bone, base_value, translate=True, rotate=True, skew=True, scale_x=True, scale_y=True):
    """Make a value follow a bone from Scene.bones().

    >>> bone_link("vector", scene.bone("Arm"), (0, 0))
    """
    return convert("bone_link", type, {"bone": bone, "base_value": base_value, "translate": translate,
                                       "rotate": rotate, "skew": skew, "scale_x": scale_x, "scale_y": scale_y})
