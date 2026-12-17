# Disableton on iPhone, iPad and Android

Test builds of the same app for phones and tablets. Early days: the desktop screen layout is
shown as it is, so an iPad or a phone held sideways works best for now.

## iPhone and iPad

`.github/workflows/ios-build.yml` builds an unsigned `Disableton.ipa` and keeps the newest one at
<https://github.com/MidasWall619/disableton/releases/download/ios-latest/Disableton.ipa>.

Apple only runs apps it has seen signed. Without a paid developer account, AltStore
(<https://altstore.io>) signs the app with your own Apple ID on your Mac. That signature lasts
7 days; AltStore renews it by itself whenever the Mac and the iPhone share Wi-Fi.

What differs from the desktop build:

- No VST3, LV2 or ARA plug-ins (Apple doesn't allow them on iPhone); every built-in device works.
- No plug-in scanner helper (phones can't start a second program).
- Faust devices typed in at runtime use Faust's interpreter: iOS forbids the JIT the desktop uses.

## Android

`.github/workflows/android-build.yml` builds `Disableton.apk` for 64-bit ARM phones and tablets,
kept at <https://github.com/MidasWall619/disableton/releases/download/android-latest/Disableton.apk>.
Open that link on the phone and allow installing from the browser when asked.

`android/` is a small Gradle project: JUCE's Java classes (from the JUCE submodule) plus the whole
app as one native library, `libjuce_jni.so`, built by the repository's own `CMakeLists.txt`.
JUCE's CMake support doesn't cover Android apps, so this stands in for the Projucer's exporter.
The NDK has no libxml2, so Android builds one from source (top-level `CMakeLists.txt`).

## Game controller (Android, AYN Thor)

`src/AndroidGamepad.cpp` and `GamepadActivity.java` make the built-in controller a MIDI input
named "Game Controller", on channel 1, learnable like any port (`include/disableton/GamepadMidi.hpp`):

| Control | MIDI |
| --- | --- |
| A | Shows or hides automation lanes |
| B | Bounces in place: the selected MIDI clips, or every MIDI clip on the selected track |
| X | Undo |
| Y | Quantize the selection |
| L1 | Splits the clip at the cursor (same as Cmd+E) |
| L2 | Stop (playback or recording) |
| R2 | Record |
| L3 | Note 36 (kick) |
| R1 | CC 20: 127 while held, 0 on release, for MIDI Learn |
| Left stick | Pitch bend sideways; CC 1 up, CC 2 down |
| Right stick | CC 16 (X), CC 17 (Y), centred at 64 |
| Analog triggers | CC 18, CC 19 |
| R3 | Kept for switching the bottom screen (mixer / browser) |
| D-pad, Start, Select | Ordinary keys |

## USB keyboard and MIDI

A class-compliant USB MIDI keyboard plugs straight into a USB-C iPhone (15 or newer) or, through
a USB OTG adapter, into an Android phone. Its plain keystrokes reach the app like a desktop keyboard.
