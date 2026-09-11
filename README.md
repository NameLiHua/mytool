[简体中文](README.zh-CN.md) | English

# MyLauncher

A minimal Windows launcher: **fuzzy app search + instant file search powered by Everything** — and nothing else.

Alternative to uTools / Flow Launcher with a fraction of the memory footprint. Single executable, ~140MB while in use, auto-shrinks to ~20-30MB when idle.

![Dark theme](docs/images/screenshot-dark.png)

![Light theme](docs/images/screenshot-light.png)

## Why

uTools and Flow Launcher are feature-rich, but they sit at 350MB+ of resident memory. MyLauncher keeps only the two features that matter and trades everything else for an order of magnitude less resource usage (measured side by side on the same machine):

|                    | uTools | Flow Launcher | **MyLauncher**                |
| ------------------ | ------ | ------------- | ----------------------------------- |
| Processes          | 5      | 1             | **1**                         |
| Memory (in use)    | 364 MB | 416 MB        | **~140 MB**                   |
| Hidden idle 10 min | —     | —            | **auto-trimmed to ~20-30 MB** |

(Measured on Windows 10 x64, Sep 2026. Strategy: keep warm caches for snappiness, auto-trim after 10 minutes idle.)

## Features

- **App search** — indexes Start Menu shortcuts, App Paths registry and UWP apps automatically; scored by prefix > word-boundary > subsequence; full pinyin and initials (`wx` → 微信/WeChat); ranked by launch frequency
- **File search** — powered by [Everything](https://www.voidtools.com/) IPC, 20-35ms per query, merged and streamed into the same result list
- **Instant response** — app rows render in <10ms (icons fully pre-warmed), file rows stream in from a background thread; no cold-start lag
- **Tray resident** — double-click to toggle, context menu
- **Settings window** — replaceable global hotkey (auto-rollback on conflict), dark/light theme switching, result row count, launch at startup
- **Portable** — single executable; the self-contained build runs on a clean Windows with zero installs

Settings window:

![Settings](docs/images/screenshot-settings.png)

## Download

Grab it from [Releases](../../releases):

| File                                          | For                                                         |
| --------------------------------------------- | ----------------------------------------------------------- |
| `MyLauncher-standalone-win-x64.exe` (~63MB) | Any x64 Windows 10/11,**no .NET installation needed** |
| `MyLauncher.exe` (~0.4MB)                   | Machines that already have .NET 8 Desktop Runtime           |

> File search requires [Everything](https://www.voidtools.com/) (free) running in the background. Without it, app search is unaffected and the file section shows a hint row.

## Usage

| Action                  | How                                                      |
| ----------------------- | -------------------------------------------------------- |
| Show / hide             | Global hotkey (Alt+Q by default, changeable in settings) |
| Search                  | Just type; apps first, files after                       |
| Pinyin                  | Full pinyin and initials both work (`weixin` / `wx`) |
| Launch / open           | Enter or click                                           |
| Locate file in Explorer | Ctrl+Enter                                               |
| Hide                    | Esc, or click another window                             |
| Empty query             | Shows frequently used apps (ranked by usage)             |

Configuration lives in `%LOCALAPPDATA%\MyLauncher\` (config.json / usage.json / timing.log).

## Build from source

Prerequisite: .NET 8 SDK (Windows x64).

```powershell
powershell -File tools/publish.ps1
```

Produces both variants: `publish\` (framework-dependent, ~0.4MB) and `dist\` (self-contained, ~63MB). Pushing a `v*` tag triggers GitHub Actions to build both and attach them to the Release.

Other scripts: `tools/gen-icon.ps1` (regenerate the app icon), `tools/window-shot.ps1` (capture window screenshots).

## Architecture

```
src/Launcher/
  Launcher.csproj            net8.0-windows / WPF + WinForms tray / x64
  App.xaml(.cs)              Single instance (named Mutex); second launch notifies the first
  MainWindow.xaml(.cs)       Borderless topmost window, global hotkey, two-phase streamed search, idle trim
  SettingsWindow.xaml(.cs)   Settings UI (hotkey recording / theme / rows / autostart), custom ComboBox template
  Services/AppIndex.cs       App index: Start Menu + App Paths + UWP COM enumeration; FileSystemWatcher rebuild
  Services/EverythingApi.cs  voidtools SDK P/Invoke (WM_COPYDATA IPC)
  Services/Fuzzy.cs          Fuzzy scoring + TinyPinyin (auto-degrades if the package is missing)
  Services/IconCache.cs      Icon cache LRU / usage store / timing log
  Services/ThemeManager.cs   Live theme switching (whole-dictionary swap, DynamicResource)
  Services/TrayIcon.cs       Tray icon and menu
  Themes/Dark.xaml|Light.xaml Two color dictionaries
```

Dev logs (Chinese) with the motivation and measured data behind every step: [docs/devlog](docs/devlog/README.md).

## Known limitations

- File search requires Everything 1.4 running (a hint row appears when it is not, press Enter to start it)
- UWP apps are searchable and launchable, but their icons are placeholders (Appx icon extraction not implemented)
- Windows x64 only

## License

[MIT](LICENSE) · Third-party notices in [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md)
([Everything SDK](https://www.voidtools.com/support/everything/sdk/) MIT ·
[TinyPinyin.Net](https://github.com/hueifeng/TinyPinyin.Net) Apache-2.0)
