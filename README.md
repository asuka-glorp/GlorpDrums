# GlorpDrums

**GlorpDrums** is a sample-based acoustic drum plugin and standalone application built with JUCE and modern C++20 for Linux and Windows musicians (with macOS port on the roadmap). Designed to serve as the definitive open-source alternative to commercial drum samplers, GlorpDrums delivers zero-copy sample playback, multi-zone articulations, comprehensive e-drum calibration, per-instrument sound shaping, and multi-channel stem routing for professional music production.

![GlorpDrums Dark Theme Interface](docs/dark_kit_view.png)

*GlorpDrums includes 6 built-in skins — **Sketch (Light)**, **Dark (Night)**, **Studio Clean (Light)**, **High Contrast Pro (Dark)**, **Minimal (Dark)**, and **Minimal (Light)** — with bundled **Red Hat Display / Red Hat Text** typography for clean/minimal modes and adjustable **UI Text Scaling (90%–130%)** under `SETTINGS` for small or high-DPI monitors.*

<details>
<summary><b>View Minimal (Dark / Light) &amp; Sketch (Light) Theme Interfaces</b></summary>

![GlorpDrums Minimal Dark Pad Grid](docs/minimal_dark_home.png)

![GlorpDrums Minimal Light Pad Grid](docs/minimal_light_home.png)

![GlorpDrums Light Sketch Interface](docs/screenshot.png)

</details>

---

> [!NOTE]
> **Early Development & AI Assistance Disclaimer**  
> GlorpDrums is in its early stages of development and was programmed with AI assistance. While core engines (zero-copy sample streaming, raw multi-mic 16-bus DAW routing, practice/recording suite, and GlorpKit Studio v3.0) are fully functional and actively tested, expect rapid evolution, refinements, and ongoing polish. Feedback, bug reports, and pull requests are welcome!
>
> 🥁 **E-Drum Testers Needed!**  
> I do not currently own a physical electronic drum kit, so hardware features (continuous CC#4 hi-hat pedal tracking, velocity response curves, and cymbal chokes) have been developed and tested using MIDI simulations and virtual controllers. If you own an e-drum kit (Roland, Alesis, Yamaha, Efnote, Millenium, etc.), I would love for you to test GlorpDrums with your physical kit and share your real-world feedback, trigger responsiveness, and mapping suggestions!

---

## 🚀 Download Prebuilt Releases (Linux & Windows)

Prebuilt portable release bundles are automatically compiled, tested, and published on GitHub Releases for every version:

👉 **[Download Latest Release from GitHub](https://github.com/asuka-glorp/GlorpDrums/releases/latest)**

| Platform | Download Package | Included Formats & Tools |
| :--- | :--- | :--- |
| **Windows 10 / 11** (64-bit) | `GlorpDrums-windows-latest.zip` | • **VST3**: `VST3/GlorpDrums.vst3` (64-bit DAW plugin bundle)<br>• **Standalone**: `Standalone/GlorpDrums.exe` (WASAPI/ASIO host)<br>• **GlorpKit Studio**: `GlorpKit Studio/GlorpKitEditor.exe` (kit creator)<br>• **Starter Kit**: `kits/GlorpDemoKit.glorpkit` |
| **Debian / Ubuntu (64-bit)** | `GlorpDrums-ubuntu-x86-64.deb` | • Native `.deb` package for **Ubuntu 24.04+** and **Debian 13+**<br>• Installs `/usr/bin/glorpdrums`, `/usr/bin/glorpkit-editor`, system **VST3** (`/usr/lib/vst3`), **LV2** (`/usr/lib/lv2`), desktop entries & starter kit |
| **Fedora (x86_64)** | `GlorpDrums-fedora-x86_64.rpm` | • Native `.rpm` package (`sudo dnf install ./GlorpDrums-fedora-x86_64.rpm`)<br>• Installs Standalone, GlorpKit Studio, **VST3**, **LV2**, desktop entries & starter kit |
| **Linux Portable (x86_64)** | `GlorpDrums-ubuntu-24.04.tar.gz` | • **VST3**: `VST3/GlorpDrums.vst3`<br>• **LV2**: `LV2/GlorpDrums.lv2`<br>• **Standalone**: `Standalone/GlorpDrums` (ALSA/JACK/PipeWire)<br>• **GlorpKit Studio**: `GlorpKit Studio/GlorpKitEditor`<br>• **Starter Kit**: `kits/GlorpDemoKit.glorpkit` |

---

## 🥁 Download Flagship Multi-Microphone Drum Kits (`.glorpkit` v3.0)

All flagship drum kits have been rebuilt as full **multi-microphone `.glorpkit` v3.0** zero-copy ZIP64 archives — giving you discrete studio faders and DAW output routing for Kick In/Out/Sub, Snare Top/Bottom, Hi-Hat, individual Toms, Stereo Overheads, and Room mics:

| Kit | Download | Size (ZIP64) | Pieces / Zones | Discrete Studio Microphones | WAV Samples |
| :--- | :--- | :---: | :---: | :--- | :---: |
| **Premier Signia** *(British Maple)* | 👉 **[Download on Pixeldrain](https://pixeldrain.com/u/yqX2weXk)** | ~1.67 GB | 11 / 34 | **13 mics**: Kick In/Out/Sub, Snare Top/Bottom, HiHat, Tom1, Tom2, FloorTom, Cowbell, Stereo OH & Room | 2,609 *(48 kHz)* |
| **Ludwig Black Cortex** *(1970s Shells)* | 👉 **[Download on Pixeldrain](https://pixeldrain.com/u/wtRQQ4pB)** | ~1.73 GB | 12 / 39 | **14 mics**: Kick In/Out, Snare Top/Bottom, Snare Bleed, HiHat, 5 Toms (12″–18″), Stereo OH & Room | 2,023 *(48 kHz)* |
| **Yamaha Absolute Hybrid** *(NEW)* | 👉 **[Download on Pixeldrain](https://pixeldrain.com/u/pcTGnL6v)** | ~8.96 GB | 13 / 54 | **16 mics**: Kick In/Out/Sub, Snare Top/Bot, OH Main/Alt, 5 Room mics (Stereo/Far/Back/Mono/Comp), Close & Bleed | 17,522 *(44.1 kHz)* |

*Premier Signia and Ludwig Black Cortex are repackaged with lossless multi-channel microphone extraction from [ReaperDrummer (Tchackpoum)](https://tchackpoum.com/Eng.html) under Creative Commons (CC-BY-4.0).*

Place downloaded `.glorpkit` files into `~/.glorpdrums/kits/` (Linux) or `%APPDATA%\GlorpDrums\kits\` (Windows), or scan any custom folder via **FILE → Scan Custom Folder...**

---

## 🎨 Visual Themes & Skins

Switch anytime under **`SETTINGS → Skin / Theme`** (or toggle Minimal Light/Dark directly from the top-right **`◐`** header button). All Clean and Minimal themes use bundled **Red Hat Display** and **Red Hat Text** typography alongside persistent **90%–130% UI Text Scaling**.

| Minimal (Dark) — Pad Grid | Minimal (Light) — Pad Grid |
| :---: | :---: |
| ![Minimal Dark Pad Grid](docs/minimal_dark_home.png) | ![Minimal Light Pad Grid](docs/minimal_light_home.png) |
| *Hides drum graphics & note ribbon; logical-piece pad grid, grouped zone knobs & themed menus* | *Light hardware chassis with grouped zone selector, stereo slanted meters & official logo* |

| Sketch (Light) | Dark (Night) |
| :---: | :---: |
| ![Sketch Light Theme](docs/screenshot.png) | ![Dark Night Theme](docs/dark_kit_view.png) |
| *Signature hand-drawn ink paper aesthetic & comic display typography* | *Deep studio slate with white ink kit artwork & warm amber highlights* |

| Studio Clean (Light) | High Contrast Pro (Dark) |
| :---: | :---: |
| ![Studio Clean Light Theme](docs/studio_clean_home.png) | ![High Contrast Pro Dark Theme](docs/high_contrast_home.png) |
| *Crisp straight borders with Red Hat Display / Text typography* | *High-visibility obsidian contrast with amber/white accents* |

<details>
<summary><b>More Minimal Skin Views (Mixer Console &amp; Practice Suite)</b></summary>

| Minimal (Dark) — Mixer Console | Minimal (Dark) — Practice Suite |
| :---: | :---: |
| ![Minimal Dark Mixer Console](docs/minimal_dark_mixer.png) | ![Minimal Dark Practice Suite](docs/minimal_dark_practice.png) |

</details>

---

## Key Features

### 🥁 Native GlorpKit Format (`.glorpkit`)
* **Single-File Distribution**: Eliminates sprawling folders of thousands of loose WAV files by packaging full drum kits into single, standardized `.glorpkit` archives.
* **ZIP64 Architecture**: Fully supports massive multi-gigabyte sample libraries (e.g., CrocellKit 8.4 GB, multi-round-robin kits) without entry limits.
* **Zero-Copy Memory Mapping (`mmap`)**: Samples are streamed directly from the archive into memory buffers without disk extraction, ensuring near-instant kit loading and minimal memory footprint.
* **Legacy DrumGizmo Compatibility**: Seamlessly loads legacy DrumGizmo `drumkit.xml` and `midimap.xml` folder setups as a built-in fallback.

### 🎯 Multi-Zone & Multi-Note Acoustic Engine
* **Articulated Pieces**:
  * **Snare**: Center/Head, Edge, Rimshot, SideStick (cross-stick), and Muffled.
  * **Hi-Hat**: Closed, Semi-Open, Open, Pedal Chick, and Foot Splash with automatic mutual choking.
  * **Cymbals**: Edge, Bow, Bell, and Choke articulations for crashes and rides.
  * **Toms**: Independent Head and Rim zones across rack and floor toms.
* **Multi-Note per Zone**: Assign multiple MIDI notes or controller pads to the same instrument zone (for example, assigning two pads to Snare Center for effortless rolls) via inline note chips, `LEARN`, and `+ ADD`.
* **Round-Robin & Velocity Layers**: Multi-layer velocity switching and randomized round-robin variations prevent the "machine gun" effect.

### 📈 DrumGizmo-Style Velocity Curves & Preview
* **Dynamic Response Presets**: Choose between **Linear** (1:1 natural response), **Logarithmic** (boosts lighter ghost notes), **Exponential** (tightens hard hits), and **S-Curve** (exaggerates mid-range dynamics).
* **Live Visual Response Graph**: Inset display with coordinate axes (`in` on horizontal, `out` on vertical), reference grid lines, glowing response curve, and anchor points. Click directly on the preview to cycle or select curve presets.

### 🎛️ Sound Shaping & 16-Bus Per-Mic DAW Routing
* **Per-Instrument Shaping**: Independent controls for **Volume**, **Pan**, **Pitch** transposition ($-12$ to $+12$ semitones with varispeed cubic Hermite interpolation), and **Dynamics** response.
* **Raw Unprocessed Playback**: GlorpDrums plays back your acoustic multi-microphone samples completely raw and uncolored — no artificial bleed matrix or forced DSP coloration getting in the way of your recordings.
* **16 Discrete Stereo DAW Stems (From the Mixer Tab)**: Up to 16 stereo output buses (32 channels total: `Out 1/2 (Main)` through `Out 31/32`) enabled by default across VST3 and LV2. Route any individual studio microphone strip (`Kick In`, `Kick Out`, `Sub Kick`, `Snare Top`, `Snare Bottom`, `HiHat`, `Toms`, `OH`, `Room`, etc.) directly to its own DAW bus to mix with your favorite EQ, compression, and reverb plugins in Reaper, Ardour, or Bitwig.
* **Optional Master Monitoring & Stereo Fold-Down Safeguard**: Aux-routed microphones cleanly bypass Master `Out 1/2` by default (with a per-mic **Also Send to Master** toggle when needed). When hosted on a standard 2-channel stereo track, aux-routed microphones automatically fold down to stereo `Out 1/2` so no drum ever goes silent.
* **Isolated Metronome Routing**: Metronome click pulses are strictly constrained to monitor channels 1 & 2, ensuring DAW stem recordings remain completely free of click bleed.

### ⚡ 6-Lane Drum Rhythm Ribbon
* Real-time visual MIDI event stream along the bottom featuring 6 dedicated horizontal lanes (`CYM`, `HH`, `TOM`, `SNR`, `KCK`, `ETC`).
* Simultaneous hits align vertically without visual overlap, with capsule width, color coding, and intensity accents scaling dynamically to hit velocity.

---

### 🎛️ Raw Multi-Mic Mixer Console
Toggle effortlessly between **HOME** (`KIT VIEW`) and **MIXER** (`MIXER VIEW`) directly from the top header:

![GlorpDrums Minimal Dark Multi-Mic Mixer Console](docs/minimal_dark_mixer.png)

<details>
<summary><b>View Dark (14-Mic Ludwig) &amp; Sketch (13-Mic Signia) Mixer Consoles</b></summary>

![GlorpDrums Dark Mixer Console](docs/dark_mixer_view.png)

![GlorpDrums Light Sketch Mixer Console](docs/mixer_view_screenshot.png)

</details>

* **True Studio Microphone Strips**: Dedicated faders for every discrete microphone in the loaded `.glorpkit` archive — e.g., `Kick In`, `Kick Out`, `Sub Kick`, `Snare Top`, `Snare Bottom`, `Snare Bleed`, `HiHat Close`, individual `Tom Close` mics, `Cowbell Close`, `Overheads`, and `Room` mics.
* **Pure Balance & Polarity Controls**: Smooth volume faders ($-\infty$ to $+6\text{ dB}$ with double-click reset to $0\text{ dB}$), stereo pan bar with center detent, Solo (`S`), Mute (`M`), Phase Inversion (`Ø`), and a 1-click **RESET MIX** button.
* **Per-Mic 16-Bus Output Selector**: Click the bus badge at the bottom of any channel strip to route that microphone to `M 1/2` or any stereo aux pair (`3/4` through `31/32`), with full DAW project state persistence.
* **Real-Time LED Ballistics**: Multi-segment peak and RMS LED meters with peak-hold indicators for every microphone strip and the pinned right-hand **MASTER BUS**.

### ⚡ E-Drum Input Engine (Continuous CC#4 & Chokes)
* **Continuous CC#4 Hi-Hat Tracking**: Smooth real-time crossfading between Closed ($0.0 - 0.20$), Semi-Open ($0.20 - 0.45$), Open Mid ($0.45 - 0.75$), and Full Open ($0.75 - 1.0$) zones based on continuous pedal movement.
* **Equal-Power Morphing**: Natural acoustic transitions powered by equal-power sinusoidal crossfade weights ($w_A = \cos(\frac{\pi}{2}\alpha), w_B = \sin(\frac{\pi}{2}\alpha)$) with zero phase cancellation.
* **Mode Switch**: Easily toggle between **Continuous CC#4 Mode (E-Drum)** and **Discrete Articulation Notes Mode (DAW / Keyboard)** in the MIDI menu.
* **Dynamic Foot Chick & Splash**: Instant foot chick triggered by fast downward pedal stomp ($\Delta CC > 0.40$ in $< 45\text{ ms}$), and foot splash triggered on rapid stomp-and-release gestures.
* **15ms Anti-Click Cymbal Chokes**: Choke damping via Polyphonic Key Pressure (`0xA0`) and Channel Pressure (`0xD0`) with a smooth $C^1$ half-cosine fade window to eliminate digital clicks.

### 🎙️ Practice Suite — Set Lists, Persistent Song Database & Dual Recording
Access the integrated practice, setlist, and recording suite directly via the **PRACTICE** header button:

![GlorpDrums Minimal Dark Practice & Recording View](docs/minimal_dark_practice.png)

<details>
<summary><b>View Dark &amp; Sketch Practice Views</b></summary>

![GlorpDrums Dark Practice View](docs/practice_view_snapshot_dark.png)

![GlorpDrums Sketch Practice View](docs/practice_view_screenshot.png)

</details>

* **Setlist & Song Queue Console**:
  * **Multi-Setlist Management**: Create, switch between, and delete multiple named setlists (e.g., *Prog Metal Rehearsal*, *Friday Gig Warmup*) directly from the `Set:` selector dropdown or the **New** / **Save** buttons.
  * **Interactive Song Queue Table**: Displays each track's position (`#01`, `>02`, `03`...), title, configured **BPM** badge, **Beat-1 Grid Offset** (`+18.0ms`), **Time Signature** (`5/4`, `4/4`, `6/4`), and duration (`MM:SS`), along with inline `^`, `v`, and `x` buttons to reorder or remove songs on the fly.
  * **Single-Click Inspection vs. Double-Click Playback**:
    * **Single-click any row** in the queue to load that backing track into the top Waveform Deck so you can inspect transients, scrub the timeline, or fine-tune its BPM, Beat-1 offset, or meter.
    * **Double-click any row** (or click **Play Setlist** / `|< Prev` / `Next >|`) to start sequential setlist playback from that song.
  * **Seamless Between-Song Count-In Transitions**:
    * While Song $N$ is playing, a background thread pre-decodes and resamples Song $N+1$ into a standby RAM buffer (`BackingTrackPlayer::preloadFile`) so transitions require zero disk I/O.
    * When Song $N$ finishes at EOF and **Auto-Next: Count-In ON** is active, GlorpDrums immediately swaps in Song $N+1$, updates the metronome and beat LEDs to Song $N+1$'s saved **BPM**, **Beat-1 Grid Offset**, and **Beats per measure**, displays a live `COUNT-IN TO SONG #N` banner over the waveform, plays a **1-bar** or **2-bar** count-in at the incoming song's tempo and meter, and launches Song $N+1$ sample-accurately on Beat 1.
    * Setlists continue advancing automatically even if you switch to the **[KIT VIEW]** or **[MIXER VIEW]** tab mid-performance.
* **Persistent Song Library Database (`~/.config/GlorpDrums/song_library.xml`)**:
  * **Configure Once, Reuse Across Every Setlist**: Every audio file imported into GlorpDrums is indexed in `song_library.xml` by its canonical file path (with automatic filename + file-size fallback if you move your backing track files).
  * **Instant Auto-Save**: Whenever you run **Detect BPM**, **Tap Tempo**, **Align Beat 1** (or `Shift+Drag` on the beat ruler / press `A`), `/ 2`, `x 2`, `-0.5`, `+0.5`, type a custom **BPM**, change **Beats per measure**, or adjust **Track Vol.**, those settings are immediately saved to the Song Library and confirmed by the `[ DB SAVED ]` waveform badge.
  * **Zero Re-Setup in New Setlists (`+ Song DB` Modal)**: Click **+ Song DB** to open the **Persistent Song Database** overlay, where you can search your entire library of previously configured songs (marked with a green `READY (Saved in DB)` badge) or batch-import new audio files. If you configure Songs `A`, `B`, and `C` in Setlist 1, and later create Setlist 2 with new Songs `X`, `Y`, and existing Song `A`, Song `A` is added with its exact BPM, Beat-1 offset, meter, and volume already locked in—you only need to set up the new songs `X` and `Y`.
* **Smart Tempo Detection & Full-Width Waveform Deck**:
  * **Multi-Format Player**: Drag-and-drop or load `.wav`, `.mp3`, `.flac`, `.aiff`, or `.ogg` backing tracks with automatic host-rate resampling, playhead audio scrubbing, loop toggle (`Loop Song`), mute, a live setlist status pill (`SETLIST #2/5 | NEXT: 03. Spirit_Crusher (136 BPM)`), and a comic-style **Track Vol.** knob.
  * **Multi-Window Spectral Flux Tempo Analysis**: Real-time STFT onset novelty curve, autocorrelation across 60–200 BPM, harmonic double/half-time resolver, and downbeat phase alignment detect track BPM and Beat-1 offset automatically with confidence scoring. When zoomed in (`> 1.25x`), **Detect BPM** analyzes only the currently visible waveform slice so you can measure sections with tempo changes.
  * **Meter-Aware Beat Grid & Timeline Navigation**: Mouse-wheel zoom (`1x` to `32x`), middle-click drag to pan, `Shift+Drag` (or drag inside the beat ruler) to slide the Beat-1 grid offset in real time, and vertical bar/beat guidelines that automatically adapt to the song's `Beats per measure` (`4/4`, `5/4`, `6/4`, `7/8`, etc.).
* **Sample-Accurate Practice Metronome**:
  * **Count-In & Between-Song Bar Controls**: Dedicated **Count In: ON/OFF** toggle paired with **Between Songs: [1 bar] [2 bars]** selectors.
  * **Phase-Locked Grid Offset**: Locks metronome clicks and count-in pre-roll math to the song's Beat-1 offset so the click stays tight with the backing track's downbeat from the very first bar.
  * **Dynamic Reactive Beat Counter**: Flashing LED indicator cards (`1..N`) adapt dynamically to the current song's `Beats per measure`, lighting up with a radiant red downbeat aura on Beat 1 and golden sub-beat pulses.
  * **8 Synthesized Click Presets**: Choose between **Woodblock**, **Studio Click**, **Side Stick**, **Cowbell**, **Hi-Hat Pedal**, **Digital Beep**, **Clave**, and **Triangle**, with an independent **Click Vol.** knob.
* **Synchronized Dual-Format Recording Console**:
  * **24-bit PCM WAV + SMF Type 1 MIDI**: Simultaneously captures 24-bit audio via a lock-free ring buffer and standard `.mid` events (notes, velocities, polyphonic cymbal chokes, and continuous CC#4 hi-hat pedal curves).
  * **Also Record Backing Track**: Toggle between recording **Drums Only** (isolated drum performance with zero click or backing bleed) and **Full Mix** (drums + backing track, still excluding the metronome click).
  * **Record Entire Setlist Take**: Keep recording armed across an entire multi-song setlist rehearsal to capture a continuous end-to-end WAV and MIDI performance across all songs and count-in transitions, or toggle off to stop recording after a single song.

### 🎥 OBS & Live Stream Clean Audio Output (Standalone Only)
*Designed specifically for drummers recording video covers or streaming with a camera feed directly into OBS Studio:*

> [!NOTE]
> **Standalone Application Only**  
> This feature operates exclusively in the **GlorpDrums Standalone application** (`wrapperType == wrapperType_Standalone`). When running as a VST3 or LV2 plugin inside a DAW (Reaper, Bitwig, Ardour), multi-bus audio routing is managed by your DAW's mixer routing matrix.

* **Dedicated Pre-Click Clean Tap Point**:
  * GlorpDrums taps the audio pipeline right after the rendered drum kit and backing track are summed, but **strictly before** the metronome count-in/click synthesizer renders onto the main monitor bus.
  * Your headphones (`Out 1/2`) receive the full practice mix (**Drums + Backing Track + Metronome Click**), while your capture software receives an immaculate broadcast stream (**Drums + Backing Track ONLY**)—saving hours of tedious post-production manual audio syncing.
* **Secondary Output Device Bridge (`StreamOutputBridge`)**:
  * A lock-free single-producer single-consumer ring buffer feeds a secondary audio device via an independent callback thread with adaptive fractional resampling to absorb sample-rate differences or clock drift between your primary audio interface and capture device.
  * **Windows Streaming Workflow**: Drummers with standard 2-channel interfaces can route clean audio directly to **VB-Audio Virtual Cable** (`CABLE Input`), VoiceMeeter, or a secondary hardware output for OBS Audio Input Capture.
  * **Linux 1-Click Virtual Sink (`GlorpDrums_OBS_Clean`)**: Built-in 1-click helper in the dropdown menu creates a dedicated PipeWire/PulseAudio null-sink (`pactl load-module module-null-sink sink_name=GlorpDrums_OBS_Clean`) so `GlorpDrums_OBS_Clean` immediately appears in OBS Audio Capture sources.
* **Out 3/4 Zero-Latency Stem Mirror**:
  * Automatically mirrors the pre-click clean mix onto hardware stereo outputs 3 & 4. Perfect for multi-channel interfaces with loopback channels or PipeWire graph routing (`qpwgraph`, `helvum`).
* **"Listen Clean" Headphone Level Check**:
  * Click **Listen Clean** (turns into an amber `Listening Clean` button) in the Recording Console at any time to temporarily mute the metronome click in your headphones (`Out 1/2`). This lets you quickly balance relative levels between your drum kit and the backing track before hitting record, while visual beat lights and count-in timing remain active.

### 🎨 Skins, Minimal Pad Mode, Text Scaling & Diagnostic Tools (`SETTINGS`)
* **6 Visual Skins (`SETTINGS → Skin / Theme`)**:
  * **Sketch (Light)** & **Dark (Night)**: Signature hand-drawn comic drum kit illustrations, ink borders, and comic display typography.
  * **Studio Clean (Light)** & **High Contrast Pro (Dark)**: High-contrast crisp straight borders paired with bundled **Red Hat Display / Red Hat Text** sans-serif typography across every view.
  * **Minimal (Dark)** & **Minimal (Light)**: Flat hardware-studio skins (with a quick `◐` Dark/Light header toggle) that hide the drum graphics and note timeline across **HOME**, **MIXER**, and **PRACTICE**, replacing the clickable stage canvas on **HOME** with a scrollable **logical kit piece pad grid** (animated velocity bars, active zone indicators, MIDI note badges), grouping zone selectors directly with the parameter knobs, and matching dropdown menus and Standalone window chrome to the active theme.
* **UI Text Scalability (`SETTINGS → Text Size (UI Scale)`)**: Adjust button and label sizes between **90% (Compact)**, **100% (Standard)**, **115% (Large)**, and **130% (Extra Large)**, persisted automatically across sessions.
* **Standalone Audio/MIDI Access (`SETTINGS → Audio / MIDI Device Options...`)**: Open audio buffer, sample-rate, and MIDI input device selection directly from the `SETTINGS` menu when running the Standalone app.
* **Built-In Debug Log (`SETTINGS → Save / Open Debug Log...`)**: Captures live lock-free MIDI events (`NoteOn`, `LEARN` captures, throttled hi-hat `CC#4`), audio device sample rate/block size, loaded kit info, and your active MIDI note map into `~/.config/GlorpDrums/glorpdrums_debug.log` (Linux) / `%APPDATA%\GlorpDrums\glorpdrums_debug.log` (Windows).
* **Linux Window Resizing & OpenGL**: Software rendering defaults to active on Linux (`GPU Hardware Acceleration (OpenGL)` remains toggleable in `SETTINGS`) for glitch-free window resizing on X11/Xfce/Wayland desktop environments.

---

### 🥁 Standalone GlorpKit Studio v3.0 (`GlorpKitEditor`) & `.glorpkit` v3.0 Format
GlorpDrums includes **GlorpKit Studio v3.0** (`GlorpKitEditor`), a redesigned standalone visual workstation built to turn massive multi-microphone acoustic sample packs into clean, zero-copy `.glorpkit` v3.0 packages without legacy DrumGizmo limitations:

![GlorpKit Studio v3.0 Dark Mode — Yamaha Absolute Hybrid](docs/kit_editor_dark.png)

<details>
<summary><b>View GlorpKit Studio v3.0 Workspaces (Mics, Smart Folder Import, Light Mode, Stage Canvas &amp; Export Audit)</b></summary>

![GlorpKit Studio v3.0 Microphone Architecture](docs/studio_v3_mics_dark.png)

![GlorpKit Studio v3.0 Smart Folder Import](docs/studio_v3_smart_import_dark.png)

![GlorpKit Studio v3.0 Light Mode — Premier Signia](docs/kit_editor_light.png)

![GlorpKit Studio v3.0 2D Stage Canvas](docs/studio_v3_stage_dark.png)

![GlorpKit Studio v3.0 Pre-Flight Health Audit &amp; Export](docs/studio_v3_export_dark.png)

</details>

* **Focused 4-Tab Studio Workflow (`MICS`, `SAMPLES`, `STAGE`, `EXPORT`)**:
  * **1-Click Smart Folder Import**: Point at any organized multi-microphone sample directory (supporting `Instrument/Zone/Mic`, `Instrument/Mic`, `Mic/Instrument/Zone`, or filename token detection) to auto-detect pieces, zones, **Shared Stereo Mics** (Overheads, Rooms), **Piece-Local Close Mics** (`Kick In/Out/Sub`, `Snare Top/Bottom`, `HiHat`, `Toms`), velocity layers, and all round-robins (`rr1..rr16`) with an interactive preview before importing.
  * **MICS Tab — Shared & Piece-Local Microphone Architecture**: Clearly distinguish kit-wide shared stereo buses (Overheads, Rooms) from piece-local close microphones, toggle Mono/Stereo, calibrate default Level/Pan/Phase Invert (`Ø`), and inspect sample counts per mic.
  * **SAMPLES Tab — 32×16 Multi-Mic Velocity × Round-Robin Matrix**: Up to 32 velocity layers × 16 round-robins per articulation zone with live per-cell mic coverage badges (`8/8`, `4/4`), **RMS Auto-Power** sorting, **Multi-Note per Zone** MIDI triggers (`LEARN` + `+ ADD NOTE`), choke target assignment, and a docked **Live Audition Mini-Mixer** (`Solo`, `Mute`, `Phase`, `Level`) to hear mic blends while building.
  * **STAGE Tab — WYSIWYG 2D Visual Canvas**: Drag and resize kit pieces on stage, adjust Z-layer depth (`^` / `v`), import layered OpenRaster (`.ora`) artwork directly from Krita/GIMP or load custom per-piece PNGs, and customize the kit-wide **Hit Glow Color**.
  * **EXPORT Tab — Pre-Flight Health Audit & ZIP64 Packaging**: Validates every referenced audio sample, mic assignment, and MIDI note before packing, with instant `.glorpproj` workspace save/reopen and zero-copy uncompressed ZIP64 `.glorpkit` v3.0 export (`GlorpKitWriter`).
* **Lossless Round-Trip Editing & Legacy Import**:
  * Re-open any existing `.glorpkit` v2.0/v3.0 archive or legacy DrumGizmo `drumkit.xml` folder to reorganize mics, layers, notes, or artwork and export cleanly.

---

## E-Drum Calibration & Setup Wizard

GlorpDrums is purpose-built for electronic drum kits. An integrated **E-Drum Setup Wizard** calibrates pads, cymbals, and pedals in seconds:

![E-Drum Setup Wizard](docs/edrum_wizard_screenshot.png)

* **Hardware Presets**: Pre-configured MIDI mappings for **Roland**, **Yamaha**, **Alesis**, **Millenium**, **Efnote**, **General MIDI (GM)**, **ReaperDrummer**, and standard **DrumGizmo**.
* **Interactive Step-by-Step Calibration**: Simply strike each physical pad when prompted to automatically detect and assign MIDI note numbers.
* **Instant MIDI Learn**: Arm the `LEARN` button next to any instrument or zone to bind incoming MIDI notes on the fly.
* **Community Hardware Feedback**: Since I don't currently own an electronic drum kit, real-world feedback from e-drum players is hugely appreciated! If your kit or module model needs custom mappings or calibration tweaks, please share them so we can expand our built-in factory presets.

---

## Roadmap

GlorpDrums is actively developed following an ambitious multi-phase roadmap:

* [x] **Phase 1 — E-Drum Input Engine**: Continuous CC#4 hi-hat crossfading, foot chick/splash gestures, and 15ms anti-click cymbal choke damping.
* [x] **Phase 2 — Full Per-Mic Mixer Tab & Built-in DSP**: Dual-view UI switch ([KIT VIEW] / [MIXER VIEW]), per-mic strips, 3-band EQ, VCA compressor, saturation, transient shaper, master limiter, reverb, and `.glorpmix` presets. **Architecture Refactor**: Decomposed PluginProcessor god class into focused components — `ParameterManager` (parameter layout, MIDI learn, state), `MidiRouter` (MIDI map, note/CC routing), `AudioEngine` (audio rendering pipeline, sampler, backing track, metronome, recorders). **Fixed**: Instrument knobs in Kit View (Volume, Pan, Pitch, Dynamics) now correctly affect audio output.
* [x] **Phase 3 — Recording Mode & Practice Assistant**: Synchronized 24-bit WAV + SMF Type 1 MIDI recording, backing track player with interactive waveform navigation (middle-click pan & auto-following playhead), spectral-flux tempo detection, sample-accurate metronome with customizable beats per measure, dynamic LED count lights, pre-roll count-in, and 6-lane rolling rhythm ribbon.
* [x] **Phase 4 — Multi-Mic Leakage & Bleed Matrix**: Matrix routing by logical drum pieces ($9 \times N$ mic columns), physical acoustic crosstalk engine (delay & off-axis filtering), sympathetic snare wire rattle synthesis, master bleed/buzz controls, and production presets (Natural, Clean, Live, OH Only).
* [x] **Phase 5 — Graphical Optimizations & OpenGL GPU Rendering**:
  * Optional OpenGL hardware acceleration (`juce::OpenGLContext`) togglable via the **SETTINGS** menu for smooth 60 FPS plugin rendering in VST3 and LV2 hosts.
  * Pre-scaled drum piece and radial glow bitmap caching, static composite layer caching, and dirty-rectangle invalidation to eliminate full-window CPU repaints during dense MIDI playback.
  * Opaque component layer isolation and idle timer suspension for background tabs and the 6-lane rhythm scope.
* [x] **Phase 6 — Set Lists & Persistent Song Database**:
  * **Setlist Playlist Mode**: Import and order multiple backing tracks in the Practice Suite that play sequentially with automatic, sample-accurate count-in transitions and background standby track preloading between songs.
  * **Persistent Song Library Database (`song_library.xml`) & `+ Song DB` Modal**: Automatically remembers configured BPM, Beat-1 grid offset, time signature, duration, and volume level for every imported track across sessions and future setlists without requiring re-setup.
* [x] **Phase 7 — Standalone GlorpKit Studio (`GlorpKitEditor`) & Format v2**:
  * **GlorpKit Format v2**: Expanded `.glorpkit` archive specification supporting embedded custom per-piece PNG artwork (`assets/*.png`), normalized canvas coordinates (`norm-x`, `norm-y`, `norm-w`), kit-wide hit glow color (`hit-glow-color`), and customizable Z-order layering (`z-order`).
  * **Standalone Graphical Kit Editor (`GlorpKitEditor`)**: Dedicated desktop application built and packaged alongside GlorpDrums for creating and editing `.glorpkit` archives—featuring WYSIWYG 2D piece dragging and resizing, Z-layer stacking, velocity layer & round-robin sample matrices, multi-zone articulation mapping, customizable hit glow palette, interactive first-time guided tutorial tour, live audio auditioning, and lossless round-trip editing of existing `.glorpkit` files and DrumGizmo XML folders.
* [x] **Phase 7.5 — Codebase Modernization & Build Improvements**:
  * **C++20 Standard**: Updated from C++17 to C++20 across the project.
  * **Centralized Constants**: New `src/core/Config.h` with single source of truth for all compile-time constants (bus counts, voice limits, ring buffer sizes, etc.).
  * **Build System Cleanup**: Deduplicated CMake configuration, removed stale standalone definitions.
* [x] **Phase 8 — Cross-Platform Port (Windows)**:
  * Windows 10/11 support: **VST3 + Standalone** (GlorpDrums + GlorpKitEditor) with WASAPI audio backend.
* [x] **Phase 8.5 — OBS & Stream Clean Audio Output (Standalone Only)**:
  * Lock-free pre-click broadcast bridge routing Drums + Backing Track (excluding metronome click) to secondary audio devices (VB-Audio Cable, VoiceMeeter) and Out 3/4 bus mirror.
  * 1-Click PipeWire/PulseAudio virtual sink (`GlorpDrums_OBS_Clean`) creation for Linux streamers.
  * Tactile `Listen Clean` monitor mode in the Practice tab for rapid drum/backing balance checks.
  * Linux: **VST3 + LV2 + Standalone** (GlorpDrums + GlorpKitEditor) with ALSA/JACK backend (unchanged).
  * CLAP support deferred — JUCE 8.x experimental implementation not yet stable.
  * NSIS installer for Windows distribution (VST3 system path registration, Start Menu shortcuts).
* [x] **Phase 8.8 — GlorpKit Studio v3.0, Raw Multi-Mic Mixer & Multi-Note Triggers**:
  * **GlorpKit Studio v3.0**: Complete 4-tab redesign (`MICS`, `SAMPLES`, `STAGE`, `EXPORT`), Smart Folder Import with Shared Stereo vs Piece-Local Close Mic scoping, 32×16 Vel×RR multi-mic matrix, live audition mini-mixer, `.glorpproj` workspace files, and ZIP64 `.glorpkit` v3.0 packaging.
  * **Streamlined Raw Multi-Mic Mixer**: Removed synthetic bleed matrix and forced internal DSP rack in favor of pure unprocessed per-mic playback (Level, Pan, Mute, Solo, Phase Invert) and exclusive per-mic 16-bus DAW routing directly from the Mixer tab.
  * **Multi-Note per Zone**: Assign multiple MIDI notes/pads to any instrument articulation zone with inline removable chips and `+ ADD` / `LEARN`.
  * **Flagship Multi-Mic Kits**: Rebuilt **Premier Signia** (13 mics), **Ludwig Black Cortex** (14 mics), and added **Yamaha Absolute Hybrid** (16 mics, 17,522 WAVs).
* [ ] **Phase 8 — macOS Port** (future):
  * Port standalone applications and plugin formats (VST3, CLAP, **AU / Audio Unit**) to **macOS** with CoreAudio and CoreMIDI support.
  * Universal binary support for macOS (native Apple Silicon ARM64 and Intel x86_64).
  * Automated cross-platform packaging, installer generation, and code signing.
* [ ] **Phase 9 — Internationalization (i18n) & Multi-Language Support**:
  * Localization architecture for dynamic runtime translation across all UI screens, menus, dialogs, and the e-drum setup wizard.
  * Initial translations for Spanish, German, French, Japanese, Portuguese, Chinese, and other languages.
  * Community translation template and localized documentation.

---

## Requirements and Build Instructions

### Prerequisites (Linux)
* CMake 3.22 or higher
* C++20 compatible compiler (GCC 11+ or Clang 14+)
* Linux development headers (ALSA, JACK, FreeType, FontConfig, OpenGL, X11, cURL) & JUCE `8.0.6` (fetched automatically via CMake FetchContent if `libs/JUCE` is absent):
  ```bash
  sudo apt install build-essential cmake pkg-config \
                   libasound2-dev libjack-jackd2-dev libcurl4-openssl-dev \
                   libfreetype-dev libfontconfig1-dev libgl1-mesa-dev \
                   libx11-dev libxcomposite-dev libxcursor-dev \
                   libxext-dev libxinerama-dev libxrandr-dev libxrender-dev
  ```

GlorpDrums supports **ALSA**, **JACK**, and **PipeWire** (via PipeWire-JACK or PipeWire-ALSA). For live e-drum performance, JACK / PipeWire-JACK is recommended for minimum latency.

### Prerequisites (Windows)
* CMake 3.22 or higher
* Visual Studio 2022 (MSVC) with "Desktop development with C++" workload
* JUCE 8.x (fetched automatically via CMake FetchContent if `libs/JUCE` not present)
* NSIS 3.x (optional, for building the installer): `choco install nsis`

GlorpDrums on Windows uses **WASAPI** (shared mode) for audio. ASIO is supported via JUCE if an ASIO driver is present.

### Building (Linux)

1. Configure the build with CMake:
   ```bash
   cmake -B build -DCMAKE_BUILD_TYPE=Release \
         -DGLORP_BUILD_VST3=ON \
         -DGLORP_BUILD_LV2=ON \
         -DGLORP_BUILD_STANDALONE=ON \
         -DGLORP_BUILD_KIT_EDITOR=ON
   ```
2. Compile binaries:
   ```bash
   cmake --build build --config Release -j$(nproc)
   ```

Outputs in `build/` (Linux):
* `GlorpDrums_artefacts/Release/Standalone/GlorpDrums` — Main standalone drum plugin & host application
* `GlorpDrums_artefacts/Release/VST3/GlorpDrums.vst3` — VST3 plugin bundle
* `GlorpDrums_artefacts/Release/LV2/GlorpDrums.lv2` — LV2 plugin bundle
* `GlorpKitEditor_artefacts/Release/GlorpKitEditor` — Standalone GlorpKit Studio graphical kit editor application

### Building (Windows)

1. Open **Developer Command Prompt for VS 2022** (or use `cmd` with `vcvarsall.bat` sourced).
2. Configure the build with CMake:
   ```bat
   cmake -B build -DCMAKE_BUILD_TYPE=Release ^
         -DGLORP_BUILD_VST3=ON ^
         -DGLORP_BUILD_STANDALONE=ON ^
         -DGLORP_BUILD_KIT_EDITOR=ON
   ```
3. Compile binaries:
   ```bat
   cmake --build build --config Release
   ```

Outputs in `build/` (Windows):
* `GlorpDrums_artefacts/Release/Standalone/GlorpDrums.exe` — Main standalone application
* `GlorpDrums_artefacts/Release/VST3/GlorpDrums.vst3` — VST3 plugin bundle (folder)
* `GlorpKitEditor_artefacts/Release/GlorpKitEditor.exe` — Standalone GlorpKit Studio graphical kit editor application

### Windows Installer (NSIS)

To build the NSIS installer (requires NSIS 3.x installed):
```bat
makensis tools/install_windows.nsi
```
Produces `GlorpDrums-Installer.exe` which installs:
* VST3 plugin to `C:\Program Files\GlorpDrums\VST3\` and registers system VST3 path
* Standalone apps to `C:\Program Files\GlorpDrums\bin\`
* Start Menu shortcuts for GlorpDrums and GlorpKit Studio

### Installation

To copy plugin bundles and the standalone binary to your standard user directories (`~/.vst3/`, `~/.lv2/`, and `~/.local/bin/`):
```bash
./tools/install.sh
```

Or to quickly update only the DAW plugin scan folders:
```bash
./tools/install_plugins.sh
```

---

## Drum Kit Locations

GlorpDrums automatically scans the following directories for `.glorpkit` files and DrumGizmo XML manifests:

### Linux
* `~/.glorpdrums/kits/` (Recommended)
* `~/.config/GlorpDrums/kits/`
* `~/DrumGizmo/kits/`
* `~/.local/share/drumgizmo/kits/`
* `~/Documents/drumgizmo/kits/`

### Windows
* `%APPDATA%\GlorpDrums\kits\` (Recommended: `C:\Users\<User>\AppData\Roaming\GlorpDrums\kits\`)
* `%USERPROFILE%\.glorpdrums\kits\` (`C:\Users\<User>\.glorpdrums\kits\`)
* `%USERPROFILE%\Documents\drumgizmo\kits\`

You can also point GlorpDrums to any kit folder on any drive via **FILE $\to$ Scan Custom Folder...** or by setting the `GLORP_KITS_PATH` environment variable (colon-separated on Linux, semicolon-separated on Windows).

---

## License

GlorpDrums is open-source software licensed under the GNU General Public License v3 (GPLv3).
