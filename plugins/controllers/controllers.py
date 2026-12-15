#!/usr/bin/env python3
"""Master controllers: 1D slider, 5-pose joystick, N×M bilinear pose grid, and Time Loop shape correction."""
from dataclasses import dataclass
import sys
from pathlib import Path

sys.dont_write_bytecode = True  # the installed folder must not change
sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "lib"))

from lullaby_sif import (PluginError, Ref, add, compare, composite, constant, from_real, range_clamp, read, run_plugin,  # noqa: E402
                         scale, subtract, switch, time_loop, tr, vector_x, vector_y)
from lullaby_sif import nodes, xml  # noqa: E402
from lullaby_sif.dialogs import Check, Choice, Number, Text, ask  # noqa: E402
from lullaby_sif.times import parse_time  # noqa: E402

CONTROLLERS_GROUP = "Controllers"
MODES = ("grid", "slider", "joystick", "timeloop", "checkbox")
_BLENDABLE_TYPES = ("real", "angle", "vector", "color")
_BONE_NUMERIC_TAGS = ("origin", "angle", "scalelx", "scalex", "length", "width", "tipwidth", "bone_depth")
_BOX_COLOR = (0.450980, 0.654902, 0.701961, 1.0)     # Lullaby blue (#73A7B3)
_GRID_COLOR = (0.450980, 0.654902, 0.701961, 0.45)
_HANDLE_COLOR = (0.898039, 0.588235, 0.768627, 1.0)  # Lullaby pink (#E596C4)


@dataclass(frozen=True)
class ControllerReport:
    """Summary returned by create_controller()."""
    name: str
    handle_ref: str
    linked_params: int
    linked_bones: int
    linked_switches: int
    linked_timeloops: int


def _pose_count(mode, cols, rows):
    if mode == "checkbox":
        return 2
    if mode in ("slider", "timeloop"):
        if cols < 2:
            raise ValueError("Slider / Time Loop needs at least 2 poses (cols >= 2)")
        return cols
    if mode == "joystick":
        return 5
    if mode == "grid":
        if cols < 2 or rows < 2:
            raise ValueError("Pose grid needs at least 2 columns and 2 rows")
        return cols * rows
    raise ValueError(f"Unknown controller mode {mode!r}; use one of {', '.join(MODES)}")


def _lerp_value(v_type, a, b, t):
    if v_type in ("real", "angle"):
        return a + (b - a) * t
    if v_type in ("vector", "color"):
        return tuple(ca + (cb - ca) * t for ca, cb in zip(a, b))
    return a


def _sample_animated(anim_node, fps, sample_times):
    """Sample an <animated> element at each time in `sample_times` (seconds)."""
    v_type = anim_node.get("type")
    raw_wps = [nodes.read_waypoint(item, fps) for item in anim_node.findall("waypoint")]
    if not raw_wps:
        return None
    # Skip animations whose waypoints reference exported values (cannot be baked into constants).
    if any(isinstance(wp.value, Ref) for wp in raw_wps):
        return None
    raw_wps.sort(key=lambda item: item.time)

    samples = []
    for t in sample_times:
        if t <= raw_wps[0].time + 1e-6:
            samples.append(raw_wps[0].value)
            continue
        if t >= raw_wps[-1].time - 1e-6:
            samples.append(raw_wps[-1].value)
            continue
        for left, right in zip(raw_wps, raw_wps[1:]):
            if left.time - 1e-6 <= t <= right.time + 1e-6:
                if abs(t - left.time) <= 1e-6 or left.after == "constant" or v_type not in _BLENDABLE_TYPES:
                    samples.append(left.value)
                elif abs(t - right.time) <= 1e-6:
                    samples.append(right.value)
                else:
                    alpha = (t - left.time) / (right.time - left.time)
                    samples.append(_lerp_value(v_type, left.value, right.value, alpha))
                break
    return samples


def _values_equal(v_type, a, b):
    if v_type in ("real", "angle"):
        return abs(a - b) <= 1e-6
    if v_type in ("vector", "color"):
        return all(abs(x - y) <= 1e-6 for x, y in zip(a, b))
    return a == b


def _is_zero(v_type, value):
    if v_type in ("real", "angle"):
        return abs(value) <= 1e-9
    if v_type == "vector":
        return abs(value[0]) <= 1e-9 and abs(value[1]) <= 1e-9
    return False


def _sum_terms(v_type, terms):
    if not terms:
        zero = (0.0, 0.0) if v_type == "vector" else 0.0
        return constant(zero, v_type)
    expr = terms[0]
    for term in terms[1:]:
        expr = add(v_type, expr, term)
    return expr


def _build_weighted_sum(v_type, values, weight_refs):
    """Build Σ (values[i] * weight_refs[i]) using pure Synfig converters."""
    if v_type == "color":
        channels = {}
        for idx, ch_name in enumerate(("red", "green", "blue", "alpha")):
            ch_terms = [scale("real", val[idx], w_ref) for val, w_ref in zip(values, weight_refs)
                        if abs(val[idx]) > 1e-9]
            channels[ch_name] = _sum_terms("real", ch_terms)
        return composite("color", **channels)

    terms = [scale(v_type, val, w_ref) for val, w_ref in zip(values, weight_refs) if not _is_zero(v_type, val)]
    return _sum_terms(v_type, terms)


def _diff_value(v_type, a, b):
    if v_type in ("real", "angle"):
        return a - b
    return tuple(x - y for x, y in zip(a, b))


def _build_joystick_blend(v_type, values, axis_weights):
    """5-pose joystick blend: center + Σ w_dir * (pose_dir - center)."""
    center = values[0]
    if v_type == "color":
        channels = {}
        for idx, ch_name in enumerate(("red", "green", "blue", "alpha")):
            terms = [constant(center[idx], "real")]
            for pose, w_ref in zip(values[1:], axis_weights):
                delta = pose[idx] - center[idx]
                if abs(delta) > 1e-9:
                    terms.append(scale("real", delta, w_ref))
            channels[ch_name] = _sum_terms("real", terms)
        return composite("color", **channels)

    terms = [constant(center, v_type)]
    for pose, w_ref in zip(values[1:], axis_weights):
        delta = _diff_value(v_type, pose, center)
        if not _is_zero(v_type, delta):
            terms.append(scale(v_type, delta, w_ref))
    return _sum_terms(v_type, terms)


def _select_1d_string(u_ref, names):
    """Nearest-index Switch tree over `names` for u in [0, len(names) - 1]."""
    expr = constant(names[0], "string")
    for idx in range(1, len(names)):
        cond = compare(u_ref, idx - 0.5, greater=True, equal=True)
        expr = switch("string", off=expr, on=constant(names[idx], "string"), switch=cond)
    return expr


def _select_2d_string(u_ref, v_ref, names, cols, rows):
    """Nearest-cell Switch tree over row-major `names` (cols * rows)."""
    row_exprs = [
        _select_1d_string(u_ref, names[r * cols:(r + 1) * cols])
        for r in range(rows)
    ]
    expr = row_exprs[0]
    for r in range(1, rows):
        cond = compare(v_ref, r - 0.5, greater=True, equal=True)
        expr = switch("string", off=expr, on=row_exprs[r], switch=cond)
    return expr


def _select_joystick_string(x_ref, y_ref, names):
    """5-pose joystick string selector: 0=center, 1=right, 2=left, 3=up, 4=down."""
    # Check right (+x >= 0.5), left (x <= -0.5), up (y >= 0.5), down (y <= -0.5), else center.
    expr = constant(names[0], "string")
    expr = switch("string", off=expr, on=constant(names[4], "string"), switch=compare(y_ref, -0.5, less=True, equal=True))
    expr = switch("string", off=expr, on=constant(names[3], "string"), switch=compare(y_ref, 0.5, greater=True, equal=True))
    expr = switch("string", off=expr, on=constant(names[2], "string"), switch=compare(x_ref, -0.5, less=True, equal=True))
    expr = switch("string", off=expr, on=constant(names[1], "string"), switch=compare(x_ref, 0.5, greater=True, equal=True))
    return expr


def _make_line_bline(points, loop=False):
    bline = xml.Element("bline", {"type": "bline_point", "loop": "true" if loop else "false"})
    for x, y in points:
        entry = xml.SubElement(bline, "entry")
        bp = xml.SubElement(entry, "bline_point")
        xml.SubElement(bp, "vertex").append(constant((x, y), "vector"))
        xml.SubElement(bp, "t1").append(constant((0.0, 0.0), "vector"))
        xml.SubElement(bp, "width").append(constant(1.0, "real"))
        xml.SubElement(bp, "origin").append(constant(0.5, "real"))
    return bline


def _add_outline(canvas, name, points, color, width, loop=False):
    layer = canvas.add_layer("outline", name, version="0.2")
    layer.set("color", color, "color")
    layer.set("width", width, "real")
    param = xml.SubElement(layer.element, "param", {"name": "bline"})
    param.append(_make_line_bline(points, loop=loop))
    return layer


def _corner_box(scene, existing_count, is_1d):
    """Compute a non-overlapping fixed corner box (x0, y0, width, height) in the top-right."""
    left, top, right, bottom = scene.view_box
    view_h = abs(top - bottom)
    margin = view_h * 0.06
    width = view_h * 0.28
    height = view_h * (0.06 if is_1d else 0.28)
    slot_step = view_h * 0.34
    x1 = right - margin
    x0 = x1 - width
    y1 = top - margin - existing_count * slot_step
    y0 = y1 - height
    return x0, y0, width, height


def _build_controller_widget(scene, name, mode, cols, rows, handle_ref, box):
    x0, y0, width, height = box
    x1, y1 = x0 + width, y0 + height
    stroke = max(width, height) * 0.03

    panel = next((layer for layer in scene.children if layer.type == "group" and layer.name == CONTROLLERS_GROUP), None)
    if panel is None:
        panel = scene.add_group(CONTROLLERS_GROUP)
    panel.exclude_from_rendering = True

    widget = panel.canvas.add_group(name)
    if mode in ("slider", "timeloop"):
        ym = (y0 + y1) * 0.5
        _add_outline(widget.canvas, f"{name} Track", [(x0, ym), (x1, ym)], _BOX_COLOR, stroke * 1.4, loop=False)
        for c in range(cols):
            tx = x0 + width * (c / (cols - 1))
            _add_outline(widget.canvas, f"{name} Tick {c}", [(tx, y0), (tx, y1)], _GRID_COLOR, stroke, loop=False)
    else:
        _add_outline(widget.canvas, f"{name} Frame", [(x0, y1), (x1, y1), (x1, y0), (x0, y0)],
                     _BOX_COLOR, stroke * 1.4, loop=True)
        if mode == "grid":
            for c in range(1, cols - 1):
                gx = x0 + width * (c / (cols - 1))
                _add_outline(widget.canvas, f"{name} Col {c}", [(gx, y0), (gx, y1)], _GRID_COLOR, stroke)
            for r in range(1, rows - 1):
                gy = y0 + height * (r / (rows - 1))
                _add_outline(widget.canvas, f"{name} Row {r}", [(x0, gy), (x1, gy)], _GRID_COLOR, stroke)
        else:
            xm, ym = (x0 + x1) * 0.5, (y0 + y1) * 0.5
            _add_outline(widget.canvas, f"{name} Cross H", [(x0, ym), (x1, ym)], _GRID_COLOR, stroke)
            _add_outline(widget.canvas, f"{name} Cross V", [(xm, y0), (xm, y1)], _GRID_COLOR, stroke)

    handle = widget.canvas.add_layer("circle", f"{name} Handle", {
        "color": _HANDLE_COLOR,
        "radius": max(width, height) * 0.09,
    })
    handle.set("origin", handle_ref)
    return widget


def _export_tent_weights(scene, prefix, coord_ref, count):
    """Export 1D piecewise-linear tent basis weights summing to 1 over [0, count - 1]."""
    steps = []
    for k in range(count - 1):
        shifted = coord_ref if k == 0 else subtract("real", coord_ref, float(k))
        steps.append(scene.export(scene.free_name(f"{prefix}_s{k}"), range_clamp("real", shifted, 0.0, 1.0), "real"))

    weights = []
    for k in range(count):
        if k == 0:
            expr = subtract("real", 1.0, steps[0])
        elif k == count - 1:
            expr = steps[-1]
            weights.append(expr)
            continue
        else:
            expr = subtract("real", steps[k - 1], steps[k])
        weights.append(scene.export(scene.free_name(f"{prefix}_w{k}"), expr, "real"))
    return weights


def _iter_animated_holders(element):
    """Yield (parent_element, animated_child) inside `element`, skipping defs and Controllers."""
    for child in list(element):
        if not isinstance(child.tag, str):
            continue
        if child.tag in ("defs", "bones"):
            continue
        if child.tag == "layer" and child.get("desc") == CONTROLLERS_GROUP:
            continue
        if child.tag == "animated":
            yield element, child
        else:
            yield from _iter_animated_holders(child)


def _replace_child(parent, old_child, new_child):
    children = list(parent)
    idx = children.index(old_child)
    new_child.tail = old_child.tail
    parent[idx] = new_child


def _collect_target_elements(scene, layers):
    if layers is None:
        return [layer.element for layer in scene.children if layer.name != CONTROLLERS_GROUP]
    return [layer.element for layer in layers if layer.name != CONTROLLERS_GROUP]


def create_controller(scene, name="Head", mode="grid", cols=3, rows=3, pose_step=1,
                      layers=None, include_bones=True, use_timeloop=False,
                      invert=False, horizontal=True, filter_attributes=True,
                      show_grid_lines=True):
    """Build a controller widget and link animated params, bones and Switch Groups to it.

    mode: "grid" (cols x rows bilinear), "slider" (1D cols poses), "joystick" (5 poses),
          "timeloop" (1D slider driving Time Loop with duration=0, Smart Bones style),
          or "checkbox" (2-state on/off toggle).
    """
    clean_name = (name or "Controller").strip()
    n_poses = _pose_count(mode, cols, rows)
    if mode == "checkbox":
        cols = 2
    if pose_step < 1:
        raise ValueError("pose_step must be at least 1 frame")

    sample_times = [scene.seconds(i * pose_step) for i in range(n_poses)]
    is_1d = mode in ("slider", "timeloop", "checkbox")

    # Compute corner widget geometry without overlapping previous controllers.
    panel = next((layer for layer in scene.children if layer.type == "group" and layer.name == CONTROLLERS_GROUP), None)
    existing_count = len(panel.canvas.children) if panel and panel.canvas else 0
    box = _corner_box(scene, existing_count, is_1d=is_1d)
    x0, y0, width, height = box

    # Initial handle position: left for 1D slider/timeloop, center for 2D joystick / pose grid.
    if is_1d:
        initial_handle = (x0, y0 + height * 0.5)
    else:
        initial_handle = (x0 + width * 0.5, y0 + height * 0.5)

    # Export controller handle and normalized coordinates in strict topological order.
    base_id = scene.free_name(f"ctrl_{clean_name}")
    handle_ref = scene.export(f"{base_id}_handle", initial_handle, "vector")

    raw_x = vector_x(handle_ref)
    raw_y = vector_y(handle_ref)

    weight_refs = []
    joystick_weights = []
    u_ref = v_ref = x_norm_ref = y_norm_ref = time_ref = None

    if is_1d:
        # u in [0, cols - 1]
        axis_ref = raw_x if horizontal else raw_y
        origin_ref = x0 if horizontal else y0
        extent = width if horizontal else height
        norm_axis = subtract("real", axis_ref, origin_ref, scalar=(cols - 1) / max(extent, 1e-6))
        if invert:
            norm_axis = subtract("real", float(cols - 1), norm_axis)
        u_ref = scene.export(scene.free_name(f"{base_id}_u"), range_clamp("real", norm_axis, 0.0, float(cols - 1)), "real")
        if mode in ("slider", "checkbox"):
            weight_refs = _export_tent_weights(scene, f"{base_id}_x", u_ref, cols)
        if mode == "timeloop" or use_timeloop:
            secs_per_step = scene.seconds(pose_step)
            time_ref = scene.export(
                scene.free_name(f"{base_id}_time"),
                from_real("time", scale("real", u_ref, secs_per_step)),
                "time",
            )
    elif mode == "grid":
        norm_x = subtract("real", raw_x, x0, scalar=(cols - 1) / width)
        norm_y = subtract("real", raw_y, y0, scalar=(rows - 1) / height)
        u_ref = scene.export(scene.free_name(f"{base_id}_u"), range_clamp("real", norm_x, 0.0, float(cols - 1)), "real")
        v_ref = scene.export(scene.free_name(f"{base_id}_v"), range_clamp("real", norm_y, 0.0, float(rows - 1)), "real")
        wx_refs = _export_tent_weights(scene, f"{base_id}_x", u_ref, cols)
        wy_refs = _export_tent_weights(scene, f"{base_id}_y", v_ref, rows)
        for r in range(rows):
            for c in range(cols):
                weight_refs.append(scene.export(
                    scene.free_name(f"{base_id}_w_{c}_{r}"),
                    scale("real", wx_refs[c], wy_refs[r]),
                    "real",
                ))
        if use_timeloop:
            secs_per_step = scene.seconds(pose_step)
            time_ref = scene.export(
                scene.free_name(f"{base_id}_time"),
                from_real("time", scale("real", u_ref, secs_per_step)),
                "time",
            )
    elif mode == "joystick":
        xm, ym = x0 + width * 0.5, y0 + height * 0.5
        nx = subtract("real", raw_x, xm, scalar=2.0 / width)
        ny = subtract("real", raw_y, ym, scalar=2.0 / height)
        x_norm_ref = scene.export(scene.free_name(f"{base_id}_x"), range_clamp("real", nx, -1.0, 1.0), "real")
        y_norm_ref = scene.export(scene.free_name(f"{base_id}_y"), range_clamp("real", ny, -1.0, 1.0), "real")
        joystick_weights = [
            scene.export(scene.free_name(f"{base_id}_right"), range_clamp("real", x_norm_ref, 0.0, 1.0), "real"),
            scene.export(scene.free_name(f"{base_id}_left"), range_clamp("real", scale("real", x_norm_ref, -1.0), 0.0, 1.0), "real"),
            scene.export(scene.free_name(f"{base_id}_up"), range_clamp("real", y_norm_ref, 0.0, 1.0), "real"),
            scene.export(scene.free_name(f"{base_id}_down"), range_clamp("real", scale("real", y_norm_ref, -1.0), 0.0, 1.0), "real"),
        ]

    _build_controller_widget(scene, clean_name, mode, cols, rows, handle_ref, box)

    linked_params = 0
    linked_bones = 0
    linked_switches = 0
    linked_timeloops = 0

    def wire_animated(parent, anim_node, is_bone=False):
        nonlocal linked_params, linked_bones, linked_switches, linked_timeloops
        v_type = anim_node.get("type")
        samples = _sample_animated(anim_node, scene.fps, sample_times)
        if not samples:
            return
        if all(_values_equal(v_type, samples[0], item) for item in samples[1:]):
            return

        # Smart-Bone Time Loop (duration=0s, local_time=0s): evaluates animated node at link_time.
        if (mode == "timeloop" or (use_timeloop and time_ref is not None)) and v_type != "string":
            wrapped = time_loop(v_type, anim_node, duration=0.0, link_time=time_ref, local_time=0.0)
            _replace_child(parent, anim_node, wrapped)
            linked_timeloops += 1
            if is_bone:
                linked_bones += 1
            return

        if v_type == "string":
            if is_1d:
                expr = _select_1d_string(u_ref, [str(s) for s in samples])
            elif mode == "grid":
                expr = _select_2d_string(u_ref, v_ref, [str(s) for s in samples], cols, rows)
            else:
                expr = _select_joystick_string(x_norm_ref, y_norm_ref, [str(s) for s in samples])
            _replace_child(parent, anim_node, expr)
            linked_switches += 1
            return

        if v_type not in _BLENDABLE_TYPES:
            return

        if mode == "joystick":
            expr = _build_joystick_blend(v_type, samples, joystick_weights)
        else:
            expr = _build_weighted_sum(v_type, samples, weight_refs)
        _replace_child(parent, anim_node, expr)
        if is_bone:
            linked_bones += 1
        else:
            linked_params += 1

    # 1. Wire animated parameters and Switch Groups inside target layers.
    for root_el in _collect_target_elements(scene, layers):
        for parent, anim_node in list(_iter_animated_holders(root_el)):
            wire_animated(parent, anim_node, is_bone=False)

    # 2. Wire animated bones (<bones><bone>).
    if include_bones:
        for bone in scene.element.findall("bones/bone"):
            for tag in _BONE_NUMERIC_TAGS:
                holder = bone.find(tag)
                if holder is None:
                    continue
                anim_node = holder.find("animated")
                if anim_node is not None:
                    wire_animated(holder, anim_node, is_bone=True)

    return ControllerReport(clean_name, str(handle_ref), linked_params, linked_bones, linked_switches, linked_timeloops)


def _fields(has_selection):
    fields = [
        Text("name", tr("Controller name", "Nome do controle"), "Head"),
        Choice("mode", tr("Controller type", "Tipo de controle"), default="grid", options=MODES),
        Number("cols", tr("Columns (or poses)", "Colunas (ou poses)"), 3, 2, 10),
        Number("rows", tr("Rows (grid only)", "Linhas (só grade)"), 3, 1, 10),
        Number("pose_step", tr("Frames per pose", "Quadros por pose"), 1, 1, 100),
        Check("include_bones", tr("Include animated bones", "Incluir ossos animados"), True),
        Check("use_timeloop", tr("Shape correction (Time Loop 0s)", "Correção de forma (Time Loop 0s)"), False),
    ]
    if has_selection:
        fields.append(Check("selected_only", tr("Selected layers only", "Somente camadas selecionadas"), True))
    return fields


def _read_options(context):
    fields = _fields(bool(context.selected))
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
    return ask(tr("Create Controller", "Criar controle"), fields)


def main(scene, context):
    options = _read_options(context)
    try:
        target = context.selected if options.get("selected_only") else None
        report = create_controller(
            scene,
            name=options["name"],
            mode=options["mode"],
            cols=options["cols"],
            rows=options["rows"],
            pose_step=options["pose_step"],
            layers=target,
            include_bones=options["include_bones"],
            use_timeloop=options["use_timeloop"],
        )
    except ValueError as error:
        raise PluginError(str(error)) from None

    total = report.linked_params + report.linked_bones + report.linked_switches + report.linked_timeloops
    if total == 0:
        raise PluginError(tr(
            "No animated parameters, bones or Switch Groups were found to connect to this controller.",
            "Nenhum parâmetro, osso ou Switch Group animado foi encontrado para ligar a este controle.",
        ))


if __name__ == "__main__":
    run_plugin(main)
