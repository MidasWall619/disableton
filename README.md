# Disableton

Disableton is an open-source music-making app (a DAW, or "digital audio
workstation") that aims to feel like Ableton Live where your hands notice it
most: session and arrangement views, a mixer, recording, and export.

It is built on a frozen copy of [MAGDA](https://github.com/Conceptual-Machines/magda-core)
(development version as of December 16, 2026, commit `6016c549`), which runs on
the Tracktion audio engine.

## Version 1 goal

One complete song, started, arranged, mixed and exported in Disableton without
opening Live, that reopens the next day exactly as it was left.

The plan runs for three weeks, from December 17, 2026 to January 6, 2027:

1. **Make it ours:** build on the Mac, load our plug-ins, record audio and MIDI,
   add Live's shortcuts, give it our name and icon.
2. **Make it feel like Live:** beats warping for drums, exclusive arm and solo,
   automation override, gate launch, a default starting song.
3. **Make a song:** finish a real song, fixing only what gets in the way.

## Ground rules

- MAGDA's code stays frozen. Single fixes are copied over only when needed.
- Our code lives in our own files. Changes inside MAGDA's files stay small and marked.
- Extras (AI features, update check) are switched off or hidden, not deleted.

## Status

Week 1 in progress. MAGDA is imported (frozen at `6016c549`, see
[MAGDA-README.md](MAGDA-README.md) for MAGDA's own notes), renamed to Disableton with
its own icon, AI chat and stem splitting hidden, the update check off, and Live's
keys in place. Our code and the list of every change to MAGDA's files are in
[disableton/](disableton/README.md).

## Trying it

Every pull request and every change to `main` builds a Mac app you can download.
[disableton/PLAYTEST.md](disableton/PLAYTEST.md) walks through installing and testing it.

## Building it yourself

On a Mac with Xcode, Homebrew, `ninja` and `cmake`:

```bash
make setup                     # fetch the submodules
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DMAGDA_LOCAL_LLM=OFF -DMAGDA_HAVE_CLAP=OFF -DMAGDA_BUILD_TESTS=OFF
cmake --build build --target magda_daw_app
open build/magda/daw/magda_daw_app_artefacts/Release/Disableton.app
```

## License

Disableton is released under the GNU General Public License v3.0, the same
license as MAGDA, which it is built from. See [LICENSE](LICENSE).
