# AudioVisualizer 0.79

By [mtyas](https://mtyas.com) ([Ko-fi](https://ko-fi.com/mtyas)). The plugin has an **About & support** page with the same links. A sound-reactive visual plugin (VST3 / CLAP / AU / Standalone) with its own output window.

## Highlights
- **Up to 13 layers, you choose the kind:** 3D scene, 2D shader, spectrum analyzer, gradient / fill, video & loop, webcam FX and text.
- **Webcam as a direct source** for the Video & Loop layer, as well as the recorded live loop.
- **11 shapes, 11 3D patterns, 12 built-in 2D generators**, plus a live GLSL / ISF shader editor.
- **Fonts:** every text layer has its own text and any installed font.
- **Modulation:** envelopes, LFOs, chaos, sequencers, tempo clocks, noise, drum triggers (kick / snare / hat), MIDI, mouse, webcam pose and more can drive any setting. Right-click any slider to assign one.
- **Style page:** feedback, bloom, kaleidoscope, twirl, ripple, zoom blur, glitch, grain, posterize, duotone and a colour grade.
- **42 factory presets**, search across every setting (Ctrl+F), undo / redo, and a node graph with script and WASM nodes.
- **Video export** of a recorded performance or an audio file: up to 4K, vertical or square, with sound, and optionally transparent.
- **MIDI program changes** can switch presets.
- The output window can be pinned **always on top** (press T in it).

## New in this version: the library
- **Favourites, last used and your own categories** for presets, with Random, rename and delete.
- A preset you delete goes to the bin, from where it can be put back.

## New in 0.78: the window
- A calmer look with two quiet colours: blue-grey for settings, amber only for things that move.
- **The live picture is in the main window** and can be dragged: turn the camera, move the text, morph the shader. It can be switched off with a right-click.
- **Envelopes, LFOs, sequencer steps and the input filter are edited on their pictures**, with the present position shown live.
- Settings that had no control before: how strong a hit must be to start an envelope, where an LFO starts, how many steps a sequencer plays, and its rate when it isn't in tempo.
- Real units and plain names everywhere, values can be typed, and settings that do nothing at the moment are faint.
- **Undo** now covers the whole Animate and Patch pages, one step per drag.
- Layers can be reordered by dragging. The window's size and page are saved with the project.

## Downloads
- `AudioVisualizer-0.79-windows.zip` - VST3, CLAP, standalone `.exe`
- `AudioVisualizer-0.79-macos.zip` - VST3, AU, CLAP, standalone `.app` (universal: Apple silicon + Intel)
- `AudioVisualizer-0.79-linux.zip` - VST3, CLAP, standalone

## Notes
- The macOS build is **not signed or notarized**. After copying it, run `xattr -dr com.apple.quarantine <file>` on the plugin or app, or right-click > Open.
- Video **files** load on Windows and macOS; on Linux only still images do. Exporting MP4 and QuickTime needs macOS; PNG images with a WAV work everywhere. Webcam capture works on Windows and macOS (JUCE has no camera API on Linux).
- Only the Windows build has been tested by hand so far; macOS and Linux are built by CI and reports are welcome.
