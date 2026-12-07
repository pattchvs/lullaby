"""Live Breakdown Pose plugin using the embedded `lullaby` API (T2.4).

Previews the interpolated pose directly on the open canvas while the percentage
slider moves, and commits the entire edit as a single Ctrl+Z undo step.
The legacy file-based `breakdown.py` remains intact for CLI/batch workflows.
"""
import lullaby

_SUPPORTED_TYPES = ("real", "integer", "angle", "vector", "color", "time", "bool", "string")
_INTERPOLATIONS = ("clamped", "linear", "tcb", "halt", "constant")


def blend_value(v_type, prev_val, next_val, percent):
    """Compute prev + (percent / 100) * (next - prev) with shortest-path angles."""
    p = float(percent) / 100.0
    if v_type in ("real", "time"):
        return prev_val + p * (next_val - prev_val)
    if v_type == "integer":
        return int(round(prev_val + p * (next_val - prev_val)))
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


def _walk_param(param, out, depth=0):
    if depth > 10:
        return
    if param.is_animated and param.type in _SUPPORTED_TYPES:
        out.append(param)
        return
    for child in param.links():
        _walk_param(child, out, depth + 1)


def _walk_layer(layer, out):
    for pname in layer.params:
        try:
            p = layer.param(pname)
        except KeyError:
            continue
        _walk_param(p, out)
    for child in layer.children:
        _walk_layer(child, out)


def collect_target_params(scene):
    """Collect all animated parameters on selected layers (or all layers if none selected)."""
    targets = scene.selected_layers()
    if not targets:
        targets = scene.layers
    params = []
    for layer in targets:
        _walk_layer(layer, params)
    return params


def find_surrounding_waypoints(param, target_frame):
    """Return (prev_wp, next_wp) strictly bracketing target_frame, or (None, None)."""
    prev_wp = None
    next_wp = None
    for wp in param.waypoints():
        if wp.frame < target_frame:
            prev_wp = wp
        elif wp.frame > target_frame:
            next_wp = wp
            break
    if prev_wp is None or next_wp is None:
        return None, None
    return prev_wp, next_wp


def apply_live_breakdown(scene, percent, interpolation="clamped", target_frame=None):
    """Insert/update breakdown waypoints on `scene` inside a single undo_group.

    Returns the number of animated parameters updated.
    """
    frame = scene.frame if target_frame is None else int(target_frame)
    params = collect_target_params(scene)

    planned = []
    for p in params:
        prev_wp, next_wp = find_surrounding_waypoints(p, frame)
        if prev_wp is None or next_wp is None:
            continue
        blended = blend_value(p.type, prev_wp.value, next_wp.value, percent)
        planned.append((p, blended))

    if not planned:
        return 0

    with scene.undo_group(f"Breakdown {percent:.0f}%"):
        for p, blended in planned:
            p.set_waypoint(frame, blended, before=interpolation, after=interpolation)
    scene.redraw()
    return len(planned)


def main():
    scene = lullaby.active_scene()
    if scene is None:
        lullaby.ui.error("Breakdown Pose", "No active scene is open.")
        return

    frame = scene.frame
    params = collect_target_params(scene)
    eligible = [p for p in params if find_surrounding_waypoints(p, frame)[0] is not None]
    if not eligible:
        lullaby.ui.message(
            "Breakdown Pose",
            f"No animated parameters have keyframes both before and after frame {frame}.",
        )
        return

    preview_state = {"applied": False}

    def on_preview_change(values):
        if preview_state["applied"]:
            scene.undo()
            preview_state["applied"] = False
        count = apply_live_breakdown(
            scene,
            values["percent"],
            values["interpolation"],
            target_frame=frame,
        )
        preview_state["applied"] = count > 0

    dlg = lullaby.ui.Dialog("Breakdown Pose")
    dlg.add_slider("percent", "Percent (%)", -50.0, 150.0, 50.0, 1.0)
    dlg.add_choice("interpolation", "Interpolation", _INTERPOLATIONS, "clamped")
    dlg.on_change(on_preview_change)

    result = dlg.run()
    if result is None:
        # User cancelled: undo the live preview so the scene is completely untouched.
        if preview_state["applied"]:
            scene.undo()
            scene.redraw()


if __name__ == "__main__":
    main()
