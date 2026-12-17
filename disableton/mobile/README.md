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

Coming next: an `.apk` download link.

## USB keyboard and MIDI

A class-compliant USB MIDI keyboard plugs straight into a USB-C iPhone (15 or newer) or, through
a USB OTG adapter, into an Android phone. Its plain keystrokes reach the app like a desktop keyboard.
