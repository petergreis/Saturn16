#!/usr/bin/env python3
"""
Saturn 16 voicing runner.

Loads a reference instrument plugin (e.g. Arturia Jup-8 V) with pedalboard and renders
test notes to WAV files, offline and without its GUI. It watches the jobs/ folder next to
this script: each job is a JSON file describing parameter settings and MIDI notes; results
go to renders/<job name>/. Jobs are data only: they can set plugin parameters and play
notes, nothing else.

Start it once from Terminal:
    cd ~/Development/"Saturn 16"/tools/voicing && ./start.sh
Stop it with Ctrl-C.
"""
import json
import os
import sys
import time
import traceback
from pathlib import Path

HERE = Path(__file__).resolve().parent
JOBS = HERE / "jobs"
RENDERS = HERE / "renders"
STATUS = HERE / "runner-status.json"

PLUGIN_DIRS = [
    Path("/Library/Audio/Plug-Ins/VST3"),
    Path.home() / "Library/Audio/Plug-Ins/VST3",
    Path("/Library/Audio/Plug-Ins/Components"),
    Path.home() / "Library/Audio/Plug-Ins/Components",
]


def write_status(**fields):
    fields["time"] = time.strftime("%Y-%m-%d %H:%M:%S")
    fields["pid"] = os.getpid()
    tmp = STATUS.with_suffix(".tmp")
    tmp.write_text(json.dumps(fields, indent=2))
    tmp.replace(STATUS)


def find_plugins(keyword):
    """All plugin bundles whose name contains keyword (case-insensitive), VST3 first."""
    found = []
    for d in PLUGIN_DIRS:
        if d.exists():
            for p in sorted(d.iterdir()):
                if keyword.lower() in p.name.lower():
                    found.append(p)
    return found


def list_all_plugins():
    out = []
    for d in PLUGIN_DIRS:
        if d.exists():
            out += [str(p) for p in sorted(d.iterdir()) if p.suffix in (".vst3", ".component")]
    return out


class Host:
    def __init__(self):
        import pedalboard  # noqa: F401  (import here so a missing package gives a clear error)
        self.cache = {}

    def load(self, spec):
        """spec: a path, or a keyword such as 'Jup-8 V' searched in the plugin folders."""
        from pedalboard import load_plugin
        if spec in self.cache:
            return self.cache[spec]
        path = Path(spec)
        candidates = [path] if path.exists() else find_plugins(spec)
        if not candidates:
            raise RuntimeError(f"No plugin matching {spec!r} found in {[str(d) for d in PLUGIN_DIRS]}")
        last_error = None
        for c in candidates:
            try:
                plugin = load_plugin(str(c))
                if not getattr(plugin, "is_instrument", True):
                    continue
                initial = None
                try:
                    initial = plugin.raw_state
                except Exception:
                    pass
                self.cache[spec] = (plugin, initial, str(c))
                return self.cache[spec]
            except Exception as e:  # try the next format (e.g. AU after VST3)
                last_error = e
        raise RuntimeError(f"Could not load any of {[str(c) for c in candidates]}: {last_error}")


def describe_parameters(plugin, probe=True):
    """Name, current raw value, current text, and text at a few raw positions."""
    info = {}
    for name, p in plugin.parameters.items():
        entry = {}
        try:
            entry["raw"] = p.raw_value
            entry["text"] = p.string_value
        except Exception:
            pass
        if probe:
            samples = {}
            try:
                original = p.raw_value
                for r in (0.0, 0.25, 0.5, 0.75, 1.0):
                    p.raw_value = r
                    samples[str(r)] = p.string_value
                p.raw_value = original
            except Exception:
                pass
            entry["probe"] = samples
        try:
            entry["valid_values"] = list(p.valid_values)[:64] if getattr(p, "valid_values", None) else None
        except Exception:
            pass
        info[name] = entry
    return info


def midi_events(notes):
    """notes: [[note, velocity(0-127), start_s, duration_s], ...] -> pedalboard MIDI tuples."""
    events = []
    for note, vel, start, dur in notes:
        events.append((bytes([0x90, int(note), int(vel)]), float(start)))
        events.append((bytes([0x80, int(note), 0]), float(start) + float(dur)))
    events.sort(key=lambda e: e[1])
    return events


def run_job(host, job_path):
    job = json.loads(job_path.read_text())
    name = job.get("name", job_path.stem)
    out_dir = RENDERS / name
    out_dir.mkdir(parents=True, exist_ok=True)
    report = {"job": name, "renders": [], "started": time.strftime("%H:%M:%S")}

    if job.get("list_plugins"):
        report["all_plugins"] = list_all_plugins()

    if "plugin" in job:
        from pedalboard.io import AudioFile
        plugin, initial_state, path = host.load(job["plugin"])
        report["plugin_path"] = path
        sr = int(job.get("sample_rate", 48000))

        if job.get("dump_parameters"):
            if initial_state is not None and job.get("reset", True):
                plugin.raw_state = initial_state
            report["parameters"] = describe_parameters(plugin, probe=job.get("probe", True))

        for r in job.get("renders", []):
            if initial_state is not None and r.get("reset", job.get("reset", True)):
                plugin.raw_state = initial_state
            applied, missing = {}, []
            for pname, value in r.get("params", {}).items():
                if pname not in plugin.parameters:
                    missing.append(pname)
                    continue
                p = plugin.parameters[pname]
                if isinstance(value, str):
                    setattr(plugin, pname, value)   # by displayed value, e.g. "Saw"
                else:
                    p.raw_value = float(value)      # normalised 0..1
                applied[pname] = p.string_value
            duration = float(r.get("duration", 4.0))
            plugin.reset()
            # Warm-up render so parameter smoothing settles before the real notes.
            plugin([], duration=0.25, sample_rate=sr, num_channels=2, reset=False)
            audio = plugin(midi_events(r.get("notes", [])), duration=duration,
                           sample_rate=sr, num_channels=2, reset=False)
            wav = out_dir / f"{r['name']}.wav"
            with AudioFile(str(wav), "w", sr, audio.shape[0], bit_depth=32) as f:
                f.write(audio)
            report["renders"].append({"name": r["name"], "file": wav.name, "applied": applied,
                                      "missing": missing, "peak": float(abs(audio).max())})

    report["finished"] = time.strftime("%H:%M:%S")
    (out_dir / "report.json").write_text(json.dumps(report, indent=2))
    return report


def main():
    JOBS.mkdir(exist_ok=True)
    RENDERS.mkdir(exist_ok=True)
    try:
        host = Host()
    except ImportError:
        write_status(state="error", error="pedalboard is not installed; run ./start.sh")
        print("pedalboard is not installed; run ./start.sh", file=sys.stderr)
        sys.exit(1)

    write_status(state="idle")
    print(f"Saturn 16 voicing runner watching {JOBS}  (Ctrl-C to stop)")
    while True:
        for job_path in sorted(JOBS.glob("*.json")):
            write_status(state="running", job=job_path.name)
            print(f"-> {job_path.name}")
            try:
                rep = run_job(host, job_path)
                print(f"   done: {len(rep['renders'])} render(s)")
                job_path.rename(job_path.with_suffix(".done"))
            except Exception as e:
                err = traceback.format_exc()
                print(err, file=sys.stderr)
                name = job_path.stem
                (RENDERS / name).mkdir(parents=True, exist_ok=True)
                (RENDERS / name / "error.txt").write_text(err)
                job_path.rename(job_path.with_suffix(".failed"))
            write_status(state="idle", last_job=job_path.name)
        time.sleep(1.0)


if __name__ == "__main__":
    main()
