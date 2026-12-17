# Disableton's own code

Everything Disableton adds to MAGDA lives in this folder. MAGDA builds it in as an
extension (see `cmake/MagdaExtensions.cmake`), and the top-level `CMakeLists.txt`
names this folder in `MAGDA_EXTENSION_DIRS` by default.

| File | What it does |
| --- | --- |
| `src/DisabletonExtension.cpp` | Names the app "Disableton"; F1-F8 track keys; Transport > Re-Enable Automation |
| `include/disableton/Disableton.hpp` | The switches: what version 1 hides, exclusive solo/arm, automation override |
| `include/disableton/LiveKeymap.hpp` | Live's default keys, for the commands MAGDA also has |
| `include/disableton/TrackActivators.hpp` | Which tracks F1 to F8 switch on and off |
| `include/disableton/Automation.hpp` | Re-Enable Automation |
| `include/disableton/BeatsStretcher.hpp` | Beats warping for drums, with its hit detector |
| `include/disableton/StretchModes.hpp` | The project-file number for the Beats warp mode (1001) |
| `include/disableton/StartingSong.hpp` | Our starting song, built in each new project |
| `assets/app_icon.png` | Our icon (1024x1024) |
| `tests/test_disableton.cpp` | Tests for all of the above, run with MAGDA's own tests |
| `tools/make_presets.py` | Writes our factory device presets into `resources/presets/Devices/` |
| `PLAYTEST.md` | How to install and try a build, in plain words |

## Changes inside MAGDA's files

Kept small, and each marked with `DISABLETON` so `git grep DISABLETON` finds them all.
Code changes sit behind `#if DISABLETON`, which `CMakeLists.txt` here defines for MAGDA's
app code.

| MAGDA file | Change |
| --- | --- |
| `CMakeLists.txt` | Builds this folder by default |
| `magda/daw/CMakeLists.txt` | App name, bundle id `com.disableton.Disableton`, icon, permission texts |
| `magda/daw/core/UpdateChecker.cpp` | Never checks for MAGDA releases |
| `magda/daw/ui/windows/MenuManager.cpp` | No "Check for Updates" item; "About Disableton" |
| `magda/daw/ui/panels/state/PanelState.hpp` | No AI chat tab in the side panel |
| `magda/daw/ui/components/clips/ClipComponent.cpp` | No "Split into Stems" in the clip menu |
| `magda/daw/ui/windows/MainWindowCommands.cpp` | Applies Live's default keys |
| `magda/daw/core/TrackPropertyCommands.hpp` | Soloing a track unsolos the others unless Cmd is held (undo restores them) |
| `magda/daw/core/TrackManager.cpp` | Arming a track disarms the others unless Cmd is held |
| `magda/daw/core/AutomationManager.cpp` | Moving an automated control by hand switches its lane off (override) |
| `magda/daw/core/ClipTypes.hpp` | A Gate launch mode, saved as 2 |
| `magda/daw/ui/views/ClipSlotButton.hpp` | Launch Mode in the session clip's right-click menu; Gate plays while held |
| `magda/engine/clip/ClipStretcher.cpp` | The Beats warp mode picks our stretcher |
| `magda/engine/CMakeLists.txt` | The engine may include `disableton/` headers |
| `magda/daw/ui/panels/content/inspector/clip/ClipInspectorSections.cpp`, `AudioClipPropertiesContent.cpp` | "Beats" in the warp mode menus |
| `magda/daw/ui/panels/FooterBar.cpp` | No Local LLM / Sample Analyzer status icons |
| `magda/daw/project/ProjectManager.cpp` | A new project runs our starting-song hook |
| `tests/ui/test_panel_tab_persistence.cpp` | Those tests still drive MAGDA's layout with its AI chat tab |
| `magda/devices/faust/effects/Filter.hpp`, `Filter.cpp` | Filter: LFO (free or synced, six shapes), envelope follower, sidechain key, slopes named in dB |
| `magda/devices/faust/CompiledEffect.hpp`, `.cpp` | `dspReadsSidechain()`: a device can read its key itself |
| `magda/daw/audio/plugins/compiled/MagdaFilterCompiledPlugin.cpp` | Names for the Filter's new controls |
| `magda/daw/ui/components/chain/compiled/CompiledFilterCurveView.cpp` | Filter knob pages (Filter, Slope, LFO, Speed, Env, Key); the curve follows the LFO |
| `tests/dsp/test_filter_modulation.cpp`, `tests/CMakeLists.txt` | Tests for the Filter's modulation |
| `magda/devices/faust/effects/BusCompressor.hpp`, `.cpp` | Our Bus Compressor (stepped ratio and times, Auto release, Range, soft clip, sidechain) |
| `magda/devices/CMakeLists.txt`, `PortableModule.cpp` | Build and list the Bus Compressor; the Hybrid Reverb; the Bitcrusher's new controls; the Echo |
| `magda/daw/audio/plugins/compiled/MagdaBusCompressorCompiledPlugin.*`, `CompiledPluginRegistry.cpp`, `magda/daw/audio/CMakeLists.txt` | The Bus Compressor in the app's browser (Dynamics) |
| `magda/daw/ui/components/chain/compiled/CompiledBusCompressorView.*`, `CompiledPluginPresentation.cpp`, `chain/CMakeLists.txt` | Its gain-reduction meter and knob pages |
| `tests/dsp/test_bus_compressor.cpp` | Tests for the Bus Compressor; the Hybrid Reverb; the Bitcrusher's new controls |
| `magda/devices/faust/effects/HybridReverb.hpp`, `.cpp` | Our Hybrid Reverb: zero-latency convolution with nine synthesised spaces, an 8-line algorithmic reverb (size, decay, diffusion, damping, modulation, freeze), serial or parallel, ducking |
| `MagdaHybridReverbCompiledPlugin.*`, `CompiledHybridReverbView.*` (beside the Bus Compressor's) | The Hybrid Reverb in the browser (Reverb), its decay picture and knob pages |
| `tests/dsp/test_hybrid_reverb.cpp` | Tests for the Hybrid Reverb; the Bitcrusher's new controls |
| `magda/daw/audio/faust_dsp/compiled/distortion/magda_bitcrusher.dsp`, `magda/devices/faust/effects/Bitcrusher.*` | Bitcrusher: any rate (fractional clock), Jitter, Dither, Pre Filter, Warm curve |
| `magda/daw/ui/components/chain/compiled/CompiledBitcrusherEditorView.cpp` | Bitcrusher knob pages |
| `tests/dsp/test_bitcrusher_depth.cpp` | Tests for the Bitcrusher's new controls |
| `magda/devices/faust/effects/Echo.hpp`, `.cpp` | Our Echo: free or synced times per side, Link, Ping Pong, a tape loop with Low/High Cut, Drive, Wobble, Ducking, Freeze |
| `MagdaEchoCompiledPlugin.*`, `CompiledEchoView.*` (beside the Bus Compressor's) | The Echo in the browser (Delay), its repeats picture and knob pages |
| `tests/dsp/test_echo.cpp` | Tests for the Echo |
| `magda/devices/midi/MidiTools.hpp`, `.cpp` (new), `magda/devices/CMakeLists.txt` | Our MIDI tools: Transpose, Scale, Velocity, Note Length, Random |
| `magda/daw/audio/plugins/MidiToolPlugins.hpp` (new), `BaseDevicePack.cpp`, `magda/daw/audio/CMakeLists.txt` | The MIDI tools in the browser (MIDI) |
| `tests/dsp/test_midi_tools.cpp` | Tests for the MIDI tools |
| `tests/dsp/test_factory_presets.cpp` | Every factory preset reads and fits its device |
| `tests/device_param_schema.txt` | The Filter's new controls, after its old ones; the Bus Compressor; the Hybrid Reverb; the Bitcrusher's new controls; the Echo; the MIDI tools |
| `resources/presets/Devices/` | Our factory presets (made by `tools/make_presets.py`) |
| `.gitattributes` | The Chinese UI font is a plain file, not Git LFS |
| `.github/magda-workflows-off/` | MAGDA's GitHub automations, Dependabot and CODEOWNERS, moved so they don't run |

## Switched off by build settings

The Mac build (`.github/workflows/mac-build.yml`) configures with `MAGDA_LOCAL_LLM=OFF`
(local AI models and speech to text) and `MAGDA_HAVE_CLAP=OFF` (AI sound search). MAGDA's
remote control stays off, as MAGDA ships it.

## Live's keys

Mac keys shown; Cmd is Ctrl on Windows and Linux.

| Key | Does | Was in MAGDA |
| --- | --- | --- |
| Tab | Switch Session / Arrangement | Cycled Live, Arrange and Mix views |
| F1 to F8 | Switch tracks 1 to 8 on and off (return tracks not counted) | F1-F3 switched views |
| Cmd+Alt+M | Mixer view | F3 |
| Cmd+L | Loop the selection | Toggle clip loop (now Cmd+Shift+L) |
| Cmd+U | Quantize | Q |
| Cmd+T, Cmd+Shift+T | New track (MAGDA tracks take audio and MIDI) | Cmd+Shift+T made a group track |
| Cmd+G | New group track | Cmd+Shift+T |
| Cmd+I | Insert time | none |
| F9 | Record | none |
| Home, End | Go to start, go to end | none |
| = and - | Zoom in and out (H and G still work) | H, G |

Unchanged because they already match Live: Space, Cmd+Z, Cmd+Shift+Z, Cmd+X/C/V, Cmd+D,
Cmd+E (split), Cmd+J (join), Cmd+A, 0 (clip on/off), Delete, Cmd+N/O/S, Cmd+comma.

Still to decide: Cmd+B (Live's draw mode; MAGDA renders the clip) and Cmd+M (Live's MIDI map
mode; MAGDA adds a marker).

## Feels like Live

- **Exclusive solo and arm.** Soloing or arming a track turns the others off. Hold Cmd (Ctrl)
  to add to them instead. Undo brings back the solos a click turned off.
- **Automation override.** Moving an automated control by hand, without recording, stops its
  automation from playing: the lane switches off and the control turns grey. Transport >
  Re-Enable Automation switches every overridden lane back on. A click that moves nothing
  overrides nothing, and Write, Touch and Latch recording work as before.
- **Gate launch.** Right-click a session clip, Launch Mode > Gate. The clip plays while you hold
  its launch button and stops when you let go. Trigger and Toggle are in the same menu.
- **Beats warping.** Pick "Beats" as a clip's warp (stretch) mode. Each drum hit plays at its own
  speed, starting where the song's tempo puts it, so hits stay sharp slower or faster than the
  file. Slower leaves a short gap after each hit; faster cuts each hit short with a quick fade.
  Hits are found as the audio plays, nothing to analyse first. It adds half a second of latency,
  which the engine lines up with the other tracks, and it can't transpose: a clip with a pitch
  change falls back to Signalsmith. Songs that use Beats or Gate won't open the same in MAGDA.
- **Starting song.** The app opens, and File > New makes, a song with Drums (Drum Grid), Bass
  and Keys (Poly Synth), an empty Audio track, and returns A Reverb and B Delay. Every track has
  both sends, turned all the way down. It is untitled, so saving asks for a name.
