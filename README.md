# TinyJiggler

Tiny programs that stop Windows from sleeping or locking while you're away. There are two, and they do the same job:

- `TinyJigglerLite.exe` (3 KB) has no window, no tray icon and no settings. Run it to start, run it again to stop.
- `TinyJigglerTrayLib.exe` (13 KB) puts a small mouse icon in the tray, so you can see that it's on and pause it from a menu.

Get them from the [Releases](https://github.com/waitingate/tinyjiggler/releases) page, or take the exe straight from this repo. There's nothing to install.

## Using Lite

Double-click `TinyJigglerLite.exe`. Nothing shows up. That's normal, it's running.

Double-click it again to stop it. You'll get a "TinyJiggler stopped." message.

Not sure if it's on? Open Task Manager, go to Details, and look for `TinyJigglerLite.exe`.

## Using the tray version

Double-click `TinyJigglerTrayLib.exe`. A small mouse icon shows up in the taskbar corner, next to the clock. Windows 11 may hide new icons behind the ^ arrow there; to keep it in view, turn it on under Settings > Personalization > Taskbar > Other system tray icons.

Click the icon, left or right, for the menu. "Jiggling" is ticked while it's on; click it to pause, and again to resume. While paused, the green mouse turns grey, its tooltip says "TinyJiggler: paused", and Windows sleeps and locks as usual. Exit quits.

Only one copy runs at a time: starting it again just tells you it's already running. If Explorer restarts, the icon comes back by itself.

The tray icon and menu come from [wintray](https://github.com/waitingate/wintray), a small tray icon library in C. The `wintray/` folder is a copy of its v1.5.1 release.

## Starting with Windows

Press Win+R, type `shell:startup`, and drop a shortcut to the exe in that folder. It checks right away when it starts, so it works even if you've already walked away by then.

If you put Lite there, keep in mind that running it again by hand stops the copy that started with Windows.

## What it actually does

First it tells Windows not to sleep or turn the screen off (`SetThreadExecutionState`). Then it keeps an eye on how long you've been idle. After 30 seconds with no keyboard or mouse input, it nudges the mouse 4 pixels, and 4 pixels back the next time, so the pointer doesn't drift off. That resets Windows' idle timer: no screensaver, no auto-lock, and apps that go by Windows idle time won't mark you as Away.

While you're using the PC it does nothing at all. It just sleeps until the earliest moment you could hit 30 seconds idle, and the tray version doesn't wake up at all while paused. Once it has started, it hands back the memory Windows used to start it, so Task Manager shows it at about 0.25 MB (Lite) or 0.35 MB (tray).

The tray version also turns off the input method (IME) for itself. Otherwise opening the menu would make Windows load its text-input support into it: about 40 DLLs, 10 threads and 4 MB that stay until it exits.

Lite stops by running a second copy. Both copies share a named event, so the new one tells the old one to quit, then quits too. Once it exits, Windows is allowed to sleep again. A copy started as administrator can only be stopped by a second copy that also runs as administrator; a normal copy tells you so.

## Changing the timing

The two settings are at the top of `tinyjiggler_lite.cpp` and of `tinyjiggler_traylib.cpp`. Each file has its own copy, so change the one you use:

```cpp
constexpr DWORD kIdleSeconds = 30; // jiggle after this long idle; keep below your screensaver/lock time
constexpr int   kMovePixels  = 4;  // size of the nudge; 0 = Zen mode (pointer never moves)
```

Keep `kIdleSeconds` lower than your screensaver or lock timeout. It has to be at least 1: with 0 the build stops with an error, since it would nudge the mouse nonstop. Setting `kMovePixels` to 0 still works, because Windows counts a zero-pixel move as input. The pointer just stays put.

## Building

You need 64-bit MinGW-w64 (MSYS2 or WinLibs both work). Double-click `build_lite.bat` or `build_traylib.bat`. If g++ isn't on your PATH or in `C:\mingw64\bin`, set `GCC_DIR` at the top of the file to the folder that has `g++.exe` first.

Both are built without the C runtime, which is why they're so small. Lite by hand:

```
g++ -std=c++17 -Os -s -nostdlib -nostartfiles -e Start -Wl,--subsystem,windows -Wl,--gc-sections -fno-exceptions -fno-rtti -fno-asynchronous-unwind-tables -fno-stack-protector -o TinyJigglerLite.exe tinyjiggler_lite.cpp -lkernel32 -luser32
```

The tray version also compiles `wintray/wintray.c` and the icons in `tinyjiggler_traylib.rc` (with windres, which comes with MinGW-w64). `build_traylib.bat` has the commands.

## Good to know

- SmartScreen will probably complain the first time, since the exes aren't signed. Click "More info" then "Run anyway", or build them yourself.
- While a program running as administrator is the window in front, Windows blocks the fake mouse move. The PC still won't sleep, but it may lock. Running TinyJiggler as administrator avoids that.
- It won't stop you from locking the PC yourself with Win+L.
- If it's a work laptop, check your IT policy first.

## License

MIT, see [LICENSE](LICENSE). `wintray/` is MIT too, see [wintray/LICENSE](wintray/LICENSE).
