# SleepTimerWin / SlTimer

**中文** | [English](README.en.md)

Windows 上的**强制睡眠定时器**：命令行指定“多少分钟后”或“几点”进入睡眠，到点不跟你商量。最初为**家长限制小孩用机时长**而写，也适合当“别熬夜”的硬约束用。

部署时程序被改名为 `SlTimer.exe`，界面文案里的程序名一律跟随实际 exe 文件名，不改代码也能改名使用。

## 特点

| 特性 | 说明 |
| --- | --- |
| 非模态提示窗 | 自绘 `WS_POPUP` 窗口，`WS_EX_TOPMOST`、不抢焦点（`WM_MOUSEACTIVATE` 返回 `MA_NOACTIVATE`），点击任意处即可关掉，且**关掉窗口不影响睡眠** |
| 多档提醒 | 剩余 20 / 10 / 5 / 1 分钟各提醒一次（每次 5 秒自动消失），最后 10 秒再走一版倒计时窗 |
| 全屏自适应 | 独占全屏（游戏）时不挂窗口、只写日志；无边框全屏或无副屏时按通知状态选择显示位置，不会把你从画面里弹出去 |
| 强制睡眠 | 到点直接 `SetSuspendState(TRUE, …)`；睡眠不受窗口是否被关闭、被点掉影响 |
| 单实例 | 互斥体保证只有一个定时器；重复启动不另开定时，而是重弹启动摘要，显示真实剩余时间 |
| 可撤销 | `/close` 向运行中的实例发退出请求，正常退出并落日志；进入最后 10 秒后拒绝撤销（设计如此） |
| 日志可回退 | 优先写 exe 同目录；目录不可写（如 `C:\Windows`）自动回退到 `%LOCALAPPDATA%\SlTimer\SleepTimerWin.log`，并记一条 `WARN` |
| 可追溯 | `START` / `EXIT` / `CLOSE` 行都带 pid，可与任务管理器对号；两侧日志能看出“谁关了谁” |
| 中英双语 | 界面语言跟随 Windows 界面语言：中文系统显示中文、英文系统显示英文；英文界面单独加宽并换用 `Segoe UI`；日志始终是中文 |

## 用法

```
SlTimer 60        60 分钟后强制睡眠
SlTimer 2:30      到 02:30 强制睡眠（已过该时刻按明日算）
SlTimer           不带参数，默认 90 分钟后睡眠
SlTimer /close    关闭正在运行的实例（只取消定时，不会立即睡）
```

- 时间单位最小 1 分钟，`0` 属非法参数，会弹用法窗。
- 提示窗自动关闭时间：启动摘要 10 秒、提醒窗 5 秒、用法窗 15 秒、`/close` 结果 2 秒；都可以点一下立即关掉。

![启动摘要](docs/summary.png)

![参数错误的用法窗](docs/usage.png)

## 界面语言

界面语言在启动时按 Windows 界面语言判定一次：简/繁中文系统用中文，其余用英文。英文界面窗口自动加宽（逻辑宽度 440 → 520），字体由「微软雅黑」换成 `Segoe UI`。日志始终是中文；窗口类名、互斥体名、日志文件名不随语言变化，跨进程通信与日志检索不受影响。

![英文启动摘要](docs/en_summary.png)

![英文参数错误用法窗](docs/en_usage.png)

想在中英文系统上互查效果，可用 `/lang:en`、`/lang:zh` 临时指定本次运行的界面语言（例：`SlTimer /lang:en 2`）。这两个参数只切换语言，不参与时长判定，也不出现在启动摘要和用法示例里。

## 日志

- 主日志：`<exe 所在目录>\SleepTimerWin.log`
- 回退日志：`%LOCALAPPDATA%\SlTimer\SleepTimerWin.log`（exe 目录不可写时）

典型行：

```
[2026-12-30 07:37:54] START pid=41964 睡眠时间=2 分钟 时间模式=0 是否默认=0 日志=D:\Tools\SleepTimerWin.log
[2026-12-30 07:37:54] SUMMARY 已显示启动摘要：今日 07:39 进入强制睡眠（剩余 1 分钟）
[2026-12-30 07:37:54] TIMER 计时开始，2 分钟后睡眠，预计睡眠时刻 = 今日 07:39，提醒档位 = 1
```

## 编译

- Visual Studio 2022 及以上，工具集 v143，平台 x64，字符集 Unicode（工程文件已配置）。
- 也可以用 MSBuild：

```
msbuild SleepTimerWin.vcxproj /p:Configuration=Release /p:Platform=x64
```

产物在 `x64\Release\SleepTimerWin.exe`，复制成 `SlTimer.exe` 部署即可。

> 源码为 **UTF-8 with BOM + CRLF**，`.gitattributes` 里 `* -text` 就是为了禁止 Git 做换行转换，改动时请保持原编码。

## 目录

```
SleepTimerWin.cpp            全部实现（WinMain、窗口过程、自绘、计时线程、日志、参数解析）
SleepTimerWin.vcxproj        VS 工程
SleepTimerWin.rc / .ico      图标与版本资源
framework.h / targetver.h    预编译头相关
docs/*.png                   界面截图（中文 summary/usage、英文 en_summary/en_usage）
README.md / README.en.md     中文 / 英文说明，互为入口
LICENSE                      MIT 许可证文本
```

## 已知限制

- 进程被任务管理器结束，本次睡眠就没有了；程序只保证“窗口关掉也照样睡”，不保证“杀进程也照样睡”。
- 只支持单显示器主流程的常规布局，多显示器按主屏工作区居中显示。
- 睡眠到点后远程连接会断开，只能本地唤醒。

## 许可

本项目以 [MIT 许可证](LICENSE) 开源，Copyright (c) 2025-2027 bluelightning99。

你可以自由使用、修改、分发，包括商业用途，只需保留版权声明与许可证文本；软件按“现状”提供，不附带任何担保。
