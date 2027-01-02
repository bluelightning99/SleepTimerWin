# SleepTimerWin / SlTimer

[中文](README.md) | **English**

A **force-sleep timer** for Windows. Tell it "sleep in N minutes" or "sleep at HH:MM" and it puts the machine to sleep when the time comes, no negotiation. It was originally written as **parental control over a child's screen time**, and works just as well as a hard "stop working at night" rule.

The deployed binary is renamed to `SlTimer.exe`. Every program name shown in the UI follows the actual exe file name, so you can rename it without touching the code.

## Features

| Feature | Description |
| --- | --- |
| Non-modal prompts | Self-drawn `WS_POPUP` window with `WS_EX_TOPMOST` that never steals focus (`WM_MOUSEACTIVATE` returns `MA_NOACTIVATE`). Click anywhere to dismiss it, and **dismissing the window does not cancel the sleep** |
| Staged reminders | One reminder each at 20 / 10 / 5 / 1 minute remaining (5 seconds each), plus a final 10-second countdown window |
| Fullscreen aware | Goes silent (log only) in exclusive fullscreen games; in borderless fullscreen or without a secondary monitor it picks the placement from the notification state, so it never yanks you out of the picture |
| Force sleep | Calls `SetSuspendState(TRUE, …)` on schedule; the sleep is unaffected by the window being closed or clicked away |
| Single instance | A mutex guarantees one timer only; a second launch re-shows the startup summary with the real remaining time instead of starting another timer |
| Cancellable | `/close` sends an exit request to the running instance, which shuts down cleanly and logs it; after the final 10-second countdown starts, cancellation is refused by design |
| Log fallback | Writes next to the exe first; if that directory is not writable (e.g. `C:\Windows`) it falls back to `%LOCALAPPDATA%\SlTimer\SleepTimerWin.log` and records a `WARN` |
| Traceable | `START` / `EXIT` / `CLOSE` lines carry the pid, so you can match them against Task Manager and see who closed whom |
| Bilingual UI | The UI follows the Windows display language: Chinese on Chinese systems, English everywhere else. The English window is wider and uses `Segoe UI`; the log stays Chinese |

## Usage

```
SlTimer 60        force sleep in 60 minutes
SlTimer 2:30      force sleep at 02:30 (already past → treated as tomorrow)
SlTimer           no argument, defaults to 90 minutes
SlTimer /close    stop the running instance (cancels the timer, does not sleep now)
```

- The smallest unit is 1 minute. `0` is invalid and brings up the usage window.
- Auto-close timings: startup summary 10 s, reminder 5 s, usage 15 s, `/close` result 2 s. A single click closes any of them immediately.

![Startup summary](docs/summary.png)

![Usage window after a bad argument](docs/usage.png)

## Interface language

The UI language is decided once at startup from the Windows display language: Simplified/Traditional Chinese get Chinese, everything else gets English. In English the window is widened (440 → 520 logical pixels) and the font switches from Microsoft YaHei to `Segoe UI`. The log stays Chinese, and the window class name, mutex name and log file name never change with the language, so cross-process messaging and log searches are unaffected.

![English startup summary](docs/en_summary.png)

![English usage window](docs/en_usage.png)

To check both languages on one machine, pass `/lang:en` or `/lang:zh` to override the language for that run (e.g. `SlTimer /lang:en 2`). These switches only change the language: they do not take part in duration parsing and never appear in the startup summary or the usage examples.

## Logs

- Primary: `<exe folder>\SleepTimerWin.log`
- Fallback: `%LOCALAPPDATA%\SlTimer\SleepTimerWin.log` (when the exe folder is not writable)

Typical lines:

```
[2026-12-30 07:37:54] START pid=41964 睡眠时间=2 分钟 时间模式=0 是否默认=0 日志=D:\Tools\SleepTimerWin.log
[2026-12-30 07:37:54] SUMMARY 已显示启动摘要：今日 07:39 进入强制睡眠（剩余 1 分钟）
[2026-12-30 07:37:54] TIMER 计时开始，2 分钟后睡眠，预计睡眠时刻 = 今日 07:39，提醒档位 = 1
```

## Build

- Visual Studio 2022 or later, toolset v143, platform x64, Unicode character set (already configured in the project file).
- Or with MSBuild:

```
msbuild SleepTimerWin.vcxproj /p:Configuration=Release /p:Platform=x64
```

The output lands in `x64\Release\SleepTimerWin.exe`; copy it to `SlTimer.exe` to deploy.

> The source file is **UTF-8 with BOM + CRLF**. The `* -text` rule in `.gitattributes` exists precisely to stop Git from converting line endings or encoding — please keep the original encoding when editing.

## Layout

```
SleepTimerWin.cpp            everything (WinMain, window procedure, drawing, timer thread, logging, argument parsing)
SleepTimerWin.vcxproj        Visual Studio project
SleepTimerWin.rc / .ico      icon and version resources
framework.h / targetver.h    precompiled header helpers
docs/*.png                   UI screenshots (Chinese summary/usage, English en_summary/en_usage)
README.md / README.en.md     Chinese / English readme, each linking to the other
LICENSE                      MIT license text
```

## Known limitations

- If you kill the process in Task Manager, the timer is gone. The tool guarantees "closing the window still sleeps", not "killing the process still sleeps".
- Only the primary monitor layout is handled; on multi-monitor setups the window is centred on the primary monitor's work area.
- When the machine sleeps, remote sessions drop; only a local wake-up is possible.

## License

Released under the [MIT License](LICENSE), Copyright (c) 2025-2027 bluelightning99.

You are free to use, modify and redistribute it, including commercially, as long as the copyright notice and the licence text are kept. The software is provided "as is", without warranty of any kind.
