# Play-testing Disableton (week 1)

No coding needed. You need your Mac, your GitHub login, and about an hour.

## 1. Download the app

1. Open the pull request on GitHub and click the **Checks** tab (or open the repository's
   **Actions** tab and click the newest **Mac build** run).
2. Wait until the run has a green tick. A build takes about 15 minutes.
3. Scroll to the bottom of the run page. Under **Artifacts**, click **Disableton-mac**.
   A zip file downloads.
4. Double-click the zip. You get a file ending in `.dmg`. Double-click that.
5. In the window that opens, drag **Disableton** onto the **Applications** folder.

**On Windows 10 or 11:** pick the newest **Windows build** run instead and download
**Disableton-windows**. Unzip it, open the folder inside, and double-click `Disableton.exe`.
If Windows says it protected your PC, click **More info**, then **Run anyway**. If it
complains about a missing `MSVCP140.dll`, run `vc_redist.x64.exe` from the same folder once.
Windows XP, 7 and 8 can't run it.

**On Linux:** pick the newest **Linux build** run and download **Disableton-linux**. Unzip
it, right-click the `.AppImage` file, tick "Allow executing as program" (or run
`chmod +x` on it), then double-click it. Needs a 64-bit Linux from 2024 or newer,
such as Ubuntu 24.04 or Linux Mint 22.

## 2. Open it the first time

The app isn't signed with an Apple developer certificate yet, so your Mac asks once.

1. Open **Applications** and double-click **Disableton**. The Mac says it can't check it.
   Click **Done** (or **OK**).
2. Open **System Settings**, then **Privacy & Security**. Scroll down. Next to the line
   about Disableton, click **Open Anyway**, then confirm with your password or Touch ID.
3. When it asks for the microphone, click **Allow** (needed for recording).

From now on it opens like any other app.

## 3. What to try

Write down anything odd, even small things. A screenshot helps (Shift+Cmd+4).

**It is ours**
- The window title and the menu say Disableton, and the Dock shows the yellow D icon.
- The Help menu has no "Check for Updates", and no AI chat tab appears on the right.

**Plug-ins**
- Open Preferences (Cmd+comma), find the plug-ins page and scan for plug-ins.
- Load Serum 2 on a track, play a few notes, hear sound. Do the same with Kickstart 2 and
  any of our own plug-ins.
- Save the song, quit, reopen it. Each plug-in should come back with its sound.

**Recording**
- Record one audio take (a voice or instrument through your interface or microphone).
- Record one MIDI take with your keyboard.
- Both should sit in time with the metronome.

**Live's keys**
- Tab switches Session and Arrangement. Space plays and stops. F9 records.
- Cmd+E splits a clip, Cmd+D duplicates, Cmd+L loops the selection, Cmd+U quantizes.
- Cmd+T makes a new track. Cmd+G makes a group track. = and - zoom.
- Tell us any Live key you reach for that does the wrong thing.

**Feels like Live (new)**
- It opens with a starting song: Drums, Bass, Keys, Audio, and two returns, A Reverb and B Delay.
- Click Solo on one track, then another: only one stays soloed. Hold Cmd to solo several.
  Arming works the same way.
- F1 to F8 turn tracks 1 to 8 on and off.
- Move a knob that has automation while it plays: the automation stops, and Transport >
  Re-Enable Automation brings it back.
- In Session, right-click a clip, Launch Mode > Gate. It plays only while you hold its button.
- Drop a drum loop in, pick "Beats" as its warp mode, and change the tempo. The hits should stay
  sharp and in time.

**The week 1 check**
- Use it for an hour. Did it crash?
- Save a song, quit, reopen it. Is everything where you left it?

## Your songs

Disableton keeps its settings in the same place MAGDA does, so if MAGDA is also installed
the two share preferences. Try things on a copy of a song, never your only copy.
