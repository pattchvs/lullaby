#!/usr/bin/env python3
"""Parent Switch constraint: blend two Bone Links with zero-jump offset compensation."""
from dataclasses import dataclass
import math
import sys
from pathlib import Path

sys.dont_write_bytecode = True  # the installed folder must not change
sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "lib"))

from lullaby_sif import (PluginError, Ref, Waypoint, add, animated, bone_link, composite, range_clamp, read, run_plugin,  # noqa: E402
                         scale, subtract, tr)
from lullaby_sif import nodes, xml  # noqa: E402
from lullaby_sif.dialogs import Choice, Number, Text, ask  # noqa: E402


@dataclass(frozen=True)
class Mat:
    """2D affine matrix matching Synfig's row-vector Matrix3 convention.

    transform(x, y) = (x*m00 + y*m10 + m20, x*m01 + y*m11 + m21)
    mul(a, b) applies b first, then a (matching Synfig's Matrix3::operator*).
    """
    m00: float = 1.0
    m01: float = 0.0
    m10: float = 0.0
    m11: float = 1.0
    m20: float = 0.0
    m21: float = 0.0

    @classmethod
    def translate(cls, tx, ty):
        return cls(1.0, 0.0, 0.0, 1.0, tx, ty)

    @classmethod
    def rotate_deg(cls, degrees):
        rad = math.radians(degrees)
        c, s = math.cos(rad), math.sin(rad)
        return cls(c, s, -s, c, 0.0, 0.0)

    @classmethod
    def scale(cls, sx, sy=1.0):
        return cls(sx, 0.0, 0.0, sy, 0.0, 0.0)

    def transform_point(self, point):
        x, y = point
        return (x * self.m00 + y * self.m10 + self.m20, x * self.m01 + y * self.m11 + self.m21)

    def angle_deg(self):
        return math.degrees(math.atan2(self.m01, self.m00))

    def invert(self):
        det = self.m00 * self.m11 - self.m01 * self.m10
        if abs(det) < 1e-12:
            raise ValueError("Bone transformation matrix is singular (zero scale) and cannot be inverted")
        inv_det = 1.0 / det
        n00 = self.m11 * inv_det
        n01 = -self.m01 * inv_det
        n10 = -self.m10 * inv_det
        n11 = self.m00 * inv_det
        n20 = -(self.m20 * n00 + self.m21 * n10)
        n21 = -(self.m20 * n01 + self.m21 * n11)
        return Mat(n00, n01, n10, n11, n20, n21)


def mat_mul(a, b):
    """Apply b first, then a: (v * b) * a."""
    return Mat(
        b.m00 * a.m00 + b.m01 * a.m10,
        b.m00 * a.m01 + b.m01 * a.m11,
        b.m10 * a.m00 + b.m11 * a.m10,
        b.m10 * a.m01 + b.m11 * a.m11,
        b.m20 * a.m00 + b.m21 * a.m10 + a.m20,
        b.m20 * a.m01 + b.m21 * a.m11 + a.m21,
    )


@dataclass(frozen=True)
class ParentSwitchReport:
    """Summary returned by setup_parent_switch()."""
    layer_name: str
    weight_ref: str
    base_a: tuple
    base_b: tuple
    world_at_switch: tuple


def _eval_value_node(scene, node, time, default):
    """Evaluate a constant, Ref, or <animated> node at `time` seconds."""
    if node is None:
        return default
    if node.tag == "animated":
        v_type = node.get("type")
        wps = [nodes.read_waypoint(item, scene.fps) for item in node.findall("waypoint")]
        if not wps:
            return default
        wps.sort(key=lambda item: item.time)
        if time <= wps[0].time + 1e-6:
            return wps[0].value
        if time >= wps[-1].time - 1e-6:
            return wps[-1].value
        for left, right in zip(wps, wps[1:]):
            if left.time - 1e-6 <= time <= right.time + 1e-6:
                if abs(time - left.time) <= 1e-6 or left.after == "constant":
                    return left.value
                if abs(time - right.time) <= 1e-6:
                    return right.value
                alpha = (time - left.time) / (right.time - left.time)
                if v_type == "vector":
                    return (
                        left.value[0] + (right.value[0] - left.value[0]) * alpha,
                        left.value[1] + (right.value[1] - left.value[1]) * alpha,
                    )
                if v_type in ("real", "angle"):
                    return left.value + (right.value - left.value) * alpha
                return left.value
        return wps[-1].value
    if nodes.is_constant(node):
        return read(node, scene.fps)
    return default


def _eval_holder(scene, bone_el, tag, time, default):
    holder = bone_el.find(tag)
    if holder is None:
        return default
    use = holder.get("use")
    if use:
        exported = scene.library().get(str(Ref.from_path(use)))
        return _eval_value_node(scene, exported.node, time, default) if exported else default
    children = xml.elements(holder)
    return _eval_value_node(scene, children[0], time, default) if children else default


def _bones_by_guid(scene):
    return {el.get("guid"): el for el in scene.element.findall("bones/bone") if el.get("guid")}


def _bone_animated_matrix(scene, bones, guid, time, child_origin=None):
    """Replicate synfig::ValueNode_Bone::get_animated_matrix(t, child_origin)."""
    bone_el = bones.get(guid)
    if bone_el is None:
        # Root bone: translate by child_origin.
        return Mat.translate(*child_origin) if child_origin is not None else Mat()

    origin = _eval_holder(scene, bone_el, "origin", time, (0.0, 0.0))
    angle = _eval_holder(scene, bone_el, "angle", time, 0.0)
    scalex = _eval_holder(scene, bone_el, "scalex", time, 1.0)
    scalelx = _eval_holder(scene, bone_el, "scalelx", time, 1.0)

    parent_holder = bone_el.find("parent")
    parent_el = xml.elements(parent_holder)[0] if parent_holder is not None and xml.elements(parent_holder) else None
    parent_guid = parent_el.get("guid") if parent_el is not None else None

    mat = _bone_animated_matrix(scene, bones, parent_guid, time, child_origin=origin)
    mat = mat_mul(mat, Mat.rotate_deg(angle))
    mat = mat_mul(mat, Mat.scale(scalex, 1.0))
    if child_origin is not None:
        mat = mat_mul(mat, Mat.translate(child_origin[0] * scalelx, child_origin[1]))
    return mat


def bone_link_matrix(scene, bone_guid, time):
    """World matrix of ValueNode_BoneLink for `bone_guid` at `time` seconds."""
    bones = _bones_by_guid(scene)
    bone_el = bones.get(bone_guid)
    if bone_el is None:
        raise KeyError(f"No bone with guid {bone_guid!r}")
    scalelx = _eval_holder(scene, bone_el, "scalelx", time, 1.0)
    animated_mat = _bone_animated_matrix(scene, bones, bone_guid, time, child_origin=None)
    return mat_mul(animated_mat, Mat.scale(scalelx, 1.0))


def _read_layer_pose(scene, layer, time):
    """Return (pos, angle_deg, scale_vec, existing_bone_guid) of `layer` at `time`."""
    if layer.type == "group":
        param = layer.params.get("transformation")
        if param is None or param.ref is not None:
            return (0.0, 0.0), 0.0, (1.0, 1.0), None
        node = param.node
        if node.tag == "composite":
            offset_holder = node.find("offset")
            angle_holder = node.find("angle")
            scale_holder = node.find("scale")
            pos_node = xml.elements(offset_holder)[0] if offset_holder is not None and xml.elements(offset_holder) else None
            ang_node = xml.elements(angle_holder)[0] if angle_holder is not None and xml.elements(angle_holder) else None
            scl_node = xml.elements(scale_holder)[0] if scale_holder is not None and xml.elements(scale_holder) else None
            if pos_node is not None and pos_node.tag == "bone_link":
                guid = pos_node.find("bone/bone_valuenode").get("guid")
                base_node = xml.elements(pos_node.find("base_value"))[0]
                base_pos = _eval_value_node(scene, base_node, time, (0.0, 0.0))
                base_ang = 0.0
                if ang_node is not None and ang_node.tag == "bone_link":
                    base_ang = _eval_value_node(scene, xml.elements(ang_node.find("base_value"))[0], time, 0.0)
                return base_pos, base_ang, _eval_value_node(scene, scl_node, time, (1.0, 1.0)), guid
            return (
                _eval_value_node(scene, pos_node, time, (0.0, 0.0)),
                _eval_value_node(scene, ang_node, time, 0.0),
                _eval_value_node(scene, scl_node, time, (1.0, 1.0)),
                None,
            )
        if node.tag == "transformation":
            pos = _eval_value_node(scene, xml.elements(node.find("offset"))[0], time, (0.0, 0.0)) if node.find("offset") is not None else (0.0, 0.0)
            ang = _eval_value_node(scene, xml.elements(node.find("angle"))[0], time, 0.0) if node.find("angle") is not None else 0.0
            scl = _eval_value_node(scene, xml.elements(node.find("scale"))[0], time, (1.0, 1.0)) if node.find("scale") is not None else (1.0, 1.0)
            return pos, ang, scl, None
        return (0.0, 0.0), 0.0, (1.0, 1.0), None

    origin = layer.params.get("origin")
    if origin is None or origin.ref is not None:
        return (0.0, 0.0), 0.0, (1.0, 1.0), None
    node = origin.node
    if node.tag == "bone_link":
        guid = node.find("bone/bone_valuenode").get("guid")
        base_pos = _eval_value_node(scene, xml.elements(node.find("base_value"))[0], time, (0.0, 0.0))
        return base_pos, 0.0, (1.0, 1.0), guid
    return _eval_value_node(scene, node, time, (0.0, 0.0)), 0.0, (1.0, 1.0), None


def setup_parent_switch(scene, layer, bone_a_name, bone_b_name, switch_frame,
                        attach_frame=0, blend_frames=0):
    """Bind `layer` to a blended pair of Bone Links with zero-jump compensation at `switch_frame`."""
    if bone_a_name == bone_b_name:
        raise ValueError("Parent A and Parent B must be two different bones")
    if switch_frame < 0 or attach_frame < 0 or blend_frames < 0:
        raise ValueError("Frame numbers must be 0 or greater")

    bone_a = scene.bone(bone_a_name)
    bone_b = scene.bone(bone_b_name)
    t_attach = scene.seconds(attach_frame)
    t_switch = scene.seconds(switch_frame)

    mat_a_attach = bone_link_matrix(scene, bone_a.guid, t_attach)
    mat_a_switch = bone_link_matrix(scene, bone_a.guid, t_switch)
    mat_b_switch = bone_link_matrix(scene, bone_b.guid, t_switch)

    pos_in, ang_in, scl_in, existing_guid = _read_layer_pose(scene, layer, t_attach)
    if existing_guid == bone_a.guid:
        base_a = pos_in
        angle_a = ang_in
    else:
        base_a = mat_a_attach.invert().transform_point(pos_in)
        angle_a = ang_in - mat_a_attach.angle_deg()

    # Exact world pose at switch_frame, then compensate into bone_b's local space.
    world_pos_switch = mat_a_switch.transform_point(base_a)
    base_b = mat_b_switch.invert().transform_point(world_pos_switch)

    world_angle_switch = mat_a_switch.angle_deg() + angle_a
    angle_b = world_angle_switch - mat_b_switch.angle_deg()

    # Export animatable 0 -> 1 weight plus clamped w and (1 - w).
    if blend_frames == 0:
        if switch_frame == 0:
            weight_value = 1.0
        else:
            weight_value = animated("real", [
                Waypoint(0.0, 0.0, "constant", "constant"),
                Waypoint(t_switch, 1.0, "constant", "constant"),
            ])
    else:
        t_end = scene.seconds(switch_frame + blend_frames)
        weight_value = animated("real", [
            Waypoint(t_switch, 0.0, "linear", "linear"),
            Waypoint(t_end, 1.0, "linear", "linear"),
        ])

    prefix = scene.free_name(f"ps_{layer.name or 'object'}")
    weight_ref = scene.export(f"{prefix}_weight", weight_value, "real")
    w_clamped = scene.export(scene.free_name(f"{prefix}_w"), range_clamp("real", weight_ref, 0.0, 1.0), "real")
    w_inv = scene.export(scene.free_name(f"{prefix}_inv"), subtract("real", 1.0, w_clamped), "real")

    link_pos_a = bone_link("vector", bone_a, base_a)
    link_pos_b = bone_link("vector", bone_b, base_b)
    blended_pos = add("vector", scale("vector", link_pos_a, w_inv), scale("vector", link_pos_b, w_clamped))

    if layer.type == "group":
        link_ang_a = bone_link("angle", bone_a, angle_a)
        link_ang_b = bone_link("angle", bone_b, angle_b)
        blended_ang = add("angle", scale("angle", link_ang_a, w_inv), scale("angle", link_ang_b, w_clamped))
        layer.set("transformation", composite(
            "transformation",
            offset=blended_pos,
            angle=blended_ang,
            skew_angle=0.0,
            scale=scl_in,
        ))
    else:
        layer.set("origin", blended_pos)

    return ParentSwitchReport(layer.name, str(weight_ref), base_a, base_b, world_pos_switch)


def _fields(bone_names, default_frame):
    return [
        Choice("bone_a", tr("First parent (bone A)", "Primeiro pai (osso A)"), default=bone_names[0], options=bone_names),
        Choice("bone_b", tr("Second parent (bone B)", "Segundo pai (osso B)"), default=bone_names[1], options=bone_names),
        Number("switch_frame", tr("Switch frame", "Quadro da troca"), int(default_frame), 0),
        Number("attach_frame", tr("Initial attach frame", "Quadro inicial no pai A"), 0, 0),
        Number("blend_frames", tr("Blend frames (0 = instant)", "Quadros de mistura (0 = instantâneo)"), 0, 0, 240),
        Text("layer_name", tr("Layer name (optional)", "Nome da camada (opcional)"), ""),
    ]


def _read_options(scene, context, bone_names):
    default_frame = max(0, scene.frame(context.current_time))
    fields = _fields(bone_names, default_frame)
    if context.dialog:
        answers = {}
        try:
            for item in fields:
                raw = context.dialog.get(item.key)
                answers[item.key] = item.default if raw is None else item.parse(str(raw))
        except ValueError as error:
            raise PluginError(str(error)) from None
        return answers
    return ask(tr("Parent Switch (Constraint)", "Troca de pai (Constraint)"), fields)


def main(scene, context):
    bones = scene.bones()
    bone_names = tuple(bone.name for bone in bones if bone.name)
    if len(bone_names) < 2:
        raise PluginError(tr(
            "This scene needs at least two named bones for a Parent Switch.",
            "Esta cena precisa de pelo menos dois ossos nomeados para a troca de pai.",
        ))

    options = _read_options(scene, context, bone_names)
    if options["layer_name"].strip():
        matches = scene.layers(options["layer_name"].strip())
        if not matches:
            raise PluginError(tr(
                f"No layer named {options['layer_name'].strip()!r}.",
                f"Nenhuma camada chamada {options['layer_name'].strip()!r}.",
            ))
        targets = [matches[0]]
    elif context.selected:
        targets = context.selected
    else:
        raise PluginError(tr(
            "Select the object layer (or group) to switch parents.",
            "Selecione a camada (ou grupo) do objeto para trocar o pai.",
        ))

    try:
        for layer in targets:
            setup_parent_switch(
                scene,
                layer,
                options["bone_a"],
                options["bone_b"],
                switch_frame=options["switch_frame"],
                attach_frame=options["attach_frame"],
                blend_frames=options["blend_frames"],
            )
    except (KeyError, ValueError) as error:
        raise PluginError(str(error)) from None


if __name__ == "__main__":
    run_plugin(main)
