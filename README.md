# Project Goku 3D

A desktop companion that runs along the bottom of your screen. Click Goku to power up, or hold for three seconds and release to fire a Kamehameha.

## Choose your platform

| Platform | File | What to do |
| --- | --- | --- |
| **Windows 10 (1703 or later) or Windows 11, x64** | [Goku3D.exe](https://github.com/Adit-Cod/Project-Goku-Desktop/releases/download/v1.1.0/Goku3D.exe) or [Goku3D-Windows-x64.zip](https://github.com/Adit-Cod/Project-Goku-Desktop/releases/download/v1.1.0/Goku3D-Windows-x64.zip) | Double-click the executable. If you downloaded the ZIP, extract it first. |
| **macOS 13 Ventura or later, Apple silicon or Intel** | [Goku3D-macOS-universal.zip](https://github.com/Adit-Cod/Project-Goku-Desktop/releases/download/macos-v1.0.0/Goku3D-macOS-universal.zip) | Extract the ZIP and move **Goku 3D.app** to **Applications**. |

Find the downloads under **Assets** on their release pages. [Windows v1.1.0](https://github.com/Adit-Cod/Project-Goku-Desktop/releases/tag/v1.1.0) · [macOS v1.0.0](https://github.com/Adit-Cod/Project-Goku-Desktop/releases/tag/macos-v1.0.0)

## Run on Windows

1. If Goku is already running, right-click the tray icon and choose **Exit**. If sign-in launch was enabled and you're moving the executable, turn it off in the old copy before exiting.
2. Open **Goku3D.exe**. The app is portable and unsigned.
3. Click Goku to power up. To fire a Kamehameha, hold the left mouse button on him until **Release!** appears, then let go.
4. Right-click Goku or use his notification-area icon for settings and idle animations. Look under the hidden icons arrow if you don't see him in the tray.

## Run on macOS

1. Extract the macOS ZIP, move **Goku 3D.app** to **Applications**, and open it.
2. If macOS blocks the first launch, follow the [Mac installation guide](docs/install-macos.md) for the **Open Anyway** prompt. The release uses an ad hoc signature.
3. Open the **lightning bolt** in the menu bar for controls, **Open at Login**, or **Quit Goku 3D**.

[Watch the original macOS motion preview](docs/previews/Goku-macOS-preview.mp4).

## Share with someone

Share this page so friends can choose the Windows or macOS download. You can also send the ZIP for their platform directly.

## Controls

| Feature | Behavior |
| --- | --- |
| Power up | Goku plants his feet, charges with a soft chime and runs faster with a glowing aura. Successive clicks cycle through gold, blue and silver. Each click restarts the six-second timer. |
| Kamehameha | Hold the left mouse button on Goku until the ring fills and **Release!** appears at three seconds. Release to turn Super Saiyan and fire toward the longer side of his current screen. The beam lets clicks through. Releasing between 0.35 and 3 seconds cancels the charge. |
| Random idles | Goku occasionally stops to look toward the pointer and salute, shadowbox, meditate in midair or stretch. Use **Random idles** to turn these breaks off. **Look and salute**, **Shadowbox** and **Meditate** play on demand from the menu. |
| Focus for 25 minutes | Keeps the gold form and a countdown visible. Clicks can temporarily take him to higher forms. The timer keeps counting while hidden. Select **End focus session** to stop early. |
| Movement reminders | Optional eight-second push-up breaks every 45 minutes of visible activity. Reminders wait until boosts and focus sessions finish. **Do push-ups** starts a set immediately. The timer does not monitor your keyboard or mouse. |
| Motivational quotes | Optional short messages appear during boosts and idle animations. |
| Size and sound | Choose small, medium or large. Small is about 100 logical pixels tall. Toggle sound to mute all effects. |
| Monitors | By default Goku travels through the work areas in left-to-right order. Switch off **Run across monitors** on Windows or **Run across displays** on macOS to stay on the primary screen. |
| Fullscreen | When the foreground app's client area covers a monitor, Goku hides on all screens and returns afterward. Some apps report different window bounds. |
| Pause and hide | Use the Windows tray icon or Mac menu bar icon to resume or quit. Clicks on fully transparent areas pass through to the desktop. |
| Launch at sign-in | Off by default. Use **Launch at sign-in** on Windows or **Open at Login** on macOS to start Goku automatically. |

On Windows, size, sound, quotes, reminders, random idles and monitor preferences are shared with the earlier widget in `HKCU\Software\GokuRunner`. The optional sign-in entry is `GokuRunner` under the current user's Windows Run key. To remove the widget, turn off launch at sign-in, exit from the tray and delete the executable.

## Build and test

### Windows from Linux

The repository includes the indexed model, animation clips, icon and sound effects. From the source root on Linux, with Zig 0.14.1 and a C++17 compiler:

```sh
./build.sh
./test.sh
```

Set `ZIG` to the compiler path if needed. The result is `dist/Goku3D.exe`. The native renderer in `src/model.h` interpolates mesh poses, applies camera and lighting transforms, rasterizes the geometry with a depth buffer, and draws outlines and an animated aura. It caches the repeating stride for the current size and form. The Windows host uses a layered window and native tray menu. All assets are embedded.

### macOS

On a Mac with Xcode or the Xcode Command Line Tools, run:

```sh
./test.sh
./build-macos.sh
```

The script creates and verifies a universal app bundle in `dist/Goku 3D.app` and packages it in `dist/Goku3D-macOS-universal.zip`. The AppKit host uses `NSScreen.visibleFrame` to account for the Dock. The app shares the model, renderer, and animation controller with Windows.

The portable tests exercise timing, escalation, focus, reminders, simulated monitor transitions, mesh validation, transparency, mirroring, all fourteen animation clips, hold timing, cancellation, recovery and beam rendering. On Windows, check mouse clicks, transparent areas, tray resume, audio, entering and leaving fullscreen, differing monitor scales, and clean exit.

## Optional regeneration

The procedural adult model is in `art/model/scene.py`. Regeneration needs Python 3, NumPy, SciPy, Pillow, a C++17 compiler and FFmpeg with libx264 for the demo. Run from the source root:

```sh
mkdir -p dist
python art/model/export.py
g++ -O3 -std=c++17 art/demo.cpp -o dist/demo
python art/extras.py
python art/moves_audio.py
./build.sh
./test.sh
python art/demo.py
```

The demo composites actual renderer output over a simulated desktop with scripted clicks. Its wallpaper, cursor and taskbar are illustrative. The executable leaves the user's wallpaper and taskbar unchanged.
