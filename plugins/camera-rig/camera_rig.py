#!/usr/bin/env python3
"""Build or update a multiplane camera rig from plane_<name>_z<depth> groups."""
from dataclasses import dataclass
import re
import sys
from pathlib import Path

sys.dont_write_bytecode = True  # the installed folder must not change
sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "lib"))

from lullaby_sif import (PluginError, Ref, composite, constant, reciprocal, run_plugin, scale, tr)  # noqa: E402
from lullaby_sif import xml  # noqa: E402
from lullaby_sif.dialogs import Number, ask  # noqa: E402

CAMERA_GUIDE_NAME = "Camera"
CAMERA_WORLD_NAME = "Camera Scene"
CAMERA_FRAME_NAME = "Camera Frame"
CAM_POS = "cam_pos"
CAM_ANGLE = "cam_angle"
CAM_ZOOM = "cam_zoom"

_PLANE_RE = re.compile(r"^(?:plane|plano)_(.+)_z(-?\d+(?:\.\d+)?)$", re.IGNORECASE)
_GUIDE_COLOR = (0.898039, 0.588235, 0.768627, 1.0)  # Lullaby pink (#E596C4)


@dataclass(frozen=True)
class PlaneInfo:
    """One multiplane group and its computed parallax factor."""
    name: str
    depth: float
    factor: float


@dataclass(frozen=True)
class CameraRigReport:
    """Summary returned by setup_camera_rig()."""
    planes: tuple
    created_camera: bool


def parse_plane_depth(name):
    """Return depth z for `plane_<name>_z<depth>` (or `plano_<name>_z<depth>`), else None."""
    match = _PLANE_RE.match((name or "").strip())
    return float(match.group(2)) if match else None


def parallax_factor(depth, focal_length=10.0, camera_z=0.0):
    """Return f / (z - z_camera). Raises ValueError when z <= z_camera or f <= 0."""
    if focal_length <= 0:
        raise ValueError("Focal length must be greater than 0")
    distance = depth - camera_z
    if distance <= 0:
        raise ValueError(f"Plane depth z={depth:g} must be greater than camera Z ({camera_z:g})")
    return focal_length / distance


def _ensure_export(scene, name, default_value, value_type):
    library = scene.library()
    existing = library.get(name)
    if existing is not None:
        if existing.type != value_type:
            raise ValueError(f"Library already has a {existing.type!r} named {name!r}; expected {value_type!r}")
        return Ref(name)
    return scene.export(name, default_value, value_type)


def _rect_bline(left, top, right, bottom):
    bline = xml.Element("bline", {"type": "bline_point", "loop": "true"})
    for x, y in ((left, top), (right, top), (right, bottom), (left, bottom)):
        entry = xml.SubElement(bline, "entry")
        bp = xml.SubElement(entry, "bline_point")
        xml.SubElement(bp, "vertex").append(constant((x, y), "vector"))
        xml.SubElement(bp, "t1").append(constant((0.0, 0.0), "vector"))
        xml.SubElement(bp, "width").append(constant(1.0, "real"))
        xml.SubElement(bp, "origin").append(constant(0.5, "real"))
    return bline


def _build_camera_guide(scene, pos_ref, angle_ref, zoom_ref):
    guide = next((layer for layer in scene.children if layer.type == "group" and layer.name == CAMERA_GUIDE_NAME), None)
    created = guide is None
    if guide is None:
        guide = scene.add_group(CAMERA_GUIDE_NAME)
    guide.exclude_from_rendering = True

    inv_zoom = reciprocal(zoom_ref)
    guide.set("transformation", composite(
        "transformation",
        offset=pos_ref,
        angle=angle_ref,
        skew_angle=0.0,
        scale=composite("vector", x=inv_zoom, y=reciprocal(zoom_ref)),
    ))

    left, top, right, bottom = scene.view_box
    width = abs(top - bottom) * 0.012
    frame = next((layer for layer in guide.canvas.children if layer.name == CAMERA_FRAME_NAME), None)
    if frame is None:
        frame = guide.canvas.add_layer("outline", CAMERA_FRAME_NAME, version="0.2")
    frame.set("color", _GUIDE_COLOR, "color")
    frame.set("width", width, "real")
    param = frame.element.find("param[@name='bline']")
    if param is None:
        param = xml.SubElement(frame.element, "param", {"name": "bline"})
    for child in list(param):
        param.remove(child)
    param.append(_rect_bline(left, top, right, bottom))
    return guide, created


def _ensure_camera_world(scene, guide, pos_ref, angle_ref, zoom_ref):
    world = next((layer for layer in scene.children if layer.type == "group" and layer.name == CAMERA_WORLD_NAME), None)
    to_wrap = [layer for layer in scene.children if layer != guide and layer != world]
    if world is None:
        world = scene.add_group(CAMERA_WORLD_NAME, to_wrap, index=0)
    else:
        for layer in to_wrap:
            scene.element.remove(layer.element)
            world.canvas.element.append(layer.element)

    # Layer_PasteCanvas computes R(angle) * S(scale) * (P - origin) + offset.
    # Setting origin=cam_pos, angle=-cam_angle, scale=cam_zoom yields the exact
    # inverse of the camera transform: z * R(-theta) * (P - C).
    world.set("origin", pos_ref)
    world.set("transformation", composite(
        "transformation",
        offset=(0.0, 0.0),
        angle=scale("angle", angle_ref, -1.0),
        skew_angle=0.0,
        scale=composite("vector", x=zoom_ref, y=zoom_ref),
    ))
    return world


def _preserve_transform_parts(layer):
    """Keep existing angle, skew_angle and scale of a plane group when updating offset."""
    parts = {"angle": 0.0, "skew_angle": 0.0, "scale": (1.0, 1.0)}
    existing = layer.params.get("transformation")
    if existing is None or existing.ref is not None:
        return parts
    node = existing.node
    for key in ("angle", "skew_angle", "scale"):
        if node.tag == "composite":
            ref_attr = node.get(key)
            if ref_attr:
                parts[key] = Ref.from_path(ref_attr)
            else:
                wrapper = node.find(key)
                children = xml.elements(wrapper) if wrapper is not None else []
                if children:
                    parts[key] = children[0]
        elif node.tag == "transformation":
            wrapper = node.find(key)
            children = xml.elements(wrapper) if wrapper is not None else []
            if children:
                parts[key] = children[0]
    return parts


def setup_camera_rig(scene, focal_length=10.0, camera_z=0.0):
    """Create or update the multiplane camera rig on `scene` without duplicating layers."""
    if focal_length <= 0:
        raise ValueError("Focal length must be greater than 0")

    # Validate plane depths and Library names before mutating the scene.
    all_groups = [layer for layer in scene.layers(type="group")
                  if layer.name not in (CAMERA_GUIDE_NAME, CAMERA_WORLD_NAME)]
    planes = []
    for layer in all_groups:
        depth = parse_plane_depth(layer.name)
        if depth is not None:
            factor = parallax_factor(depth, focal_length=focal_length, camera_z=camera_z)
            planes.append((layer, depth, factor))

    library = scene.library()
    for name, expected_type in ((CAM_POS, "vector"), (CAM_ANGLE, "angle"), (CAM_ZOOM, "real")):
        if name in library and library[name].type != expected_type:
            raise ValueError(f"Library already has a {library[name].type!r} named {name!r}; expected {expected_type!r}")

    pos_ref = _ensure_export(scene, CAM_POS, (0.0, 0.0), "vector")
    angle_ref = _ensure_export(scene, CAM_ANGLE, 0.0, "angle")
    zoom_ref = _ensure_export(scene, CAM_ZOOM, 1.0, "real")

    guide, created = _build_camera_guide(scene, pos_ref, angle_ref, zoom_ref)
    _ensure_camera_world(scene, guide, pos_ref, angle_ref, zoom_ref)

    report_planes = []
    for layer, depth, factor in planes:
        parts = _preserve_transform_parts(layer)
        # Camera Scene subtracts cam_pos (-C); adding (1 - factor) * C yields net -factor * C.
        layer.set("transformation", composite(
            "transformation",
            offset=scale("vector", pos_ref, 1.0 - factor),
            angle=parts["angle"],
            skew_angle=parts["skew_angle"],
            scale=parts["scale"],
        ))
        report_planes.append(PlaneInfo(layer.name, depth, factor))

    return CameraRigReport(tuple(report_planes), created)


def _fields():
    return [
        Number("focal_length", tr("Focal length (f)", "Distância focal (f)"), 10.0, 0.01),
        Number("camera_z", tr("Camera depth (z)", "Profundidade da câmera (z)"), 0.0),
    ]


def _read_options(context):
    fields = _fields()
    if context.dialog:
        answers = {}
        try:
            for item in fields:
                raw = context.dialog.get(item.key)
                answers[item.key] = item.default if raw is None else item.parse(str(raw))
        except ValueError as error:
            raise PluginError(str(error)) from None
        return answers
    return ask(tr("Camera Rig (Multiplane)", "Rig de câmera (multiplano)"), fields)


def main(scene, context):
    options = _read_options(context)
    try:
        setup_camera_rig(scene, focal_length=options["focal_length"], camera_z=options["camera_z"])
    except ValueError as error:
        raise PluginError(str(error)) from None


if __name__ == "__main__":
    run_plugin(main)
