# music-remover // مزيل الموسيقا

Removes instrumental music from audio and video files, keeping vocals/speech.
Built in Blood (`package.blood` + `main.blood`), with a native Blood GUI in `gui/`.
يزيل الموسيقا من المقاطع الصوتية او الفيديوهات ويبقي الحديث البشري, صُنع بواسطة لغة blood
- Separation: Demucs, model `htdemucs`, `--two-stems=vocals --overlap 0.1`.
- Audio extraction, encoding, and video muxing: ffmpeg / ffprobe.
- GUI: Blood `ui` / `ui.app` (Windows Win32/D3D12/DirectWrite); the binaries bundle no extra DLLs, but running the app still needs ffmpeg, ffprobe, and Demucs + PyTorch (via `uv` / Python — see [Requirements](#requirements)).
- Written in Blood; compiles to `music_remover.exe` and `gui\music_remover_gui.exe` on Windows x86-64.

## Requirements // المتطلبات

- Windows (built/tested for Windows x86-64).
- `ffmpeg` and `ffprobe` on PATH.
- Demucs installed on PATH:

```bash
uv tool install demucs --python 3.12 --with numpy --force
```

The `--with numpy` flag is required; without numpy Demucs crashes with
`ModuleNotFoundError: No module named 'numpy'`. The first Demucs run downloads
the `htdemucs` model (~80 MB).

The app does not pick the device itself: the CLI calls `demucs` without
`--device`, and Demucs defaults to `cuda` when `torch.cuda.is_available()` is
true (a CUDA-enabled PyTorch build plus a working NVIDIA GPU/driver), otherwise
`cpu`. So on a machine without an NVIDIA GPU the plain install runs on CPU
automatically. To install the CUDA build (measured here with
`torch 2.11.0+cu128` on an RTX 3050 Laptop GPU):

```bash
uv tool install demucs --python 3.12 --with numpy --force --torch-backend=cu128 --system-certs
```

### Benchmark (synthetic / looped test clips)

**Scope of the table below: synthetic / looped test clips only.** Every file is
a 12 s speech+music clip (`mix.wav`) or an exact loop of it, and the timings
apply only to those files — they are not a guarantee for real, varied tracks of
the same length (different sections, silence, or music density can change
chunking and runtime).

Measured on that 12 s clip and longer loops of it (i7-13620H / RTX 3050 Laptop,
Windows 11, `torch 2.11.0+cu128`). Wall time is one full CLI run
(`music_remover.exe INPUT OUTPUT`: ffmpeg extract + Demucs + encode/mux), output
deleted before each run; GPU and CPU used the same exe. CPU was selected by
Demucs' own fallback via `CUDA_VISIBLE_DEVICES=-1`.

| File | Duration | Kind | GPU | CPU | GPU speedup | GPU throughput |
| --- | --- | --- | --- | --- | --- | --- |
| `mix.wav` | 12.000 s | audio | 4.81 s (median of 3) | 14.78 s (median of 3) | 3.1× | 2.5× realtime |
| `mix60.wav` | 60.000 s | audio | 7.91 s (median of 2) | 52.80 s (median of 2) | 6.7× | 7.6× realtime |
| `mix120.wav` | 120.000 s | audio | 10.53 s (1 run) | 113.93 s (1 run) | 10.8× | 11.4× realtime |
| `sample.mp4` | 12.000 s | video (H.264 + AAC) | 6.27 s (median of 2) | 19.85 s (median of 2) | 3.2× | 1.9× realtime |
| `sample60.mp4` | 60.112 s | video (H.264 + AAC) | 9.64 s (1 run) | 59.79 s (1 run) | 6.2× | 6.2× realtime |

- `mix60.wav` and `mix120.wav` are 5× and 10× loops of `mix.wav`
  (`ffmpeg -stream_loop ... -c copy`); `sample60.mp4` is a 5× loop of
  `sample.mp4` (60.112 s because of AAC/MP4 loop boundaries).
- All runs exited 0 and every input file's SHA-256 was unchanged afterwards.
- CPU time scales nearly linearly with duration (~0.9 s per audio second);
  GPU time grows much more slowly (fixed model/startup cost of ~4–5 s dominates
  at these lengths), so the speedup grows with file length.
- Earlier Demucs-only reference on the 12 s `mix.wav`: 33.7 s (old PyTorch,
  overlap 0.25), 21.8 s (old PyTorch, overlap 0.1), 11.7 s (torch 2.11 CPU),
  4.7 s (GPU).
- GPU vs CPU output on the 12 s clip: correlation 0.997, difference 45 dBFS RMS
  (about 22 dB below the separated vocal signal); both keep the speech and
  reject the music the same way.

## Build

Needs Clang 16+ (LLVM) on PATH.

CLI (package root):

```bash
blood build   # produces music_remover.exe
blood test
blood check
blood lint
```

GUI (separate package in `gui/`):

```bash
cd gui
blood build   # produces music_remover_gui.exe
blood test
blood check
blood lint
```

The GUI also compiles `gui/native/filedialog_win.c` (clang, Windows SDK) and
links `comdlg32`, `user32`, `shell32` for the native file pickers.
`ld_flags: ["-Wl,/SUBSYSTEM:WINDOWS"]` builds it as a Windows GUI-subsystem exe,
so launching it (including double-clicking in Explorer) opens no console window.
The CLI worker is spawned with `detached: true` (`DETACHED_PROCESS` on Windows),
so it has no console window either.

`blood` isn't on PATH in this setup; the compiler lives at
`%TEMP%\opencode\blood-0.0.26\x\bin\blood.exe` (optional local note).

## GUI

Run `gui\music_remover_gui.exe`. Keep `music_remover.exe` next to it or one
directory above it (as built here: `music-remover\music_remover.exe`,
`music-remover\gui\music_remover_gui.exe`).

- **Browse...** opens the native Windows file picker filtered to audio and
  video files; **Save as...** opens the native Save dialog pre-filled with
  `<name>.no-music.wav` (or `.mp4` for common video extensions). You can also
  type or paste paths directly. Leave the output empty to save next to the input.
- Press **Remove music** (or Enter) to start. The window stays responsive: the
  GUI spawns the CLI detached (`spawn_io` + `detach`) with `--status` and polls
  a small status file every 300 ms, showing a spinner and
  "Extracting the audio track...", "Separating vocals from the music...",
  "Writing the cleaned-up file...", then "Done! Saved to <path>".
- **Show in folder** opens Explorer with the finished file selected.
- Starting a job while one is running is ignored. The result panel is tinted by
  state (blue working, green done, red error) and the input file is never
  modified.
- GUI run files (status + worker log) live under
  `%TEMP%\music-remover-gui-<pid>-<n>\`.

The GUI is drawn entirely by the Blood `ui` package; no image assets ship with
it. The GUI and CLI binaries have no extra DLL dependencies beyond standard
Windows system DLLs, but end users still need `ffmpeg`, `ffprobe`, and a working
Demucs + PyTorch install (installed with `uv` / Python; see
[Requirements](#requirements)).

## CLI usage

```
music_remover.exe INPUT [OUTPUT]
music_remover.exe --status STATUS_FILE INPUT [OUTPUT]
music_remover.exe -h | --help
```

Default output: `<name>.no-music.wav` for audio, `<name>.no-music.mp4` for video
(video stream copied, AAC 192 k).

Output encoding by extension: `.wav` PCM s16le, `.mp3` LAME VBR q2, `.flac`,
`.opus` (128k), anything else AAC 192k.

`--status STATUS_FILE` (used by the GUI) atomically writes `key=value` lines:
`phase=extracting`, `phase=separating` (+ `model=htdemucs`), `phase=writing`,
then `done=ok` + `output=<path>` on success or `done=error` + `error=<one-line
message>` on failure (including early errors such as a missing input file).

The input file is never overwritten: an output that resolves to the input path
is rejected.

## How it works

1. ffprobe checks whether the input has a real video stream (cover art is ignored).
2. ffmpeg extracts 44.1 kHz stereo PCM WAV.
3. Demucs keeps `vocals.wav` (drops the music accompaniment) using `--overlap 0.1`,
   which measured ~35% faster than the default 0.25 overlap and slightly lower peak
   RAM (~1.2 GB) with no meaningful quality loss.
4. ffmpeg writes the result — copies video + muxes AAC for video, or encodes
   audio-only. Temp work dir `%TEMP%\blood-music-remover-<pid>` is removed on exit.

## Limitations

"Keeps vocals/speech" is not a general "remove only music" filter: non-vocal
non-musical sounds (ambience, effects) can land in Demucs' accompaniment and be
dropped; singing counts as vocals; separation quality is Demucs' quality.
CPU-only if PyTorch without CUDA is installed; with the CUDA build Demucs uses
the GPU automatically (no flag needed). TensorRT / `torch.compile` are not set
up. Video muxing expects a container compatible with the copied video codec
(default MP4 is fine).
