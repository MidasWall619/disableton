# Disableton's own code

Everything Disableton adds to MAGDA lives in this folder. MAGDA builds it in as an
extension (see `cmake/MagdaExtensions.cmake`), and the top-level `CMakeLists.txt`
names this folder in `MAGDA_EXTENSION_DIRS` by default.

| File | What it does |
| --- | --- |
| `src/DisabletonExtension.cpp` | Names the app "Disableton", with our version and source link |
| `include/disableton/Disableton.hpp` | The switches for what version 1 hides |
| `include/disableton/LiveKeymap.hpp` | Live's default keys, for the commands MAGDA also has |
| `assets/app_icon.png` | Our icon (1024x1024) |
| `tests/test_disableton.cpp` | Tests for all of the above, run with MAGDA's own tests |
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
| `tests/ui/test_panel_tab_persistence.cpp` | Those tests still drive MAGDA's layout with its AI chat tab |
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
| F1, F2 | Nothing yet (Live uses F1 to F8 to switch tracks on and off) | Live view, Arrange view |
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

Still to decide: Cmd+B (Live's draw mode; MAGDA renders the clip), Cmd+M (Live's MIDI map
mode; MAGDA adds a marker), and F1 to F8 track switches, which need new code.
