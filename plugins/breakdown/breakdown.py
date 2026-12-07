#!/usr/bin/env python3
"""Insert a blended breakdown pose between the previous and next keyframes.

Supports percentages below 0% (anticipation) and above 100% (overshoot),
shortest-path angle interpolation, linear-light color blending, spline points,
linked Library animations, and animated bones.
"""
from dataclasses import dataclass
import sys
from pathlib import Path

sys.dont_write_bytecode = True  # the installed folder must not change
sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "lib"))

from lullaby_sif import PluginError, Ref, Waypoint, run_plugin, tr  # noqa: E402
from lullaby_sif import nodes  # noqa: E402
from lullaby_sif.dialogs import Check, Choice, Number, Text, ask  # noqa: E402
from lullaby_sif.times import EPSILON, parse_time  # noqa: E402

_INTERPOLATIONS = ("clamped", "linear", "auto", "halt", "constant")
_SUPPORTED_TYPES = ("real", "integer", "angle", "vector", "color", "time", "bool", "string")
_BONE_TAGS = ("origin", "angle", "scalelx", "scalex", "length", "width", "tipwidth", "bone_depth")


@dataclass(frozen=True)
class BreakdownReport:
    """Summary returned by apply_breakdown()."""
    updated_params: int
    updated_bones: int


def blend_value(v_type, prev_val, next_val, percent):
    """Compute prev + (percent / 100) * (next - prev) with shortest-path angles and linear colors."""
    p = percent / 100.0
    if v_type in ("real", "time"):
        return prev_val + p * (next_val - prev_val)
    if v_type == "integer":
        return round(prev_val + p * (next_val - prev_val))
    if v_type == "angle":
        diff = (next_val - prev_val + 180.0) % 360.0 - 180.0
        return prev_val + p * diff
    if v_type == "vector":
        return (
            prev_val[0] + p * (next_val[0] - prev_val[0]),
            prev_val[1] + p * (next_val[1] - prev_val[1]),
        )
    if v_type == "color":
        return tuple(
            max(0.0, min(1.0, a + p * (b - a)))
            for a, b in zip(prev_val, next_val)
        )
    if v_type in ("bool", "string"):
        return prev_val if p < 0.5 else next_val
    raise TypeError(f"Unsupported breakdown type {v_type!r}")


def _insert_breakdown_waypoint(anim_node, target_time, percent, fps, interpolation="clamped"):
    v_type = anim_node.get("type")
    if v_type not in _SUPPORTED_TYPES:
        return False
    waypoints = [nodes.read_waypoint(item, fps) for item in anim_node.findall("waypoint")]
    if len(waypoints) < 2:
        return False

    prev_wp = None
    next_wp = None
    for wp in sorted(waypoints, key=lambda item: item.time):
        if wp.time < target_time - EPSILON:
            prev_wp = wp
        elif wp.time > target_time + EPSILON:
            next_wp = wp
            break
    if prev_wp is None or next_wp is None:
        return False
    if isinstance(prev_wp.value, Ref) or isinstance(next_wp.value, Ref):
        return False

    blended = blend_value(v_type, prev_wp.value, next_wp.value, percent)
    new_wp = nodes.make_waypoint(Waypoint(target_time, blended, interpolation, interpolation), v_type)

    position = 0
    for index, item in enumerate(list(anim_node)):
        if item.tag != "waypoint":
            continue
        distance = parse_time(item.get("time"), fps) - target_time
        if abs(distance) < EPSILON:
            anim_node.remove(item)
            position = index
            break
        if distance > 0:
            break
        position = index + 1
    anim_node.insert(position, new_wp)
    return True


def _iter_target_animated(scene, elements):
    """Yield unique <animated> elements owned or referenced by `elements`."""
    seen = set()
    library = scene.library()

    def walk(el):
        for child in list(el):
            if not isinstance(child.tag, str) or child.tag in ("defs", "bones"):
                continue
            if child.tag == "param" and child.get("use"):
                ref = Ref.from_path(child.get("use"))
                exported = library.get(str(ref))
                if exported is not None and exported.is_animated and id(exported.node) not in seen:
                    seen.add(id(exported.node))
                    yield exported.node
            elif child.tag == "animated":
                if id(child) not in seen:
                    seen.add(id(child))
                    yield child
            else:
                yield from walk(child)

    for root in elements:
        yield from walk(root)


def apply_breakdown(scene, target_time, percent=50.0, layers=None, group_name="",
                    include_bones=True, interpolation="clamped"):
    """Insert a breakdown pose at `target_time` (seconds) across matching animated parameters."""
    if interpolation not in nodes.INTERPOLATIONS:
        raise ValueError(f"Unknown interpolation {interpolation!r}")

    if group_name and group_name.strip():
        matches = scene.layers(group_name.strip())
        if not matches:
            raise ValueError(f"No layer or group named {group_name.strip()!r}")
        target_elements = [layer.element for layer in matches]
    elif layers:
        target_elements = [layer.element for layer in layers]
    else:
        target_elements = [layer.element for layer in scene.children]

    updated_params = 0
    for anim_node in _iter_target_animated(scene, target_elements):
        if _insert_breakdown_waypoint(anim_node, target_time, percent, scene.fps, interpolation):
            updated_params += 1

    updated_bones = 0
    if include_bones:
        for bone in scene.element.findall("bones/bone"):
            for tag in _BONE_TAGS:
                holder = bone.find(tag)
                if holder is None:
                    continue
                anim_node = holder.find("animated")
                if anim_node is not None and _insert_breakdown_waypoint(
                    anim_node, target_time, percent, scene.fps, interpolation
                ):
                    updated_bones += 1

    return BreakdownReport(updated_params, updated_bones)


def _fields(default_frame):
    return [
        Number("percent", tr("Breakdown (%)", "Porcentagem (%)"), 50.0, -300.0, 400.0),
        Number("frame", tr("Frame", "Quadro"), int(default_frame), 0),
        Text("group", tr("Group name (optional)", "Nome do grupo (opcional)"), ""),
        Choice("interpolation", tr("Interpolation", "Interpolação"), default="clamped", options=_INTERPOLATIONS),
        Check("include_bones", tr("Include animated bones", "Incluir ossos animados"), True),
    ]


def _read_options(scene, context):
    default_frame = max(0, scene.frame(context.current_time))
    fields = _fields(default_frame)
    if context.dialog:
        answers = {}
        try:
            for item in fields:
                raw = context.dialog.get(item.key)
                if raw is None:
                    answers[item.key] = item.default
                elif isinstance(item, Check):
                    answers[item.key] = str(raw).strip().lower() in ("1", "true", "yes")
                else:
                    answers[item.key] = item.parse(str(raw))
        except ValueError as error:
            raise PluginError(str(error)) from None
        return answers
    return ask(tr("Breakdown Pose", "Pose intermediária (Breakdown)"), fields)


def main(scene, context):
    options = _read_options(scene, context)
    try:
        report = apply_breakdown(
            scene,
            target_time=scene.seconds(options["frame"]),
            percent=options["percent"],
            layers=context.selected or None,
            group_name=options["group"],
            include_bones=options["include_bones"],
            interpolation=options["interpolation"],
        )
    except ValueError as error:
        raise PluginError(str(error)) from None

    if report.updated_params + report.updated_bones == 0:
        raise PluginError(tr(
            "No animated parameters with keyframes before and after this frame were found.",
            "Nenhum parâmetro animado com keyframes antes e depois deste quadro foi encontrado.",
        ))


if __name__ == "__main__":
    run_plugin(main)
