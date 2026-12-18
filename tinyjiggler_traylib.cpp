// TinyJiggler (tray library) - keeps Windows awake while you are away.
// The tray icon and menu come from the tray library in wintray/
// (github.com/waitingate/wintray, MIT license) instead of our own Win32 code.
// The library puts the icon back by itself if Explorer restarts.
//
// Tray icon: click it for the menu: "Jiggling" checkbox (pause/resume), Exit.
//
// How it works: tells Windows "don't sleep or turn off the screen", and when you
// have been idle for kIdleSeconds, sends a tiny fake mouse move. That resets
// Windows' idle timer: no screensaver, no auto-lock, no "Away" status.
//
// Build: build_traylib.bat (64-bit MinGW-w64, no C runtime).

#define UNICODE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <imm.h>
#include "wintray/wintray.h"

// ---- Settings: change and rebuild ----
constexpr DWORD kIdleSeconds = 30; // jiggle after this long idle; keep below your screensaver/lock time
constexpr int   kMovePixels  = 4;  // size of the nudge; 0 = Zen mode (pointer never moves)
static_assert(kIdleSeconds > 0, "kIdleSeconds = 0 would jiggle nonstop");
static_assert(kIdleSeconds <= 0xFFFFFFFF / 1000, "kIdleSeconds * 1000 must fit in a DWORD");

constexpr DWORD kLimitMs = kIdleSeconds * 1000;

static bool     on;               // jiggling; Run starts it with SetOn(true)
static UINT_PTR timer;            // the idle check, a thread timer that exists while on

// Milliseconds since the last keyboard/mouse input (yours or ours).
// If the call fails, dwTime stays 0, which counts as idle: it keeps working.
static DWORD IdleMs()
{
    LASTINPUTINFO li{sizeof(LASTINPUTINFO), 0};
    GetLastInputInfo(&li);
    return GetTickCount() - li.dwTime;
}

static void Jiggle()
{
    static bool back;                          // every other nudge goes back, so the pointer doesn't drift
    INPUT in{};
    in.type = INPUT_MOUSE;
    in.mi.dwFlags = MOUSEEVENTF_MOVE;          // relative move; 0,0 still counts as input
    in.mi.dx = in.mi.dy = back ? -kMovePixels : kMovePixels;
    back = !back;
    SendInput(1, &in, sizeof(in));
}

// Give back the memory that starting up and the menu used. Nearly all of it is
// data of Windows' own DLLs, which the idle check never touches again: Task
// Manager shows about 0.35 MB instead of 2.7 MB. Pages come back when needed.
static void Trim()
{
    SIZE_T all = static_cast<SIZE_T>(-1);      // -1, -1: drop as many pages as possible
    SetProcessWorkingSetSize(GetCurrentProcess(), all, all);
}

// The idle check. wintray_loop() runs thread timers, so this runs on the main
// thread, the one that holds the keep-awake state.
static void CALLBACK Tick(HWND, UINT, UINT_PTR, DWORD)
{
    if (!timer)                                // a late tick after a pause: SetTimer with 0
        return;                                // would start a timer that nothing stops
    DWORD wait = kLimitMs;
    DWORD idle = IdleMs();
    if (idle >= kLimitMs)
        Jiggle();                              // you are idle: nudge, check again later
    else
        wait = kLimitMs - idle;                // not yet: sleep until you would be
    SetTimer(nullptr, timer, wait, Tick);      // same timer, next check
}

// ---- Tray icon and menu, described as data for the library ----
static void OnToggle(wintray_menu_item*);
static void OnExit(wintray_menu_item*) { wintray_exit(); }   // ends the loop in Run()

static wintray_menu_item menu[] = {
    // text        disabled checked callback  submenu
    {"Jiggling",   0,       1,      OnToggle, nullptr},
    {"-",          0,       0,      nullptr,  nullptr},
    {"Exit",       0,       0,      OnExit,   nullptr},
    {nullptr,      0,       0,      nullptr,  nullptr},
};
// Icons 1 (on) and 2 (paused) of tinyjiggler_traylib.rc are built into this exe,
// so no .ico file is needed.
static wintray trayIcon{nullptr, nullptr, nullptr, menu, 0};   // SetOn sets tooltip and icon

static void SetOn(bool value)
{
    on = value;
    SetThreadExecutionState(value ? ES_CONTINUOUS | ES_DISPLAY_REQUIRED | ES_SYSTEM_REQUIRED
                                  : ES_CONTINUOUS);
    if (value) {
        timer = SetTimer(nullptr, 0, USER_TIMER_MINIMUM, Tick);   // check now: you may be idle already
    } else {
        KillTimer(nullptr, timer);             // paused: no wakeups at all
        timer = 0;
    }
    menu[0].checked  = value;
    trayIcon.tooltip = value ? "TinyJiggler: on" : "TinyJiggler: paused";
    trayIcon.icon_id = value ? 1 : 2;
    wintray_update(&trayIcon);
}

static void OnToggle(wintray_menu_item*) { SetOn(!on); Trim(); }   // the menu has closed by now

static int Run()
{
    SetProcessDPIAware();                      // sharp tray icon and messages on scaled screens
    // No input method (IME): nothing here takes typed text, and when the menu
    // takes the focus Windows would load its text-input stack into this program,
    // about 40 DLLs, 10 threads and 4 MB that stay until it exits. Must come
    // before the first window; -1 means all threads of this program.
    ImmDisableIME(static_cast<DWORD>(-1));

    // Only one tray icon at a time: TinyJiggler.exe takes the same name.
    // Access denied: a copy running as administrator has it.
    CreateMutexW(nullptr, FALSE, L"Local\\TinyJiggler");
    DWORD err = GetLastError();
    if (err == ERROR_ALREADY_EXISTS || err == ERROR_ACCESS_DENIED) {
        MessageBoxW(nullptr, L"Already running. Look for the mouse in the tray.",
                    L"TinyJiggler", MB_ICONINFORMATION);
        return 0;
    }

    SetOn(true);                               // start the idle check; wintray_init shows this state
    if (!timer || wintray_init(&trayIcon) < 0) {
        MessageBoxW(nullptr, L"TinyJiggler failed to start.", L"TinyJiggler", MB_ICONERROR);
        return 1;
    }
    Trim();

    while (wintray_loop(1) == 0) {}            // the library handles clicks, the menu and Tick
    return 0;
}

// No C runtime: Windows starts the program here. Everything is freed on exit.
extern "C" void Start() { ExitProcess(Run()); }
