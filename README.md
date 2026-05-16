# ThemeSwitcher

ThemeSwitcher is a small native Windows utility for switching the Windows app color mode between light and dark.

It is intended for Windows 10 and similar environments where the system has a dark mode setting, but there is no quick built-in switch for users who need to change it frequently. It is especially useful for applications that follow the Windows app theme but do not provide their own light/dark toggle.

## How It Works

Windows stores the app color mode in the current user's registry hive:

```text
HKCU\Software\Microsoft\Windows\CurrentVersion\Themes\Personalize
```

ThemeSwitcher reads and writes this DWORD value:

```text
AppsUseLightTheme
```

Value meaning:

- `1`: light app mode
- `0`: dark app mode

After changing the value, the app broadcasts `WM_SETTINGCHANGE` with Win32 APIs so other applications can refresh their theme state. The broadcast is sent asynchronously so the UI does not freeze while Windows and other applications respond.

The program is implemented with native Win32 APIs:

- Registry access: `RegQueryValueExW`, `RegSetValueExW`
- Theme refresh notification: `SendMessageTimeoutW`
- Tray icon: `Shell_NotifyIconW`
- Window frame dark mode: DWM window attributes
- UI: Win32 windows, controls, and GDI drawing

No Python runtime, Tkinter, pystray, PIL, or .NET SDK is required to run the built executable.

## How to Use

Run:

```text
bin\ThemeSwitcher.exe
```

The main window shows the current app color mode.

- Click `Switch to dark` when the current mode is light.
- Click `Switch to light` when the current mode is dark.
- Click `About` to show the app name, author, and version.
- Click `Exit` to close the application.

Closing the window hides it to the system tray. Right-click the tray icon to show the window, switch modes, or exit.

## Build Requirements

Build on Windows with a C++ compiler that supports Win32 development.

The included script is configured for MSYS2 UCRT64 `g++`.

Required example environment:

- Windows 10 or later
- MSYS2 UCRT64
- `g++` available in `PATH`

## Build

From this directory:

```powershell
.\build.ps1
```

If PowerShell script execution is restricted, use:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\build.ps1
```

Or run the command wrapper:

```cmd
build.cmd
```

The output file is:

```text
bin\ThemeSwitcher.exe
```

## Notes

- The setting affects Windows app color mode, not the full Windows theme package.
- Some applications update immediately; others may need to be restarted if they do not listen for theme change notifications.
- ThemeSwitcher changes only the current user's setting and does not require administrator privileges.
