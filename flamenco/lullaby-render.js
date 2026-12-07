// Flamenco 3 job type: render a Lullaby scene in blocks of frames and join them.
// Install: copy to the "scripts" folder next to flamenco-manager and restart it.
// Submit with tools/flamenco_submit.py. See docs/render-farm.md.
//
// The commands are the same as in tools/render_split.py. Change both together.

const JOB_TYPE = {
    label: "Lullaby Render",
    description: "Render a Lullaby scene and join the frames into a video",
    settings: [
        { key: "scene", type: "string", subtype: "file_path", required: true, description: "Scene on the shared storage" },
        { key: "output", type: "string", subtype: "file_path", required: true, description: "Video to write" },
        { key: "frames_dir", type: "string", subtype: "dir_path", required: true, description: "New, empty folder for the frames" },
        { key: "first", type: "int32", required: true, description: "First frame" },
        { key: "last", type: "int32", required: true, description: "Last frame" },
        { key: "fps", type: "float", required: true, description: "Frames per second of the scene" },
        { key: "chunk_size", type: "int32", default: 24, propargs: { min: 1 }, description: "Frames per task" },
        { key: "width", type: "int32", default: 0, description: "Width in pixels; 0 uses the scene's" },
        { key: "height", type: "int32", default: 0, description: "Height in pixels; 0 uses the scene's" },
        { key: "threads", type: "int32", default: 0, description: "Threads per task; 0 is automatic" },
    ],
};

function frameName(frame) {
    return "frame." + String(frame).padStart(4, "0") + ".png";
}

function chunkArgs(s, first, last) {
    const name = last > first ? "frame.png" : frameName(first);
    const args = [s.scene, "-t", "png", "-o", s.frames_dir + "/" + name, "--sequence-separator", ".",
        "--begin-time", first + "f", "--end-time", last + "f"];
    if (s.width) args.push("--width", String(s.width));
    if (s.height) args.push("--height", String(s.height));
    if (s.threads) args.push("--threads", String(s.threads));
    return args;
}

function soundArgs(s) {
    return [s.scene, "-t", "ffmpeg", "-o", s.frames_dir + "/sound.mkv", "--video-codec", "mpeg4",
        "--video-bitrate", "100", "--width", "32", "--height", "18", "--fps", "1",
        "--begin-time", "0s", "--end-time", (Math.floor(s.last / s.fps) + 1) + "s"];
}

function videoArgs(s) {
    const count = s.last - s.first + 1;
    return ["-v", "error", "-y", "-framerate", String(Number(s.fps.toPrecision(6))), "-start_number", String(s.first),
        "-i", s.frames_dir + "/frame.%04d.png",
        "-ss", (s.first / s.fps).toFixed(6), "-i", s.frames_dir + "/sound.mkv", "-map", "0:v", "-map", "1:a?",
        "-vf", "format=gbrap,premultiply=inplace=1,pad=ceil(iw/2)*2:ceil(ih/2)*2," +
            "scale=out_color_matrix=bt709:out_range=tv,format=yuv420p",
        "-c:v", "libx264", "-crf", "16", "-colorspace", "bt709", "-color_primaries", "bt709",
        "-color_trc", "bt709", "-c:a", "aac", "-b:a", "256k", "-frames:v", String(count),
        "-t", (count / s.fps).toFixed(6), s.output];
}

// lullaby-render can report success without writing anything. Frames are written
// in order, so reading the last file of a task back is enough to notice.
function checkArgs(file) {
    return ["-v", "error", "-xerror", "-i", file, "-f", "null", "-"];
}

function exec(exe, args) {
    return author.Command("exec", { exe: exe, args: args });
}

function compileJob(job) {
    const s = job.settings;
    if (s.first < 0 || s.last < s.first) throw "Invalid frame range";
    if (s.chunk_size < 1) throw "chunk_size must be at least 1";

    const video = author.Task("video", "ffmpeg");
    video.addCommand(exec("{ffmpeg}", videoArgs(s)));

    for (let first = s.first; first <= s.last; first += s.chunk_size) {
        const last = Math.min(first + s.chunk_size - 1, s.last);
        const task = author.Task("render-" + first + "-" + last, "blender");
        task.addCommand(exec("{lullabyRender}", chunkArgs(s, first, last)));
        task.addCommand(exec("{ffmpeg}", checkArgs(s.frames_dir + "/" + frameName(last))));
        video.addDependency(task);
        job.addTask(task);
    }

    const sound = author.Task("sound", "blender");
    sound.addCommand(exec("{lullabyRender}", soundArgs(s)));
    sound.addCommand(exec("{ffmpeg}", checkArgs(s.frames_dir + "/sound.mkv")));
    video.addDependency(sound);
    job.addTask(sound);

    job.addTask(video);
}
