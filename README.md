# <img src="assets/ScrollR.png" width="40" alt="" align="absmiddle"> ScrollR

ScrollR is a native C++17 utility for Windows 10 (version 1703 or later) and Windows 11.
Point at a window or pane and turn the wheel without moving keyboard focus.

## Use

Run `ScrollR.exe` and look for Rollo the tabby near the clock or in the hidden
icons menu. ScrollR has no main window.

| Tray icon | Status |
| --- | --- |
| <img src="assets/ScrollR.png" width="32" alt="Ginger tabby with a scroll wheel"> | **Active** · Rollo blinks occasionally as you scroll if Windows animations are enabled. |
| <img src="assets/Paused.png" width="32" alt="Sleeping gray tabby with a pause symbol"> | **Paused** · Rollo is taking a catnap. |

| Action | Result |
| --- | --- |
| Turn the wheel | Scroll the pane under the pointer |
| Hold Ctrl and turn the wheel | Zoom in apps that support Ctrl+wheel |
| Tilt a horizontal wheel | Scroll sideways in supported panes |
| Click or right-click the icon | Pause, resume, or exit ScrollR |

Pausing removes the mouse hook. Windows may still scroll inactive windows if its
own hover scrolling is enabled. ScrollR leaves that setting unchanged and does
not add itself to startup.

## How it works

ScrollR uses a low-level mouse hook to locate the window or child control under
each wheel event. It posts the wheel delta, modifier keys and screen coordinates
to that control. It never simulates a click to activate the target. Windows
handles the original event if the control already has keyboard focus, a menu
or drag is active, or posting fails.

The receiving app controls the zoom level and zoom center. Apps that ignore
standard Windows wheel messages may not respond. Windows can also block
delivery to apps running with higher privileges.

## Build and test

With Visual Studio 2022, the Desktop development with C++ workload and CMake
3.21 or newer, run these commands from the repository root in PowerShell.

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
cmake --install build --config Release --prefix dist
.\dist\ScrollR.exe
```

Only `dist/ScrollR.exe` is needed to run the app. Exit any running copy before
replacing it. The tests use Windows Rich Edit controls on a private desktop to
check routing, scrolling, zooming and focus without moving the user's mouse.
