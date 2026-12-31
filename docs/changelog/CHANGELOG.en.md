# What's New in Lullaby

<!-- Shown in Help > What's New. One section per version, the newest first, with the version of LULLABY_VERSION in CMakeLists.txt. CHANGELOG.pt_BR.md has the same entries in the same order. Write for people who animate: menu names, not code. -->

## 0.10.0 · Pérola

The whole interface was redesigned to keep the drawing at the centre.

### Highlights
- {wave animation} **Time became a wave**: You see the motion without opening the curves.
- {xsheet xsheet} **A real Xsheet**: The exposure sheet sits beside the drawing.
- {nodes rig} **Nodes on a big screen**: Rigging got a workspace of its own.

### New
- {wave animation} **Wave timeline**: Each layer shows the curve of its motion. A full moon is a keyframe, a half moon a breakdown.
- {xsheet xsheet} **Xsheet beside the drawing**: One column per layer, with speech, mouths and exposure on the same sheet.
- {bones rig} **Rig workspace**: Pegs, deformers and compositing on a big screen, with the bones on the camera.
- {focus drawing} **Drawing in focus**: The Tab key hides the interface and leaves only the canvas, the brush and the colours.
- {moon calm} **Calm theme**: Little contrast and little colour, for long sessions.
- {layers compositing} **Compositing screen**: Effects, camera, depth and the before and after side by side.
- {mic sound} **Sound and lip sync screen**: Mouths, speech and tracks on one screen, with cut, trim, fade and record.

### Improved
- {options animation} **Options of the active tool only**: The panel full of controls became a short row beside the tools.
- {export export} **Export in one panel**: Format, size, range, destination and progress in the same place.
- {panels animation} **Panels with names**: Colour, Library, Sound and Camera have an icon and a label.
- {menu} **Reorganized menus**: Layer and Animation now gather what belongs together.
- {info} **Warnings that don't block**: The warning shows in the panel it is about, and you keep working.

### Fixed
- {sun light} **Complete light theme**: The timeline turned light and the icons got their contrast back.
- {screen} **Buttons that went missing**: No command disappears any more on 1366 × 768 screens.
- {text} **Everything in Portuguese**: English labels left the menus. Only the industry terms stayed.

## 0.9.0 · Export, vectorize, symbols and fixes

### Export
- **File > Export Video or Images**: MP4, MOV (ProRes), WebM, GIF, PNG, TGA, TIFF and PSD sequences, and sprite sheets. It opens the render dialog with the format set.
- Movies with sound get the right audio for each format, and exporting with sound no longer hangs.

### Import
- **File > Vectorize Image...**: turns a drawing into real vector shapes, holes included (a ring keeps its hole), grouped and undoable.
- Video import also takes .m4v, .webm and .mkv.

### Symbols
- **Library > Make Symbol from Selection**: the drawing is stored once in the file and every copy shows it. **Edit Symbol** opens the symbol in its own tab; the change shows in every copy.
- Symbols stay symbols after the file is reopened. **Remove Unused Symbols** deletes from the file what no layer uses. Everything can be undone.

### View
- **Rotate View** turns the whole stage: drawing, handles, grid and guides. Drawing and dragging follow the rotated view.
- When the camera toolbar is too narrow, the buttons that do not fit (Camera, Particles, Sound, Library...) appear in the ⌄ menu at its end.

### Particles
- The Rain, Snow, Swarm and Confetti presets bring their own direction, rotation, colour and size. The popover adjusts the selected particles layer, and every change can be undone.

### Portuguese
- Layer and parameter names and warnings now show translated; the core's text used to stay in English.
- Reviewed terms: onion skin, keyframe, Clamped, Scrub, Safe Area.

### Fixes
- Leaving the Transform tool (T key) no longer closes the program.
- The old-file warning shows once and translated.
- Workspace only shows what works: auto-save (the same as in Preferences), Check Files (looks through the whole scene) and shortcuts.

## 0.8.2 · Timeline, keyframes and curves

### Frames
- **Insert and remove frames** in every layer at once (Canvas > Insert Frames... and Remove Frames...): before or after the current frame, at the start or at the end. Keyframes, drawings, markers, notes and sounds move together.
- **Remove Frames in Playback Range** (Canvas menu): takes out of the scene what is inside the playback range.
- Both commands are also in the menu of the Timeline.
- A **red line** on the time ruler shows where the scene ends.

### Scene markers
- Keyframes of the scene are now **markers with color, length and note**. The ruler shows the color, a band with the length, and the note under the mouse pointer.
- The Keyframes panel lists the markers with their color and note.

### Keyframes
- New **Animation menu**. Its commands work on all animated values of the selected layers, in the playback range when it is on, or else in the whole scene.
- Commands **say what they did**, or what is missing, in a message over the stage. This goes for the Animation menu, the Xsheet, the Node View, the drawings and the Cutter.
- **Add Keyframe (F6)**: keys every animated value of the selection.
- **Previous and next keyframe of the selection**: keys ; and '.
- **Stop Motion Keyframes** and **Motion Keyframes**: hold the pose until the next key, or go back to movement.
- **Steps On**: twos, threes, fours, or any number of frames, with first and last frame.
- **Reset**, **Reset All** and **Reset All Except Z** put the pose back. **Clear All Values** removes the animation.
- **Flip Horizontal** and **Flip Vertical**.
- **Animate the Onion Skin Range**: an edit also moves the keyframes that the onion skin covers.
- With the animation mode off, an edit of an animated value asks whether to **offset the whole animation**.
- Preferences > Editing: keep the old value in a keyframe at the first frame, constant keyframes for Z Depth, and the default tension, continuity and bias.

### Ease
- **Fast, Medium, Slow or no ease** with one click, for many values at once.
- Ease in and ease out are **independent**: use the Ease In and Ease Out menus, or **Set Ease...** for the exact strength.

### Retime
- **Animation > Retime...**: choose which frames to play and in how many frames of the scene. One curve changes the rhythm of whole layers, and no keyframe inside of them moves.
- New **Retime** node in the Node View: changes the rhythm of everything that comes into it (drawings, Pegs and effects). The other branches keep their time.
- New **Retime-Transformation** node: changes only the rhythm of the movement of a Peg or a deformer.
- Retime... on a drawing or a Peg of a node graph creates the node, already connected, and opens its curve.

### Motion path
- **Show Motion Path (Shift+F11)**: the path of the layer on the stage, with a dot per frame and a square per keyframe. Drag a keyframe, or click it to go to its frame.
- Right-click a keyframe of the path for **Linear Motion**, **Corner** or **Smooth**.
- **Control points**: right-click the path > Add Control Point. They shape the path and are not tied to a frame.

### Graphs panel
- **Ease handles** on the selected points, and fields with the ease in and ease out in frames.
- **Straight**, **Corner** and **Smooth** buttons.
- **View** button: filters for motion, rotation, scale and skew, velocity curve, grid, current frame and Constant Z.
- Choose what the panel shows: load the selection by itself, or load, add and remove values.
- **Show in Graphs** in the menu of any value.
- Keyboard: Alt+Left/Right picks the keyframe, Alt+Shift+Left/Right picks the handle, and the arrows change it.

### Coordinates panel
- New panel (Window > Coordinates) with the keyframe of the current frame: value, time, interpolation, tension, continuity, bias and ease. It goes to the previous or next keyframe, and adds or removes one.
- **Auto-apply**: changes the scene at each edit, or waits for the Apply button.

### Value types and functions
- **Animation > Value Types**: position with X and Y together or separate; scale locked, together or separate. Your keyframes stay.
- Menu of a value > **Function**: create a path, a Bezier or an ease function, and use the same one in many values.
- The Library panel lists the functions, with a filter by type.
- **Expressions**: Function > New Expression... calculates a value with a formula, such as `base + sin(currentFrame * 10)`. Formulas read other values at any frame, and the window shows the result, or the mistake, while you type.

### Timeline
- **Show** button: show or hide groups, effects, sounds and unconnected nodes.
- **Sound waves** in the rows of the sounds.
- **Center on Selection (O)**: finds the selected layer, even inside closed groups.

### About Lullaby
- This window: it opens once for each new version, and it is always in Help > What's New.

### Good to know
- With Retime, the handles on the stage and new keyframes use the time of the scene, not the frame that shows.
- After the last keyframe of a Retime curve, the image holds. Extend the curve if the scene gets longer.
- Nodes → Stack drops the Retime nodes and the effects.
- Scenes that use the Retime nodes or expressions need Lullaby. Synfig does not know them.

## 0.8.1 · Everything since Synfig

### Xsheet and Timeline
- **Xsheet** panel: exposures, sequences, cycles, insert mode, new drawings and dragging of cells.
- Columns with notes, sound, functions and bitmap drawings, columns in sync, clones that share drawings, and printing.
- **Timeline** panel with exposure blocks, thumbnails and a list of unused drawings.
- **Drawing Substitutions** panel: swap drawings by thumbnail, or with Ctrl+[ and Ctrl+].

### Node View
- **Node View**: Pegs, Drawings, Composites, Cutters, deformers and effects such as Blur, Glow, Shadow, Tone, Highlight and Colour-Override.
- Creating a node creates its layer. Copy, clone, mirror, insert on a wire and rewire with the mouse.
- Node properties with keyframes.
- Groups with named ports, backdrops, colors, bend points in wires and search.
- **Stack → Nodes** and **Nodes → Stack** turn a common scene into a node graph and back.
- Select and move the pieces on the stage. Alt and the arrows go to the parent, the child and the siblings.

### Rigs
- **Curve deformer** created by clicking over the drawing, with other drawings attached to its tip.
- **Quick Joint (J)** hides the line where two drawings meet.
- A pivot for each drawing, with the Pivot tool (Shift+P).
- IK for arms and legs.
- Save rigs as templates and insert them in other scenes.

### Drawing
- Underlay, Color, Line and Overlay art layers.
- **Vector eraser (Shift+E)** and **cutter (Shift+C)**.
- Paint areas closed by lines with one click, even with small gaps.
- Lines with pencil, chalk, dry brush and charcoal texture.
- Frame-by-frame bitmap animation. The Brush tool still needs the experimental features, in the preferences.
- Onion skin with colors, falloff and outline only, and **Shift & Trace**.

### Plugins
- Lip sync from audio, multiplane camera, controllers, breakdown pose, parent switch, linked palettes and palette swap.
- **Import of Toon Boom Harmony scenes (.xstage)**, with their nodes and deformers.
- Xsheet in CSV, sprite sheets and scene cleanup.
- **Python Console** and **Value Graph** panels.

### Effects, speed and system
- Particles for rain, snow and dust.
- Render on the video card (Metal, Direct3D 12 and Vulkan). Computers without one use the processor.
- Faster work area, with light copies of large images.
- Zoom and pan with the trackpad.
- Split renders and Flamenco jobs for render farms.
- Packages for Windows, Linux and macOS, dark and light themes, in English and Portuguese.
