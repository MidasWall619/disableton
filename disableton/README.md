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
| `include/disableton/Layout.hpp` | Where the panels sit, the default theme, scanning on launch |
| `include/disableton/AbletonPlugins.hpp` | Finds the custom plug-in folders set in Ableton Live's preferences |
| `include/disableton/StockPlugins.hpp`, `packaging/stock_plugins.sh` | Your own plug-ins, built and packed into every download |
| `stock-plugins/mac/` | The Vigilante plug-ins, Mac only (finished files, no source here) |
| `include/disableton/Honeycomb.hpp` | The faint honeycomb behind the transport and device chain, drawn once and kept as a picture |
| `assets/black-cat-splash.svg` | Our black cat on the splash screen and About box (eyes pulse on the beat) |
| `assets/themes/wasp.json` | Our colour theme, Wasp: yellow on dark purple |
| `assets/app_icon.png` | Blank placeholder icon (1024x1024) until our logo is ready |
| `tests/test_disableton.cpp` | Tests for all of the above, run with MAGDA's own tests |
| `tools/make_presets.py` | Writes our factory device presets into `resources/presets/Devices/` |
| `PLAYTEST.md` | How to install and try a build, in plain words |
| `mobile/README.md` | The iPhone, iPad and Android builds |

## Changes inside MAGDA's files

Kept small, and each marked with `DISABLETON` so `git grep DISABLETON` finds them all.
Code changes sit behind `#if DISABLETON`, which `CMakeLists.txt` here defines for MAGDA's
app code.

| MAGDA file | Change |
| --- | --- |
| `CMakeLists.txt` | Builds this folder by default |
| `CMakeLists.txt` | `MAGDA_MOBILE` for iPhone/iPad and Android builds |
| `magda/daw/audio/DevicesDependencies.cmake` | `MAGDA_FAUST_HOST_COMPILER`, iOS architectures for libfaust |
| `magda/daw/audio/ara/AraDocument.cpp`, `AraHostControllers.cpp`, `magda/daw/engine/host/AraTrackEditing.cpp` | Build to nothing (or stubs) where JUCE has no ARA hosting |
| `magda/daw/CMakeLists.txt` | App name, bundle id `com.disableton.Disableton`, icon, permission texts, iPhone/iPad settings, no scanner copy on phones |
| `magda/daw/ui/panels/content/MediaExplorerContent.*` | `onFileChosen`: the Thor's bottom-screen browser loads a double-clicked file instead of previewing it |
| `magda/daw/engine/PluginService.cpp` | Phones: the user's own plug-ins, compiled in, join the plug-in list (`BuiltInPlugins.hpp`) |
| `magda/daw/magda_daw_main.cpp` | Android: keeps `juce_CreateApplication` exported, which JUCE looks up at start |
| `magda/daw/core/UpdateChecker.cpp` | Never checks for MAGDA releases |
| `magda/daw/ui/windows/MenuManager.cpp` | No "Check for Updates" item; "About Disableton" |
| `magda/daw/ui/panels/state/PanelState.hpp` | No AI chat tab in the side panel |
| `magda/daw/ui/components/clips/ClipComponent.cpp` | No "Split into Stems" in the clip menu; every bounce and render item gathered in one Bounce submenu |
| `magda/daw/core/ClipCommands.hpp`, `magda/daw/audio/ClipCommands.cpp` | Bounce to Sampler (a new track whose Sampler plays the bounce) and Save as Sample (to the library or a chosen file) |
| `ClipComponent.hpp`, `TrackContentPanel.*`, `MainView.*`, `magda/daw/ui/windows/MainWindow.cpp` | Carry the Bounce submenu's new items to the app, which runs them |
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
| `TrackContentPanel.*`, `TimelineComponent.*` | A trackpad pinch zooms the arrangement; a click (also on a clip) moves the playhead while stopped |
| `LoopMarkerInteraction.*`, `TimeRuler.*`, `TimelineComponent.cpp` | Loop flags snap to a finer grid, Option or Cmd drags them freely, a grabbed flag doesn't jump |
| `WaveformGridComponent.*`, `WaveformEditorContent.*` | A click on the clip editor's waveform moves the playhead there |
| `magda/daw/ui/components/chain/compiled/CompiledFilterCurveView.cpp` | Filter knob pages (Filter, Slope, LFO, Speed, Env, Key); the curve follows the LFO |
| `tests/dsp/test_filter_modulation.cpp`, `tests/CMakeLists.txt` | Tests for the Filter's modulation |
| `magda/devices/faust/effects/BusCompressor.hpp`, `.cpp` | Our Bus Compressor (stepped ratio and times, Auto release, Range, soft clip, sidechain) |
| `magda/devices/CMakeLists.txt`, `PortableModule.cpp` | Build and list the Bus Compressor; the Hybrid Reverb; the Bitcrusher's new controls; the Echo; the Auto Pan |
| `magda/daw/audio/plugins/compiled/MagdaBusCompressorCompiledPlugin.*`, `CompiledPluginRegistry.cpp`, `magda/daw/audio/CMakeLists.txt` | The Bus Compressor in the app's browser (Dynamics) |
| `magda/daw/ui/components/chain/compiled/CompiledBusCompressorView.*`, `CompiledPluginPresentation.cpp`, `chain/CMakeLists.txt` | Its gain-reduction meter and knob pages |
| `tests/dsp/test_bus_compressor.cpp` | Tests for the Bus Compressor; the Hybrid Reverb; the Bitcrusher's new controls |
| `magda/devices/faust/effects/HybridReverb.hpp`, `.cpp` | Our Hybrid Reverb: zero-latency convolution with nine synthesised spaces (direct head, then 256- and 2048-sample partitions), an 8-line algorithmic reverb (size, decay, diffusion, damping, modulation, freeze), serial or parallel, ducking |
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
| `magda/devices/faust/effects/AutoPan.hpp`, `.cpp` | Our Auto Pan: pan or tremolo, free or synced LFO locked to the song, Phase, Offset, Smooth |
| `MagdaAutoPanCompiledPlugin.*`, `CompiledAutoPanView.*` (beside the Bus Compressor's) | The Auto Pan in the browser (Modulation), its level curves and knob pages |
| `tests/dsp/test_auto_pan.cpp` | Tests for the Auto Pan |
| `magda/daw/audio/faust_dsp/compiled/dynamics/magda_gate_expander.dsp`, `magda/devices/faust/effects/GateExpander.*` | Gate: sidechain key, Hold, Flip (duck), Key Filter |
| `MagdaGateExpanderCompiledPlugin.cpp`, `CompiledGateCurveView.cpp` | Their names, description and knob pages |
| `tests/dsp/test_gate_key.cpp` | Tests for the Gate's new controls |
| `magda/daw/audio/faust_dsp/compiled/modulation/magda_phaser.dsp`, `magda/devices/faust/effects/Phaser.*`, `MagdaPhaserCompiledPlugin.cpp`, `CompiledPhaserCurveView.cpp` | Phaser: tempo Sync and Division, knob pages |
| `magda/devices/faust/effects/Shaper.hpp` (new) | Anti-aliased soft, warm and hard shapers for our native devices |
| `magda/devices/faust/effects/KitBus.*`, `Overdrive.*` | Our Kit Bus (glue, drive, transients, damp, tuned boom) and Overdrive (tight, drive, shape, tone) |
| `MagdaKitBusCompiledPlugin.*`, `MagdaOverdriveCompiledPlugin.*`, `CompiledDriveViews.*` | Both in the browser (Dynamics, Distortion), their curve and knob pages |
| `tests/dsp/test_kit_bus.cpp`, `test_overdrive.cpp` | Tests for both |
| `magda/devices/faust/effects/Repeater.*`, `MagdaRepeaterCompiledPlugin.*`, `CompiledRepeaterView.*` | Our Repeater (beat repeat): interval, offset, grid, gate, chance, variation, decay, hold; in the browser under Delay |
| `tests/dsp/test_repeater.cpp` | Tests for the Repeater |
| `magda/devices/faust/effects/Looper.*`, `MagdaLooperCompiledPlugin.*`, `CompiledLooperView.*` | Our Looper: record, play, overdub, stop, clear; free or bar length; speed, reverse, feedback |
| `tests/dsp/test_looper.cpp` | Tests for the Looper |
| `magda/devices/spectral/SpectralTools.*` (new), `magda/devices/CMakeLists.txt` | Our Freeze (spectral hold and blur) and Vocoder (sidechain, noise or buzz carrier; bands, formant) |
| `magda/daw/audio/plugins/SpectralToolPlugins.hpp` (new), `BaseDevicePack.cpp`, `magda/daw/audio/CMakeLists.txt` | Both in the browser (Spectral) |
| `tests/dsp/test_spectral_tools.cpp` | Tests for both |
| `magda/devices/faust/effects/Resonators.*`, `MagdaResonatorsCompiledPlugin.*`, `CompiledResonatorsView.*` | Our Resonators: five tuned strings in a chord, decay, brightness, spread (browser: Filter) |
| `tests/dsp/test_resonators.cpp` | Tests for the Resonators |
| `magda/devices/faust/effects/Tuner.*`, `MagdaTunerCompiledPlugin.*`, `CompiledTunerView.*` | Our Tuner: YIN pitch detection, note and cents needle, reference A, mute (browser: Utility) |
| `tests/dsp/test_tuner.cpp` | Tests for the Tuner |
| `magda/devices/synth/*` (new), `magda/devices/CMakeLists.txt` | Our instruments: Wavetable (two table oscillators, unison, sub, noise, filter, two envelopes, LFO, glide) and String (waveguide string; pluck, pick, hammer, bow or mallet; stiffness; five bodies) |
| `magda/daw/audio/plugins/SynthPlugins.hpp` (new), `BaseDevicePack.cpp`, `magda/daw/audio/CMakeLists.txt` | Both in the browser (Synth) |
| `tests/dsp/test_wavetable.cpp`, `tests/dsp/test_string.cpp` | Tests for both |
| `tests/dsp/test_factory_presets.cpp` | Every factory preset reads and fits its device |
| `tests/device_param_schema.txt` | The Filter's new controls, after its old ones; the Bus Compressor; the Hybrid Reverb; the Bitcrusher's new controls; the Echo; the MIDI tools; the Auto Pan; the Gate's and Phaser's new controls; the Kit Bus; the Overdrive; the Repeater; the Looper; Freeze; the Vocoder; the Resonators; the Tuner; Wavetable; String |
| `resources/presets/Devices/` | Our factory presets (made by `tools/make_presets.py`) |
| `magda/daw/ui/panels/state/PanelState.hpp` (also) | Browser on the window's left, inspector on the right |
| `magda/daw/core/Config.hpp`, `Config.cpp` | Wasp theme, track headers right of the clips, inspector collapsed; older settings take these up once |
| `magda/daw/ui/themes/UserTheme.cpp`, `magda/daw/CMakeLists.txt` | The Wasp theme and black cat are built in |
| `magda/daw/core/Config.cpp` (also) | Adds Live's custom plug-in folders; scans for new plug-ins on launch |
| `magda/daw/engine/PluginScanCoordinator.cpp` | Also searches the plug-ins packed inside the app (`include/disableton/StockPlugins.hpp`) |
| `magda/daw/engine/plugin_scanner_main.cpp`, `magda/daw/CMakeLists.txt` (also) | The plug-in scanner stays out of the Dock (`packaging/scanner-Info.plist`) |
| `magda/daw/ui/dialogs/Mascot.hpp`, `Mascot.cpp` | The black cat in place of MAGDA Lisa; her eye glow is blurred once and only repaints when it changes |
| `magda/daw/ui/panels/TransportPanel.cpp`, `content/TrackChainContent.cpp` | Honeycomb background |
| `magda/daw/ui/components/timeline/TimelineComponent.cpp`, `TimeRuler.cpp` | A moving playhead repaints only the strips it leaves and enters, not the whole ruler |
| `.gitattributes` | The Chinese UI font is a plain file, not Git LFS |
| `.github/magda-workflows-off/` | MAGDA's GitHub automations, Dependabot and CODEOWNERS, moved so they don't run |

## Switched off by build settings

The Mac build (`.github/workflows/mac-build.yml`) configures with `MAGDA_LOCAL_LLM=OFF`
(local AI models and speech to text) and `MAGDA_HAVE_CLAP=OFF` (AI sound search). MAGDA's
remote control stays off, as MAGDA ships it.

## Layout

Transport across the top. Browser (Plugins, Samples) on the left. Arrangement or Session in the
middle, with track headers to the right of the clips; Session has each track's mixer strip under
its clips and the main output at the far right. Clip editors and the device chain along the
bottom. The inspector is on the right, collapsed to a thin bar until clicked. Colours: Wasp.
A Preferences change to any of these is kept.

## Plug-ins

Disableton loads VST3 and Audio Unit plug-ins (not VST2). It searches the standard folders
(/Library/Audio/Plug-Ins/VST3 and Components, and the same under your home folder), plus any
custom folder set in Ableton Live's preferences that holds VST3s or Audio Units. It checks for
new plug-ins each time it opens.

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
- **Trackpad and clicks.** Pinch to zoom the arrangement around the pointer. A click on a track
  or a clip puts the cursor there, and while stopped play starts from it. A click on the clip
  editor's waveform moves the playhead to that spot; dragging there still zooms.
- **Loop editing.** Loop flags snap to a grid about four times finer than the lines drawn, so
  they move in small musical steps. Hold Option (or Cmd) while dragging to move them freely.
  Snapping is on by default.
