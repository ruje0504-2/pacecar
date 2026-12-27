# Pacecar Switch / Windows 11 ARM64

## Event-driven clocks on Switch Lite (2026-12-04)

On boot `158238` the owner retained the native ARM64 build together with
SwitchFan 1.0.0.38 and nvtsdhc Lite 0.5.1.12. SwitchSio ran 0.2.6.0.

| Hardware check | Result on boot `158238` |
| --- | --- |
| Installed Pacecar.Switch.exe | Commit `c79fbf1b`, SHA-256 `7ac79f696ef31145f30615238cef5fca54e696c158701a2b89e8249f19dba191`. The interactive instance responded in Session 1 and was restored after the comparison. |
| `--switch-snapshot` | Exit 0, `native_bridge=true`, `valid=0xFF` including `SwitchRam`. With SwitchFan 1.0.0.38, RAM read **1600 MHz** with `ramSampleAgeMs=0`. |
| Other snapshot readings | CPU 815.8 MHz, GPU 76.8 MHz (age 0 ms), SoC 37 °C, board 35 °C, battery net power +1.230 W. |
| Two 5-second windows | **Running** 2,246.71 interrupts/s and 87.14% idle. **Closed** 2,036.71 interrupts/s and 89.84% idle. The four-core difference was **+210 interrupts/s** (rounded). Pacecar makes no `timeBeginPeriod` call. |

In the same windows, SwitchSio accounted for +68.8 ISR calls/s on its WDF
vector, other WDF vectors for +2.8/s, and `dxgkrnl` and `sdport` each
for 0.0/s. [Paired interrupt measurements](https://github.com/ruje0504-2/Windows-for-Switch-Drivers/blob/hdh001-winarm-bounded-write/docs/hdh001/dvfs-tray.md#pacecar-on-boot-158238)

Pacecar supports SwitchFan 1.0.0.37 and 1.0.0.38 with KMD 0.1.0.159.
On .37 a steady EMC clock can have an old readback timestamp. On .38 the
same valid cache reports age zero. With `SWFAN_EMC_EVENT_DRIVEN`, Pacecar
displays measured RAM MHz while `SWFAN_EMC_RATE_VALID` and a nonzero clock
are present. A mailbox or transition fault clears the readout. Polling
drivers retain the 6-second freshness limit.

The GPU readout requires a nonzero KMD hardware counter sample and the live-counter
handshake. With Pattern C, SwitchFan sets `SWFAN_POWER_FLAG_EVENT_GPU_SAMPLE`
while the event client and its measurement are current. Legacy samples expire
after 2 seconds. The no-sample sentinel and incomplete power packets leave
GPU MHz unavailable.

## Previous monitor update (2026-11-15)

| Field / behavior | Source and status |
|---|---|
| CPU / GPU / RAM | Fresh SwitchFan hardware readbacks; RAM uses the cached EMC IOCTL, never the old UEFI clock |
| Battery power | Battery14 cached MAX17050 current × voltage; positive charging, negative discharge; displayed as battery net watts |
| Power unavailable | Old driver, invalid calibration, failed read or sample older than6s renders `--`; real zero remains0.0W |
| Panel background | Default50% opacity (50% transparent), per latest user selection; text is unaffected |
| Startup | Per-user interactive scheduled task,60s after logon; existing single-instance behavior retained |
| Native acceptance | Battery14 fresh0xAC/0x7fff gauge sample verified:3.966875V, -57.5mA, -0.228095W. With Fan33 both apps were responding in session1 after boot16:11:46UTC; owner manual testing subsequently passed |

On AC power the battery-power column is not total system or charger input power.
CPU/GPU wattage has no verified sensor source and is not estimated from clocks.
The telemetry query reads a cached structure; the overlay does not issue I2C
transactions per frame. Battery charge limits are controlled independently.


Native C++20/Win32/Direct2D port of [binbuf/pacecar](https://github.com/binbuf/pacecar/tree/ab52b8e8ca860535dae6ee639dd7c9858ab6a509).
The upstream source and attribution are retained. The upstream revision has no
LICENSE file; no broader license is asserted for its code. The Switch changes
are maintained in [the user fork](https://github.com/ruje0504-2/pacecar).

## Display and controls

The default is a horizontal strip, 640 x 58 DIPs. A three-column compact panel
is also available. Click the notification-area icon once to show/hide the
overlay; closing the window hides it, and the tray's Exit command stops it.
Explorer restarting recreates the icon. Normal SoC polling needs no elevated
helper. The settings retain position, size, visibility, font, hotkeys and an
optional per-user start-at-login entry.

| Field | Actual source / meaning |
|---|---|
| CPU MHz | CAR PLLX or DFLL monitor, not Windows' nominal 1.00 GHz |
| GPU MHz | Live KMD GPCCLK sample from SwitchFan power ABI v2, with event validity or a sample age of at most 2 seconds |
| RAM MHz | Valid runtime BPMP readback from the EMC IOCTL, with event validity or a sample age of at most 6 seconds |
| Fan PWM | Fan duty percentage; no tachometer/RPM feedback exists |
| SoC / board temperature | TMP451 remote / local sensor respectively |
| Battery % | Windows battery driver; charging/external power also indicated |
| Application FPS | Foreground application Presents or GDI updates. On the desktop, session DWM Presents |
| Graphics API | tgd3d, Vulkan, Zink, DXVK(DX9), DXVK(DX10) or DXVK(DX11) |

Missing/stale sensor values show `--`. Old SwitchFan 13 supports only fresh
registry CPU/PWM/temperature data and static firmware EMC data. Its boot GPU
reading is never advertised as live. GPU sampling happens at idle boundaries.
Continuous activity can delay a new hardware counter reading. TMP451
readings expire after six seconds. SoC temperature is not an independently
measured CPU/GPU junction temperature.

Whole-system watts are omitted: Battery14 exposes validated battery net current,
but no validated whole-system or AC-input power measurement. Screen refresh rate, PC vendor
sensor SDKs, NIC/disk/ping sampling, and the PC history/specification pages are
not exposed in this Switch build. No invented power or FPS value is substituted.

## FPS and API identification

Enable FPS capture from the tray menu/hotkey. This starts the native ARM64
self-contained .NET 8 helper through Windows UAC because ETW capture needs
the corresponding privileges. Rejecting UAC leaves FPS unavailable and does
not affect SoC telemetry. The helper does not contain LibreHardwareMonitor or
PawnIO and is not installed as a service.

The helper filters events by foreground PID. It reads kernel Presents from
`Microsoft-Windows-DxgKrnl` event 184 and pending system-memory surface
updates from `Microsoft-Windows-Win32k` event 33, version 0. The latter occurs
on the Win32 GDI presentation path used by NVK. The overlay prefers kernel
Presents while that source is active. A source or PID change starts a fresh
set of intervals. Updates from separate GDI surfaces have separate histories.
Pacecar tracks up to eight active surfaces. After a surface has been idle for
one second, a replacement can reuse its slot. A stop longer than ten seconds
starts a fresh history on that surface.

The counter reports the busiest current surface over approximately one
second. The readout clears on a target change or after two seconds without
a fresh sample, evaluated at the configured sampling cadence. These rates
measure application submissions. Window composition and physical panel
refresh require independent observations.

API identification follows the foreground application even with FPS disabled.
Event 2, version 1 of the local frame-sample ETW provider exposes the widget’s API target PID, API identifier and FPS target PID as three unsigned 32-bit values.
On the shell desktop and the taskbar, the API field follows Explorer’s graphics
device. With FPS capture enabled, the FPS field counts kernel Present events from
the compositor (dwm.exe) in the same Windows session. This is the rate at which
the desktop submits frames. It can be low while the display refreshes at 60 Hz.
If the compositor cannot be identified or fresh samples stop, the reading clears.
File Explorer windows and games keep their own process as the target. Pacecar
clears both targets on its own foreground window.

The Switch overlay checks foreground order every 500 ms when always-on-top
is enabled. If a composed fullscreen window covers the same monitor above
the visible overlay, the overlay restores its topmost position without taking
focus. True exclusive scanout paths may bypass composition.

[Desktop samples from the Switch Lite](docs/progress/switch-desktop-fps-20261227.json)
show 12 valid readings between 0.897 and 53.141 FPS. A separate File Explorer
capture targeted Explorer. The owner confirmed fullscreen visibility and a game
FPS reading with Warcraft III on the preceding fullscreen fix.

DXVK needs matching DLL
metadata or DXVK initialization/config strings; a filename such as `d3d11.dll`
alone is not evidence. The DX10 wrapper is classified ahead of its D3D11
implementation DLL. Mixed DXVK9/11 or Zink/DXVK evidence remains unconfirmed.
Vulkan and in-process Zink use the matching Mesa patch's per-process live
device/screen markers. Old unmarked Mesa libraries display `未确认` rather than
guessing from `vulkan-1.dll`. The marker proves an active backend object, not
that every draw in a mixed-backend process used that API. Standalone D3D and
OpenGL labels are intentionally absent.

## Installation

The reviewed installer places `Pacecar.Switch.exe` in
`%LOCALAPPDATA%\SwitchWOA\Pacecar` and registers an interactive per-user logon
task with60-second delay. Switch Power has its own10-second task. The current
device has no tool desktop shortcuts; `打开硬件工具.cmd` reopens both apps without
resetting modes or changing autostart. Its source and the shared update installer
are in [WindowsDrivers](https://github.com/ruje0504-2/Windows-for-Switch-Drivers/tree/hdh001-winarm-bounded-write/app).
The optional FPS helper remains separate and disabled for this acceptance round.
Settings live in `%APPDATA%\PacecarSwitch\config.json`.
Pacecar flushes changes before replacing this file. If it is missing or damaged,
Pacecar can load the last valid settings from `config.json.bak` in the same directory.

## Build

The verified cross-build uses LLVM-MinGW 20261104, Windows SDK/WDK 10.0.26100.0
and nlohmann/json 3.11.3. Put its single header in `<deps>/nlohmann/json.hpp`
(SHA256 `9bea4c8066ef4a1c206b2be5a36302f8926f7fdc6087af5d20b417d0cf103ea6`).
The script reads the native Visual Studio project source lists rather than
building an unrelated replacement UI:

```sh
python3 scripts/build-switch.py --out <output> --deps <deps> \
  --toolchain <llvm-mingw-bin> --wdk-include <wdk-version-include> \
  --sdk-include <sdk-version-include>
dotnet publish helper/Pacecar.Sensors/Pacecar.SwitchCapture.csproj \
  -c Release -r win-arm64 -o <helper-output>
```

Copy the helper output alongside the native EXE, retaining its `arm64` folder.
The native EXE has no x64 runtime dependency. ARM64 Visual Studio project
configurations are also supplied; the verified build here is LLVM-MinGW.

## Verification and remaining acceptance

Passed: ARM64 native link and ARM64 helper publish; x64 controls for SoC value
expiry/reset, nominal-clock replacement, API classification and live-marker
reference lifetime; synthetic FPS interval/PID-reset controls; C# single-event
selector checks; headless unavailable-driver behavior. Source controls live in
`scripts/test-switch.cpp`, `scripts/test-fps-math.cpp` and `scripts/fps-controls`.
`--switch-snapshot` prints the current read-only JSON measurement and returns
0 for the native bridge, 3 when unavailable; this is not GPU acceptance.

In the 2026-11-18 run, the installed ARM64 overlay identified the shell desktop as tgd3d
1.285 seconds after focus changed. Seven consecutive widget samples reported tgd3d.
FPS capture was enabled and all eight frame samples had no game FPS. A separate
tgd3d trace recorded 23 successful DWM Presents in 8.097 seconds. An earlier
D3D9 LibreQuake run produced 301 Win32k update tokens and 301 compositor
updates, then exited normally. [Hardware measurements and component hashes](docs/progress/switch-fps-api-20261118.json)

The frame-history and settings update has separate ARM64 results for surface
replacement, settings recovery, game-trace replay and the installed widget.
[Frame history and settings acceptance](docs/progress/switch-frame-history-and-settings-20261118.json)

The Wine GUI preview could not create its host D3D/WGL render target. Windows
scaling, tray recreation and frame-rate transitions in additional games have
their own acceptance cases.

References: [PresentMon descriptor at the pinned revision](https://github.com/GameTechDev/PresentMon/blob/f50c407ad9492051f4b834d77c31c49f38f0fef0/PresentData/ETW/Microsoft_Windows_DxgKrnl.h),
[TaskbarCreated contract](https://learn.microsoft.com/en-us/windows/win32/shell/taskbar#taskbar-creation-notification).
