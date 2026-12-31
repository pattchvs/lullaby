# Lip Sync from Audio (T1.2)

Imports a `.wav` or `.ogg` speech file, runs [Rhubarb Lip Sync](https://github.com/DanielSWolf/rhubarb-lip-sync),
and builds one group containing:

- The sound layer (delayed to `start_frame`)
- An animated Switch Group (`Constant` interpolation) aligned to the scene FPS
- Empty mouth groups for every shape (`A`, `B`, `C`, `D`, `E`, `F`, `G`, `H`, `X`), or their mapped rig names
- Group `time_offset` set to `-start_time`, so multiple dialogue lines can start at different frames in the same scene

## Ways to run

- **Plugins → Lip Sync from Audio…**: adds the lip sync group directly into the open scene using its FPS and current frame.
- **File → Open** (`.wav` or `.ogg`): imports the audio file into a new scene.

## Rhubarb Lip Sync

The Lullaby packages for Windows, Linux and macOS carry Rhubarb 1.14.0 in `plugins/lipsync-audio/bin/<os>/`:
lip sync works without installing anything. `packaging/fetch-rhubarb.py <os>` puts it there before a build.
On macOS, Rhubarb is an Intel program: Apple Silicon runs it through Rosetta 2, which macOS offers to install
the first time.

The packages keep only the files of the **phonetic** recognizer, which works for Portuguese and any other
language. The **pocketSphinx** recognizer (English only) also needs `res/sphinx/en-us.lm.bin`: to use it,
download the full release from https://github.com/DanielSWolf/rhubarb-lip-sync/releases and either put
`rhubarb` (or `rhubarb.exe`) with its `res/` folder on your `PATH`, or set `LULLABY_RHUBARB` to the executable.

## Optional mouth mapping file

Map Rhubarb letters (`A`..`H`, `X`) to your rig's mouth layer names using JSON:

```json
{
  "A": "mouth_closed",
  "B": "mouth_smile",
  "C": "mouth_open",
  "X": "mouth_rest"
}
```

Or a plain text file (`key = value`, `key: value`, CSV or TSV):

```text
# Rhubarb letter -> rig layer name
A = mouth_closed
B = mouth_smile
X = mouth_rest
```

Unmapped letters keep their default names (`A`..`H`, `X`).
