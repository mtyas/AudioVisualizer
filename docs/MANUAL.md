<div align="center">

# 📖 AudioVisualizer manual
### version 0.79 · by [mtyas](https://mtyas.com)

![banner](img/banner.jpg)

[⬅️ Back to the README](../README.md) · [⬇️ Download](../../../releases/latest) · [☕ Ko-fi](https://ko-fi.com/mtyas)

</div>

---

## Contents

1. [Install](#1-install)
2. [Your first five minutes](#2-your-first-five-minutes)
3. [The window at a glance](#3-the-window-at-a-glance)
4. [The output window](#4-the-output-window)
5. [Compose: layers](#5-compose-layers)
6. [Style: effects](#6-style-effects)
7. [Animate: making it react](#7-animate-making-it-react)
8. [Patch: the node graph](#8-patch-the-node-graph-advanced)
9. [Library: presets](#9-library-presets)
10. [Webcam, video and MIDI](#10-webcam-video-and-midi)
11. [Keyboard shortcuts](#11-keyboard-shortcuts)
12. [Troubleshooting](#12-troubleshooting)
13. [About, support and licence](#13-about-support-and-licence)

---

## 1. Install

Download the zip for your system from the [Releases page](../../../releases/latest) and copy the files where your DAW looks for plugins.

| System | VST3 | CLAP | AU | Standalone |
|---|---|---|---|---|
| 🪟 **Windows** | `C:\Program Files\Common Files\VST3` | `C:\Program Files\Common Files\CLAP` | - | run `AudioVisualizer.exe` |
| 🍎 **macOS** | `~/Library/Audio/Plug-Ins/VST3` | `~/Library/Audio/Plug-Ins/CLAP` | `~/Library/Audio/Plug-Ins/Components` | open `AudioVisualizer.app` |
| 🐧 **Linux** | `~/.vst3` | `~/.clap` | - | run `AudioVisualizer` |

Then rescan plugins in your DAW. The plugin is called **AudioVisualizer** (vendor *mtyas*).

> 🍎 **macOS:** the build is not signed or notarized. After copying, run `xattr -dr com.apple.quarantine <file>` on the plugin or app once (or right-click → Open).

**Inputs:** a stereo **Main** input plus two optional stereo **Sidechain** inputs, and MIDI in. Audio passes through untouched, so it is safe to put anywhere. Put it on a bus or aux to react to a whole mix.

> 🔇 In the **standalone** app the input is muted at first to avoid feedback. Use **Options → Audio/MIDI settings** to pick a device and turn it on.

## 2. Your first five minutes

1. The picture runs in the **top left corner**. Click **Window** to see it in a window of its own, which starts **on top of other windows**, or double-click the small picture for full screen.
2. **Pick a preset** from the top bar (or use `<` and `>`). There are 42.
3. Play something. The picture moves with the sound.
4. Open **Compose** and change a few sliders. Or **drag the small picture**: it moves whatever the selected layer has to move. Everything you do can be undone (`Ctrl+Z`, on a Mac `Cmd+Z`).
5. Open **Animate** or **right-click a slider** to make *anything* react to sound, MIDI or motion.
6. Happy? Click **Save…** to keep it as your own preset.

## 3. The window at a glance

![Compose page](img/ui_compose.png)

| Area | What it does |
|---|---|
| **Top bar** | Undo / Redo · preset picker (`<` `>` Save… Init) · **search** (`Ctrl+F`) · **Export video…** · **Help** (a quick tour) · **About** |
| **Picture** | The live picture. **Drag** it to move the selected layer (turn the camera, move the text, morph the shader…), turn the **wheel** to size it, **double-click** for full screen, **right-click** to switch it off. A larger window makes it larger |
| **Window · Full screen · On top** | The output window for your audience, see below |
| **The five pages** | In the order you'd normally use them |
| **Input** | Live spectrum of what the plugin hears, plus a dot that flashes on hits. Click it for the audio input settings |
| **Macros** | Eight free knobs. Use them as modulation sources (right-click one), or automate them in your DAW, where they appear as *Macro 1* to *Macro 8* |
| **Status bar** | What just happened, plus tempo, MIDI, camera and frame-rate lights |

The size of the window and the page you were on are saved with your project.

**Tips for finding things**

- Press **`Ctrl+F`** and type a word ("bloom", "font", "mirror"). Pick a result and the app jumps to it and highlights it.
- **Hover** any control for a tooltip with its range and default.
- Values show real units. **Click a number to type** one, hold **Shift** while dragging for fine steps.
- **Double-click** a slider to reset it. **Right-click** it to modulate it, or to see and remove what moves it.
- **Amber always means movement:** on a slider it shows how far, and where, the setting is being moved right now. Settings that do nothing at the moment are drawn faint.

![Search](img/ui_search.png)

## 4. The output window

Click **Window** under the small picture to see the visuals in their own window.

| Control | What it does |
|---|---|
| **On top** | Keeps the window above everything, including your DAW. On by default. Press **`T`** in the output window to toggle |
| **Full screen** | Fills the screen. **`F11`** or **`Alt+Enter`** toggles, **`Esc`** leaves |
| **Mouse** | Position and button become modulation sources: `mouse.x`, `mouse.y`, `mouse.down` |

You can drag the window to a second monitor or a projector and go fullscreen there.

### Exporting a video

Click **Export video…** to turn a look into a video file. It is made frame by frame, so it is perfectly smooth at any size, however fast your computer is, and exporting the same thing twice gives the same video.

1. **Sound:** either press **Record** and play your song in the DAW (up to 10 minutes; the sound, sidechains, MIDI, song position and macro automation are all kept), or choose an audio file and its tempo.
2. **Size:** Full HD, 4K, 1440p, 720p, vertical, square or portrait, at 24 to 60 frames per second.
3. **Format:**

| Format | Good for | Transparent |
|---|---|---|
| **MP4 (H.264 / HEVC)** | Uploading and sharing (macOS only) | |
| **QuickTime (ProRes 422 HQ / 4444)** | Video editing (macOS only) | 4444 |
| **PNG images + WAV** | Video editing, on every system | ✓ |

**Transparent** leaves the empty parts of the picture see-through, to lay the visuals over other footage. Layers that fill the whole picture (gradients, most shaders) in the *Alpha* blend mode leave nothing empty; in *Add* and *Screen*, black counts as empty.

The look is taken as it is when you start the export, and you can keep working while it runs, but keep the export window open. The webcam, the recorded webcam loop and mouse movements can't be included.

## 5. Compose: layers

The **layer stack** is on the left. **The top row draws on top.** Each row has:

- a **switch** to show or hide the layer,
- **▲ ▼** arrows to reorder it (or drag the row),
- a **blend mode** (how it mixes with what's below) and an **opacity** in percent,
- an **✕** to remove it (layers you added; the original five stay).

Click **+ Add layer** to add up to **13 layers**. You choose the kind each time.

### Layer kinds

| Kind | What it is |
|---|---|
| 🔷 **3D Scene** | Hundreds of instanced 3D shapes arranged in a pattern that pulses with the spectrum |
| 🎆 **2D Shader** | Procedural generators. The original 2D layer can also run your own GLSL |
| 📈 **Spectrum Analyzer** | The 16 analysis bands drawn as bars, mirrored bars, a radial burst, a smooth line or a dot matrix |
| 🌈 **Gradient / Fill** | Solid colour, linear / radial / angular gradients, stripes, checkerboard or rings |
| 🎞️ **Video & Loop** | A video or image file, a live webcam, or a recorded loop |
| 📹 **Webcam FX** | The camera picture with neon edges, key, posterize and audio warp |
| 🔤 **3D Text** | Kinetic type with any installed font |

### Blend modes

| Mode | Effect |
|---|---|
| **Add** | Brightens: light on top of light |
| **Screen** | A softer brighten that never clips |
| **Multiply** | Darkens / tints what's below |
| **Overlay** | Adds contrast and colour; great for gradients |
| **Alpha** | Normal "paint over" using the layer's own transparency |
| **Difference** | Inverts where the layer is bright |

### 3D Scene

![Shapes](img/shapes.jpg)

![Patterns](img/patterns.jpg)

- **Shape:** sphere, cube, torus, icosahedron, cone, cylinder, octahedron, tetrahedron, pyramid, torus knot, disc, or **your own glTF / GLB model**
- **Pattern:** phyllotaxis spiral, 3D grid, torus vortex, DNA helix, Fibonacci shell, random cloud, wave plane, concentric rings, Lissajous knot, galaxy arms, tunnel
- **Copies**, **Audio pulse** (how hard the spectrum pushes the shapes), size, spread, spin X/Y/Z
- **Camera:** distance, orbit angle, height
- **Material:** hue, saturation, metallic, roughness, glow

### 2D Shader

![Generators](img/generators.jpg)

Twelve built-in generators (plasma, mandala, scope, Voronoi cells, starfield, tunnel, Julia fractal, metaballs, neon grid, aurora clouds, kaleido flower, Lissajous spirograph), each with speed, scale, complexity, palette shift and two "morph" knobs.

The **original** 2D layer also has **Custom GLSL**: write a Shadertoy-style `mainImage()` in the editor and click **Compile & apply**. You can also load a `.glsl`, `.frag` or ISF `.fs` file, which hot-reloads when you save it. Uniforms include `iTime`, `iResolution`, `u_rms`, `u_env`, `u_bands[16]` and more.

### Text and fonts

![Text layer](img/ui_layers_text.png)

Type your words, press **Enter**, then choose a **font**. The list contains every font installed on your computer. **Bold** and **italic** are switches. Each text layer has its own words and font, so you can mix typefaces on one screen.

### Spectrum and Gradient layers

- **Spectrum:** style, gain, thickness, glow, hue and hue spread, size, vertical position, rotation.
- **Gradient / Fill:** style, scale, angle, scroll / spin speed, two hues, saturation, brightness and **audio reaction**. Set its blend to *Overlay* or *Multiply* to tint what's underneath.

### Video & Loop

Source choices: **GPU live loop buffer**, two procedural decks, a **loaded video / image file**, or **Live webcam (direct)**. See [Webcam, video and MIDI](#10-webcam-video-and-midi).

## 6. Style: effects

![Style page](img/ui_style.png)

Effects applied to the whole picture, after the layers are combined.

| Group | What's in it |
|---|---|
| **Feedback & echo** | Each frame mixes with the last: trails, tunnels, spin |
| **Bloom & tonemap** | Bright areas glow; ACES keeps highlights from clipping |
| **Kaleidoscope & geometry** | Kaleido sides, quad mirror, pixel mosaic |
| **Warp & blur** | Twirl, ripple warp, zoom blur |
| **Glitch, optics & CRT** | Digital glitch, chromatic split, scanlines, vignette, film grain |
| **Colour looks** | Posterize, and a **duotone** that tints shadows and highlights |
| **Colour grade & output** | Hue rotate, saturation, contrast, invert strobe, master output |
| **Global** | **Animation speed** for every animated layer |

## 7. Animate: making it react

![Animate page](img/ui_animate.png)

**Sources** make signals. The list below them, **What moves what**, connects a source to a setting.

### The quick way

**Right-click any slider** → choose a source. A row is made with a sensible amount, and amber on the slider shows how it moves. Fine-tune it later on the Animate page.

### What moves what

Each row lets one source move one setting:

| Column | Meaning |
|---|---|
| *(switch)* | The row on or off |
| **Source** | What does the moving |
| **Only while** | Optional second source that decides how much gets through, for example the mod wheel (*Always*: everything) |
| **Setting it moves** | The setting |
| **Amount** | How far it moves, as a share of the setting's range. Below zero it moves the other way |
| **Response** | Drag the little curve: below 1 weak signals count too, above 1 only strong ones |
| **+ and -** | Moves the setting both up and down around where you left it |
| **Now** | How much it moves it at this moment |

Only settings from layers that exist are offered as destinations.

### Sources

| Group | Examples |
|---|---|
| **Audio analysis** | `audio.rms`, `peak`, `env`, `transient`, `centroid`, `flux`, `mid`, `side`, `width`, `left`, `right`, `correlation`, `noisiness`, `rolloff`, `bass`, `subBass`, `presence`… |
| **Drum triggers** | `audio.kick`, `audio.snare`, `audio.hat`, `audio.peakHold` |
| **Spectrum bands** | `band.0` … `band.15` |
| **Beat heard in the sound** | `beat.phase` (rises over each beat), `beat.pulse` (flashes on it), `beat.bpm`, `beat.confidence` |
| **Key heard in the sound** | `key.tonic` (C = 0 up to B = 11/12: lovely on a hue), `key.minor` (0 or 1), `key.confidence` |
| **Notes heard in the sound** | `chroma.C` … `chroma.B`: how strongly each note sounds right now, in any octave |
| **Envelopes** | `env.1` … `env.4` |
| **LFOs** | `lfo.1` … `lfo.4` |
| **Chaos** | `chaos.lorenzX/Y/Z`, `rossler`, `duffing`, `drift1/2` |
| **Sequencers** | `seq.1`, `seq.2` |
| **Macros** | `macro.1` … `macro.8` |
| **Tempo clocks** | `clock.beat`, `2beat`, `bar`, `2bar`, `4bar`, `triBeat`, `sineBar`, `pulse` |
| **Noise & time** | `noise.slow/medium/fast/perBeat`, `time.minute`, `slowSine`, `fastSine` |
| **MIDI** | `midi.gate`, `note`, `velocity`, `trigger`, `pitchbend`, `aftertouch`, `modwheel`, `sustain`, plus `note.N` and `cc.N` |
| **Host** | `host.bpm`, `host.beat`, `host.playing` |
| **Webcam** | `cam.motion`, `cam.x/y`, `pose.headX/Y`, `leftHandX/Y`, `rightHandX/Y`, `handSpread`, `bodyLean`, `gestureWave`, `proximity` |
| **Mouse** | `mouse.x`, `mouse.y`, `mouse.down` (over the output window) |
| **OSC** | `osc.1` … `osc.8`, sent by other programs (see below) |

### Source editors

Use the tabs above the matrix:

- **Envelopes (4):** started *on each hit*, *while a MIDI note is held*, *on the DAW's beat*, *when the bass is loud* or *over and over*. **Drag the circles in the picture:** the top of the attack, the end of the decay (also the sustain level) and the end of the release. **Starts above** sets how strong a hit, or how loud the bass, must be.
- **LFOs (4):** sine, triangle, falling and rising saw, square, random steps, smooth random and pulse. Free rate or in **tempo**. **Drag the picture** up or down for the depth, sideways for where the round starts.
- **Chaos:** Lorenz, Rössler, Duffing and drift generators, with the path and the level of every output.
- **Sequencers (2):** draw the steps with the mouse. 1 to 16 **steps** are played (sequencer 2 begins with 8), with glide, a direction (forwards, backwards, back and forth, random), and in tempo or at a free rate.
- **Audio input:** choose what is listened to (middle, sides, left, right, sidechain 1 or 2) and an optional filter, whose **dot you can drag** over the live spectrum; attack and release of the sound envelope, and how much hits must stand out. The tempo and key it hears are shown above the spectrum.
- **OSC & lights:** talk to other programs and to stage lights (see below).

### Following the beat of the music

Playing live, in the standalone app or with a DAW that doesn't know the tempo? Switch on **Follow the beat of the music** on the *Audio input* tab. The tempo clocks, tempo-synced LFOs and sequencers, beat envelopes and loop sync then follow what is heard.

- It takes about four to eight seconds of a steady beat between 60 and 200 BPM. Until then, and when the beat stops, everything keeps to the DAW's tempo.
- Very slow or fast music may be counted at double or half speed: 174 BPM often comes out as 87.
- It finds the beats but not the *one* of the bar, so `clock.bar` may start on any beat.
- If the drums are on their own track, send them to a sidechain and choose it as the input source. The key then comes from the same source.

### OSC: other programs

![OSC and lights](img/ui_osc.png)

**Send OSC** passes every source on 30 times a second, for TouchDesigner, Resolume, Max, lighting desks and so on. A dot becomes a slash: `audio.kick` is `/audio/kick`. (`chroma.C#` is `/chroma/Cs`.) `127.0.0.1` means this computer.

**Receive OSC** listens on the port you choose. All numbers run from 0 to 1:

| Address | Does |
|---|---|
| `/macro/1` … `/macro/8` | Moves a macro |
| `/osc/1` … `/osc/8` | Sets the source `osc.1` … `osc.8` |
| `/param/post.bloom` | Sets a setting. Hover a setting in the *What moves what* list to see its address |
| `/preset 12` | Loads the preset with that number |
| `/preset/next`, `/preset/previous` | Moves through the presets |

### Lights: DMX over Art-Net

Sends sixteen DMX channels to an Art-Net node or a lighting program, each following a source you pick, with its level shown underneath. Give the address of the node, the universe (from 0) and the first DMX channel. Lights go dark when you switch it off or close the project.

These settings are saved with your project, not in presets, and are all off to begin with. The first time you send to another computer, macOS may ask whether your DAW may use the local network. Allow it, or nothing arrives.

## 8. Patch: the node graph (advanced)

![Patch page](img/ui_patch.png)

For behaviour the *What moves what* list can't express. Drag from a node's output dot to another node's input dot; right-click a dot to disconnect. Click a node to edit it on the right, where you also see its value over the last seconds; `Delete` removes it.

| Node | Purpose |
|---|---|
| **Source** | Reads any source signal |
| **Fixed value** | A fixed number (from saved projects and imported graphs) |
| **Remap** | Turns one range into another, with a bend shown as a curve |
| **Smooth** | Attack / release smoothing |
| **Math** | Add, subtract, multiply, min, max |
| **LFO** | A tiny oscillator |
| **Script** | A short formula, with a state variable |
| **WASM** | A sandboxed WebAssembly module (see `ContentPack/Scripts`) |
| **Setting** | Moves the setting you choose |

**Script nodes** use variables `x`, `y` (the two inputs), `t`, `dt`, `a b c d` (node knobs), `rms`, `env`, `trans`, `beat` and `s` (state kept between frames), and functions `sin cos tan abs sqrt floor fract exp min max pow step clamp mix smoothstep`. Example: `s = s * 0.92 + x * 0.08` then `out = sin(t * a + s * 6.283) * b`.

## 9. Library: presets

![Library page](img/ui_library.png)

- **42 factory presets** in categories (3D & Geometry, Shaders & 2D, Webcam & Interactive, Live Looper & Glitch, Text & VJ, Chaos & Generative, MIDI Performance). Search by name or tag.
- **Click** a preset to load it, its **star** to keep it under **Favourites**. **Last used** and **Your presets** have their own groups, and so does every category you make up. **Random** loads any preset of the chosen group, and `<` `>` (and the OSC messages) stay in it.
- **Save…**, or **Save as my own** on this page, stores your own preset (name, category, tags, description) in `Documents/AudioVisualizer/Presets` as `.avpreset`. **Change details** renames it or moves it to another category; **Delete** moves it to the bin.
- **Export / Import** a single preset file to share it.
- **MIDI program changes pick presets** (off by default, saved with your project): switch looks at exact places in your song. Program 1 is the first preset in the full list; your own come after the factory ones and show their number.
- A preset stores **everything**: layers and their kinds, settings, text and fonts, effects, modulation, node graph and shader code.

![All presets](img/all_presets.jpg)

Your DAW project also saves the full state, so sessions reopen exactly as you left them.

## 10. Webcam, video and MIDI

### Webcam

1. On a **Video & Loop** or **Webcam FX** layer, choose a camera from the dropdown.
2. For the **Video & Loop** layer set **Source → Live webcam (direct)** to show it straight away, or use the loop recorder.
3. Hand, head and motion tracking feed `pose.*` and `cam.*` sources.

Camera capture works on **Windows and macOS**. (JUCE has no camera support on Linux.)

### Video files

Load a video or image from the Video & Loop layer. Videos are decoded in the background and cached for instant scrubbing, reverse and beat stutter. The first 180 frames are used. Video files work on **Windows and macOS**; on **Linux only still images load**.

### Live loop

**Record / stop loop** captures the camera into a loop buffer. Set the loop range, speed, reverse, **tempo sync** (loop length in beats) and **beat stutter**.

### MIDI

Notes, velocity, pitch bend, aftertouch, mod wheel, sustain and any controller (`cc.N`) are sources. The *MIDI Aftertouch Pad* and *MIDI Polyphonic Laser Prism* presets are good examples.

## 11. Keyboard shortcuts

| Keys | Action |
|---|---|
| `Ctrl+Z` / `Ctrl+Y` | Undo / redo (use `Cmd` on macOS) |
| `Ctrl+F` | Search every setting |
| `Esc` | Clear the search box |
| `F11` or `Alt+Enter` | Fullscreen (output window) |
| `Esc` | Leave fullscreen (output window) |
| `T` | Toggle always-on-top (output window) |
| Double-click a slider | Reset it |
| Right-click a slider | Assign a modulation source |

## 12. Troubleshooting

| Problem | Try this |
|---|---|
| **Black output window** | Make sure at least one layer is **switched on** (an amber "Layer is OFF" notice appears) and that its **opacity** isn't 0 |
| **Nothing reacts** | The plugin needs audio. Check the *Input levels* meter in the left rail. In the standalone app, enable an input device in Options |
| **Webcam layers are black** | Choose a camera in the dropdown. Webcam works on Windows and macOS only |
| **A custom shader shows an error** | The status bar shows the GLSL message. Fix the code and click *Compile & apply* |
| **The output window hides behind my DAW** | Switch **Always on top** on |
| **macOS says the plugin is damaged** | Run `xattr -dr com.apple.quarantine <file>` |
| **Slow frame rate** | Lower **Copies**, switch off bloom or feedback, shrink the output window, or remove layers |

Still stuck? [Open an issue](../../../issues) and say what you were doing.

## 13. About, support and licence

![About](img/ui_about.png)

AudioVisualizer is made by **mtyas** and is free.

- 🌐 [mtyas.com](https://mtyas.com)
- ☕ [ko-fi.com/mtyas](https://ko-fi.com/mtyas): if it's useful, a coffee helps me keep building
- 💻 [github.com/mtyas/AudioVisualizer](https://github.com/mtyas/AudioVisualizer)

The same links are inside the plugin on **About & support**.

The core engine is **AGPLv3**. The Content Pack (shaders, scripts, WASM modules, glTF models, presets) is **MIT / CC0**. Built with [JUCE](https://juce.com), [clap-juce-extensions](https://github.com/free-audio/clap-juce-extensions) and [tinygltf](https://github.com/syoyo/tinygltf).

<div align="center">

[![Support me on Ko-fi](https://img.shields.io/badge/Support%20me%20on%20Ko--fi-FF5E5B?style=for-the-badge&logo=ko-fi&logoColor=white)](https://ko-fi.com/mtyas)

</div>
