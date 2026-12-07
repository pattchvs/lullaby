# Lullaby plugins

Each plugin is a folder with a `plugin.xml`, a Python script and a test. They all
use `lib/lullaby_sif`, which reads and changes scenes.

Python 3.9 or newer is enough. The library uses lxml when it is installed and the
XML parser that comes with Python when it is not. Dialogs need tkinter
(`python3-tk` on Ubuntu, `python-tk` on Homebrew).

## Start a plugin

    cd plugins/lib
    python3 -m lullaby_sif.new_plugin camera-rig "Camera Rig" "Rig de câmera"

This creates `plugins/camera-rig` with a working example. The build installs every
folder in here. To try one without building, copy it **and** `lib` to the `plugins`
folder inside your Lullaby settings folder, then restart Lullaby.

Run the tests with `python3 -m pytest plugins`. Set `LULLABY_RENDER` to the path of
`lullaby-render` to also check the results with the real engine.

## A plugin

```python
def main(scene, context):
    for layer in context.selected:
        layer.param("origin").set_waypoint(context.current_time, (0, 0))

run_plugin(main)
```

- `run_plugin(main)`: menu plugin. The scene is saved when `main` returns.
- `run_importer(main)`: `main(path, context)` returns a `Scene`.
- `run_exporter(main)`: `main(scene, path, context)` writes the file.
- `raise PluginError(tr("Select a layer.", "Selecione uma camada."))` shows a message
  and leaves the scene alone.

`context.selected` and `context.current_time` need `selected_layers="optional"` and
`current_time="optional"` in the `<exec>` of `plugin.xml`.

## Scenes

```python
scene = Scene.open("shot.sifz")         # .sif, .sifz or .sfg
scene = Scene.new(1920, 1080, fps=24, frames=120)
scene.save()                            # or scene.save("other.sif")

scene.fps, scene.width, scene.height, scene.view_box
scene.begin, scene.end                  # first and last frame, in seconds
scene.frame_count, scene.duration
scene.seconds(12), scene.frame(0.5)     # frame <-> seconds
```

Times are always in seconds, angles in degrees, and colors are (r, g, b, a) from 0
to 1 in linear light, as in the file. Lists of layers go from the bottom to the top.

## Layers

```python
scene.children                          # direct layers
scene.layers(type="circle")             # every match, also inside groups
scene.layers("Hand")
scene.find("Body/Arm/Hand")             # one layer by path
layer.name, layer.type, layer.active, layer.canvas

scene.add_layer("circle", "Moon", {"radius": 1.5, "color": (1.0, 1.0, 1.0, 1.0)})
scene.add_group("Body", [arm, leg])     # moves the layers into it
scene.add_switch("Mouth", "closed", [closed, open])
scene.add_sound("Voice", "audio/line1.wav", delay=0.5)
scene.add_image("Background", "images/sky.png")
```

Groups have the same functions through `group.canvas`.

## Values and animation

```python
layer.param("radius").get()
layer.param("radius").set(2)            # keeps the type of the parameter
layer.set("amount", 0.5)                # creates it when missing; write 1.0 for a real
layer.param("radius").waypoints()
layer.param("radius").set_waypoint(scene.seconds(12), 2, "linear")
layer.param("radius").set_waypoints([Waypoint(0, 1), Waypoint(1, 2, "linear", "constant")])
```

Interpolations: auto (TCB), clamped, linear, constant, halt (ease) and manual.
A parameter at its default may be missing from the file; `param()` then raises `KeyError`.

## Library

```python
skin = scene.export("Skin", (0.8, 0.5, 0.4, 1.0))
layer.set("color", skin)                # link
layer.param("color").ref                # Ref("Skin"), or None
layer.param("color").export("Hair")     # move the current value to the Library
scene.exported("Skin").set((0, 0, 1, 1))  # changes every linked layer
scene.free_name("Dark skin")            # "Dark_skin"; names cannot have spaces
```

`set_waypoint` on a linked parameter animates the exported value. `set` breaks the link.

## Palettes

```python
from lullaby_sif import link_palette, load_palette, swap_palette

day = load_palette("hero_day.gpl")      # .gpl (GIMP) or .spal (Lullaby / Synfig)
link_palette(scene, day, tolerance=0.02, prefix="Hero")
swap_palette(scene, load_palette("hero_night.gpl"), prefix="Hero")
```

## Xsheet (CSV)

```python
from lullaby_sif import export_xsheet_file, import_xsheet_file

export_xsheet_file(scene, "shot.csv")
import_xsheet_file(scene, "shot.csv")   # empty cells hold the previous drawing
```

## Converters

Each input takes a plain value, another converter, an animation or a `Ref`.

```python
linear("angle", slope=90, offset=0)     # 90 degrees per second
scale("vector", Ref("Hand"), 0.5)
composite("vector", x=Ref("Slider"), y=0)
composite("transformation", angle=45)   # for the "transformation" of a group
switch("color", off=Ref("Day"), on=Ref("Night"), switch=Ref("IsNight"))
time_loop("angle", swing, duration=1)
random("vector", (0, 0), radius=0.05, seed=7)
bone_link("vector", scene.bone("Arm"), (0, 0))
animated("angle", [Waypoint(0, 0), Waypoint(1, 90)])
```

## Questions to the user

```python
from lullaby_sif.dialogs import Check, Choice, File, Number, Text, ask

answers = ask("Breakdown", [
    Number("percent", "Percent", 50, 0, 100),
    Choice("mode", "Mode", options=("Pose", "Layer")),
    File("palette", "Palette", types=[("GIMP", "*.gpl")]),
])
answers["percent"]
```

Closing the window cancels the plugin. The studio can also show a GtkBuilder file
named like the script (`camera_rig.ui`, with a widget called `dialog_contents`)
before running it; the answers arrive as text in `context.dialog`.
