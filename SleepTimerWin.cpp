// ============================================================================
// SleepTimerWin.cpp —— 强制睡眠定时器（编译产物部署为 D:\Tools\SlTimer.exe）
// ----------------------------------------------------------------------------
// 修改记录（按时间递增）：
//   2026-12-19  v2.0  重写提示与计时机制，修复“提示框卡住导致到点不睡眠”
//     1) 删除 MessageBoxTimeout()：它是 user32 的未文档化导出，取不到时会静默
//        退化成永不返回的模态 MessageBox，导致计时线程整夜卡在提示框上；
//     2) 删除 CountdownThread()/ShowCountdownMessageBox() 的独立倒计时线程，
//        改为常驻的非模态提示窗口 NotifyWnd：自绘、置顶、不抢焦点、可点击关闭、
//        5 秒倒计时自动关闭；
//     3) 计时改为“绝对截止时刻 + WaitForSingleObject”，取代原来“睡 1 分钟再按
//        分钟数截断判断”的轮询，消除累计漂移与整档漏点；
//     4) 提醒档位改为 20/10/5/1 分钟 + 最后 10 秒，全部提示自动关闭；
//     5) 新增三层自适应提醒：独占全屏/勿扰时不往主屏挂窗口，有副屏则弹到副屏，
//        单屏则只出声；锁屏或息屏时窗口反正看不见，直接不显示；任何情况下睡眠
//        时刻不变；
//     6) 睡眠动作与 UI 彻底解耦，SetSuspendState 失败时降级 rundll32 并弹人工
//        告警窗，不再静默 ExitProcess；
//     7) 新增 SleepTimerWin.log 运行日志与单实例互斥体。
//     原因：2026-12-18 22:30 以参数 120 启动，次日发现电脑未睡眠，屏幕停留在
//           “离强制睡眠时间还有 20 分钟”的提示框上（当时运行的是旧版程序）。
//   2026-12-29  v2.1  补齐“启动后没有任何反馈”的体验缺口，新增 /close 关闭入口
//     1) 启动即弹“启动摘要”（10 秒自动关闭、点击任意处立即关闭）：写明几点进入
//        强制睡眠、剩余多少分钟、本次生效的提醒档位，并提示 /close 可随时退出；
//        不带参数启动时仍按默认 90 分钟运行，只在摘要里明示“默认 90 分钟”；
//     2) 提示窗由“固定两行 / 一种尺寸”改为按模式绘制：提醒窗（两行 150）、启动
//        摘要（四行 170）、用法窗（多行 200）、结果提示（两行 150）；文字过长时
//        自动缩字号，不再用省略号把中文截掉；
//     3) 参数错误不再只弹一句模态 MessageBox，改为自绘用法窗（15 秒自动关闭），
//        回显错误参数，并列出三种写法与 /close；
//     4) 单实例检查提前到解析参数之前：重复启动不再静默退出，而是给已运行实例发
//        WM_APP_RESUMMARY，让它重弹摘要并显示真实剩余时间；若已在最后 10 秒倒计时
//        阶段则忽略重弹，只写日志；
//     5) 新增 /close（也接受 -close，大小写不敏感）：向运行实例发 WM_APP_CLOSE，
//        对端隐藏窗口、置退出事件并正常退出；随后给出 2 秒结果提示（已关闭 / 没有
//        运行实例 / 进程无响应），并等待最多 1.5 秒确认窗口真的消失；睡眠动作已
//        开始（g_sleepStarted）时忽略关闭请求，只写日志；
//     6) 修 HH:MM 边界：目标时刻恰好等于当前分钟时按明日计算（1440 分钟），避免
//        算出 0 分钟被当成非法参数；
//     7) 时间模式的摘要区分“今日/明日”，日志补记预计睡眠时刻；
//     8) 日志句柄改为 FILE_SHARE_READ | FILE_SHARE_WRITE，/close 进程也能写同一个
//        SleepTimerWin.log，事后能看到“几点几分被谁关掉”；
//     9) 用户可见文案里的程序名不再写死 "SlTimer"，统一取实际 exe 基名（去目录、去
//        .exe，保留原始大小写与中文）：同一个 exe 改名部署（SleepTimer.exe、
//        强制睡眠.exe）后，摘要末行、四条用法示例、/close 三种结果、睡眠失败告警
//        框标题会跟着改名，不会再教用户敲旧名字；窗口类名、单实例互斥体名、日志
//        文件名保持固定，否则改名后两个进程互不相认、还可能重复起两个定时器；
//    10) 日志目录不可写（典型：exe 被放进 C:\WINDOWS 这类受保护目录）时回退到
//        %LOCALAPPDATA%\SlTimer\SleepTimerWin.log，并补一条 WARN 记下回退过程；
//        START 行写明实际日志路径；START / EXIT / CLOSE 行补 pid，便于与任务
//        管理器条目对上号、也能看出“是谁关掉了谁”；睡眠失败告警里改为显示真实
//        日志路径，不再固定写“程序目录下”。
//    11) 家长限制用途：界面文案不再暴露“用哪个程序关掉”，否则等于把钥匙交给被
//        限制用机的小孩。启动摘要末行改为不带程序名的“可通过 /close 关闭”；
//        参数错误用法窗删掉 /close 示例（该窗每条示例都以程序名开头，保留即把
//        程序名和 /close 一起递出去），用法窗由四条变三条、高度 200 收到 180；
//        运行期提醒窗（20/10/5/1 分钟）与最后 10 秒倒计时窗本就不含 /close，继续
//        保持；日志里的 CLOSE 记录不变，家长查日志仍能看到被关闭的痕迹。
//     原因：2026-12-30 用户说明本程序是家长限制小孩用机时长用的，提示框里出现
//           “SlTimer /close 提前退出”等于直接教对方怎么解除限制。
//     原因：C:\WINDOWS\SlTimer.exe 那份副本没有写权限，一跑就完全不留日志，
//           22:18:54 那次“进程消失”因此查不到发起方；pid 也缺失，无法对号。
//     原因：执行 SlTimer 60 时屏幕上没有任何提示，不知道几点会做什么；无参数执行
//           更是一点反馈都没有；另外需要一个能主动关掉已启动实例的入口。
//   2027-01-02  v2.2  界面中英双语：中文环境显示中文，其他语言环境显示英文
//     1) 语言判定只做一次，结果存全局 g_bEnglish：取 GetUserDefaultUILanguage()，
//        失败则退回 GetSystemDefaultUILanguage()，PRIMARYLANGID 不是 LANG_CHINESE
//        就用英文（简/繁中文都算中文）；
//     2) 所有用户可见文案集中到一张双语表 kUi[]（enum UiId 索引），绘制处一律
//        经 T(id) 取串；日志（Log 调用）保持中文不动，作者检索习惯不变；
//     3) 带参数的句子用 FmtStr/FmtInt/FmtIntStr 套模板，模板里 %s/%d 两种占位；
//     4) 英文文案更长，界面宽度按语言取值：中文 440、英文 520（NotifyWidth()），
//        高度不变；单行超宽仍走原有的自动缩字号兜底；
//     5) 字体按语言选：中文“微软雅黑”、英文“Segoe UI”（PaintNotify 内）；
//     6) 自测开关：/lang:zh、/lang:en（大小写不敏感），解析后从参数表里剔除，
//        不参与时长/用法判定；未知取值只写一条 WARN，保持系统判定的语言；
//     7) 时间措辞跟着语言走：中文“今日 23:05 / 明日 01:00”，英文
//        “23:05 today / 01:00 tomorrow”；提醒档位为空时中文“无”、英文“none”；
//     8) 窗口类名 SlTimerNotifyWnd、单实例互斥体名、日志文件名一律不动，跨进程
//        通信与日志检索不受语言影响；程序名仍取实际 exe 基名。
//     原因：2027-01-02 用户要求把带界面的睡眠定时器做成中英双语，中文环境显示
//           中文、英文环境显示英文，Windows 界面语言一变界面跟着变。
//   注意：本文件编码保持 UTF-8 with BOM，换行保持 CRLF，不得改动。
// ============================================================================

#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <powrprof.h>   // 用于 SetSuspendState
#include <mmsystem.h>   // 用于 PlaySound / Beep
#include <string>
#include <vector>
#include <thread>
#include <chrono>
#include <atomic>
#include <cstdarg>

#pragma comment(lib, "powrprof.lib") // 链接 powrprof.lib
#pragma comment(lib, "Shell32.lib")  // SHQueryUserNotificationState
#pragma comment(lib, "winmm.lib")    // PlaySound / Beep

// 提示窗口的尺寸（96 DPI 下的基准值，实际按目标显示器 DPI 缩放）
#define NOTIFY_WIDTH            440  // 中文界面宽度（96 DPI 基准）
#define NOTIFY_WIDTH_EN         520  // 英文界面宽度：英文句子比中文长，留宽一点免得字号被压小
#define NOTIFY_HEIGHT_REMIND    150  // 提醒窗 / 结果提示（两行）
#define NOTIFY_HEIGHT_SUMMARY   170  // 启动摘要（四行：主文 + 剩余分钟 + 秒数 + 关闭提示）
#define NOTIFY_HEIGHT_USAGE     180  // 用法窗（标题 + 4 行；不再列 /close 示例后由 200 收到 180）

// 各模式自动关闭时长（毫秒）
#define REMIND_AUTOCLOSE_MS     5000   // 提醒窗：按需求固定 5 秒
#define SUMMARY_AUTOCLOSE_MS    10000  // 启动摘要：10 秒（点击可立即关闭）
#define USAGE_AUTOCLOSE_MS      15000  // 用法窗：15 秒
#define INFO_AUTOCLOSE_MS       2000   // /close 结果提示：2 秒

// 自定义消息与定时器
#define WM_APP_NOTIFY       (WM_APP + 1) // 计时线程 -> UI 线程：显示提醒
#define WM_APP_HIDENOW      (WM_APP + 2) // 计时线程 -> UI 线程：立即隐藏提示
#define WM_APP_RESUMMARY    (WM_APP + 3) // 第二实例 -> 第一实例：重弹启动摘要
#define WM_APP_CLOSE        (WM_APP + 4) // /close 实例 -> 运行实例：请求退出
#define TIMER_AUTOCLOSE     1            // 提示窗自动关闭倒计时定时器

// 全局变量
int sleepTime = 90;              // 默认睡眠时间（分钟）
bool isTimeMode = false;         // 是否是时间模式
bool g_usedDefault = false;      // 是否没带参数、按默认 90 分钟启动
bool g_targetNextDay = false;    // 时间模式下目标时刻是否落在明天
std::vector<int> g_activePoints; // 本次实际生效的提醒档位（分钟）
std::atomic<ULONGLONG> g_deadlineWall(0); // 睡眠时刻（墙上时钟 FILETIME 值，重弹摘要时算真实剩余）
std::atomic<bool> g_sleepStarted(false);  // 是否已进入睡眠动作（此后忽略 /close）
HANDLE g_hMutex = NULL;          // 单实例互斥体，进程存活期间一直持有
HWND g_hNotifyWnd = NULL;        // 提示窗口句柄（只在 UI 线程里操作）
HANDLE g_hQuitEvent = NULL;      // 退出事件，用于打断计时线程的等待
HANDLE g_hLogFile = INVALID_HANDLE_VALUE; // 日志文件句柄
std::wstring g_wavePath;         // 自定义提示音 remind.wav（空表示用 Beep 序列）
bool g_bEnglish = false;         // 界面语言：true=英文，false=中文（启动时判定一次，/lang 可覆盖）

static ULONGLONG WallClock();    // 墙上时钟（100 纳秒），定义见“计时与睡眠”一节
void Log(const wchar_t* fmt, ...); // 追加日志，定义见下一节

// 提示窗里的一行文字
struct DrawLine {
    std::wstring text;   // 文案
    int          pt;     // 字号（96 DPI 基准）
    bool         bold;   // 是否加粗
    COLORREF     color;  // 颜色
    bool         wrap;   // 是否允许换行（单行放不下时自动缩字号，不会走到换行）
};

// 提示窗的显示模式
enum NotifyMode {
    MODE_REMIND = 0, // 提醒窗：主行 + 自动关闭倒计时
    MODE_SUMMARY,    // 启动摘要：四行
    MODE_USAGE,      // 参数错误 / 用法
    MODE_INFO,       // /close 结果提示
};

// 提示窗口当前显示的内容（只在 UI 线程里读写）
struct NotifyView {
    NotifyMode            mode;
    std::vector<DrawLine> lines;
    int                   logicalHeight; // 本模式下窗口的逻辑高度
    ULONGLONG             hideTick;      // 自动关闭时刻（GetTickCount64），0 表示不自动关闭
    bool                  isCountdown;   // 是否为最后 10 秒倒计时窗口
    bool                  exitOnHide;    // 隐藏后是否直接退出（用法窗 / 结果提示）
    UINT                  dpi;           // 目标显示器 DPI
    int                   secLineIndex;  // 需要逐秒刷新的行索引，-1 表示没有
    std::wstring          secTemplate;   // 该行的模板（含 %d）
};
static NotifyView g_view = { MODE_REMIND, {}, NOTIFY_HEIGHT_REMIND, 0, false, false, 96, -1, L"" };

// ----------------------------------------------------------------------------
// 日志
// ----------------------------------------------------------------------------

// 取得 exe 所在目录（末尾带反斜杠）
static std::wstring GetExeDir()
{
    wchar_t buf[MAX_PATH] = { 0 };
    GetModuleFileNameW(NULL, buf, MAX_PATH);
    std::wstring path(buf);
    size_t pos = path.find_last_of(L'\\');
    return (pos == std::wstring::npos) ? std::wstring() : path.substr(0, pos + 1);
}

// 取得 exe 的基名（去掉目录与 .exe，保留原始大小写与中文），用于所有“教用户怎么敲命令”的文案
// 说明：同一个 exe 可能被改名部署（SlTimer / SleepTimer / 强制睡眠），文案必须跟着走
static const std::wstring& ExeName()
{
    static std::wstring name;
    if (name.empty()) {
        wchar_t buf[MAX_PATH] = { 0 };
        GetModuleFileNameW(NULL, buf, MAX_PATH);

        std::wstring file(buf);
        size_t pos = file.find_last_of(L'\\');
        if (pos != std::wstring::npos) {
            file = file.substr(pos + 1);
        }
        size_t dot = file.rfind(L'.');
        if (dot != std::wstring::npos && dot > 0) {
            file = file.substr(0, dot);
        }

        name = file.empty() ? L"SlTimer" : file;   // 万一取不到，退回旧默认名
    }
    return name;
}

// ----------------------------------------------------------------------------
// 界面语言与双语文案表（v2.2）
// 说明：日志文本不在本表内，日志一律保持中文；这里只放用户看得见的界面文字
// ----------------------------------------------------------------------------

// 判定界面语言：用户界面首选语言是中文（简/繁）用中文，其余语言一律用英文
static bool DetectEnglishUi()
{
    LANGID ui = GetUserDefaultUILanguage();
    if (ui == 0) {
        ui = GetSystemDefaultUILanguage();
    }
    return PRIMARYLANGID(ui) != LANG_CHINESE;
}

// 界面文案 ID
enum UiId {
    UI_TITLE = 0,           // 窗口标题
    UI_SUM_MAIN_STARTED,    // %s 睡眠时刻
    UI_SUM_MAIN_DEFAULT,    // %s 睡眠时刻（不带参数，默认 90 分钟）
    UI_SUM_MAIN_RUNNING,    // %s 睡眠时刻（重复启动重弹）
    UI_SUM_LEFT,            // %d 剩余分钟，%s 提醒档位
    UI_SUM_AUTOCLOSE,       // %d 秒
    UI_SUM_CLOSE_HINT,      // 摘要末行：关闭方式（刻意不带程序名）
    UI_REMIND_LEFT_MIN,     // %d 分钟
    UI_REMIND_AUTOCLOSE,    // %d 秒
    UI_REMIND_COUNTDOWN,    // %d 秒（最后倒计时）
    UI_REMIND_COUNTDOWN_HINT,
    UI_USAGE_HEADER,
    UI_USAGE_DURATION,      // %s 程序名
    UI_USAGE_AT_TIME,       // %s 程序名
    UI_USAGE_NO_ARG,        // %s 程序名
    UI_ERR_TIME_FORMAT,     // %s 输入
    UI_ERR_UNKNOWN,         // %s 输入
    UI_ERR_DURATION_ZERO,   // %s 输入
    UI_ERR_TOO_MANY,        // %d 个数
    UI_ERR_SLEEP_ZERO,      // 无参数
    UI_INFO_CLOSED,         // %s 程序名
    UI_INFO_CLOSE_PENDING,  // %s 程序名
    UI_INFO_UNREACHABLE,    // %s 程序名
    UI_INFO_NONE,           // %s 程序名
    UI_INFO_AUTOCLOSE,      // %d 秒
    UI_ALERT_TITLE,         // %s 程序名
    UI_ALERT_BODY,          // %s 日志路径
    UI_DEADLINE_TODAY,      // %02d:%02d
    UI_DEADLINE_TOMORROW,   // %02d:%02d
    UI_NONE_POINT,          // 无（提醒档位为空时）
    UI_COUNT
};

struct UiText { const wchar_t* zh; const wchar_t* en; };

// 双语表：顺序必须与 UiId 一致，编译期按 UI_COUNT 校验条数
static const UiText kUi[UI_COUNT] = {
    /*UI_TITLE*/                 { L"睡眠提醒", L"Sleep Reminder" },
    /*UI_SUM_MAIN_STARTED*/      { L"已启动：%s 进入强制睡眠", L"Started: sleep at %s" },
    /*UI_SUM_MAIN_DEFAULT*/      { L"已启动（默认 90 分钟）：%s 睡眠", L"Started (default 90 min): sleep at %s" },
    /*UI_SUM_MAIN_RUNNING*/      { L"仍在运行：%s 进入强制睡眠", L"Still running: sleep at %s" },
    /*UI_SUM_LEFT*/              { L"剩余 %d 分钟 · 提醒 %s 分钟", L"%d min left · reminders %s min" },
    /*UI_SUM_AUTOCLOSE*/         { L"本窗口 %d 秒后自动关闭，点击窗口任意处可关闭", L"Closes in %d s · click anywhere to close" },
    /*UI_SUM_CLOSE_HINT*/        { L"可通过 /close 关闭", L"Can be closed with /close" },
    /*UI_REMIND_LEFT_MIN*/       { L"离强制睡眠时间还有 %d 分钟", L"Force sleep in %d min" },
    /*UI_REMIND_AUTOCLOSE*/      { L"本提示 %d 秒后自动关闭，点击任意处关闭", L"Closes in %d s · click to close" },
    /*UI_REMIND_COUNTDOWN*/      { L"系统即将进入强制睡眠，倒计时 %d 秒", L"Force sleep in %d s" },
    /*UI_REMIND_COUNTDOWN_HINT*/ { L"点击任意处可关闭本窗口（不影响睡眠）", L"Click to close (sleep still happens)" },
    /*UI_USAGE_HEADER*/          { L"用法（以下写法任选其一）：", L"Usage (any one of these forms):" },
    /*UI_USAGE_DURATION*/        { L"%s 60      → 60 分钟后强制睡眠（例：23:30）", L"%s 60      → sleep in 60 min (e.g. 23:30)" },
    /*UI_USAGE_AT_TIME*/         { L"%s 2:30    → 到 02:30 强制睡眠（已过按明日）", L"%s 2:30    → sleep at 02:30 (past → tomorrow)" },
    /*UI_USAGE_NO_ARG*/          { L"%s         → 不带参数，默认 90 分钟", L"%s         → no argument, default 90 min" },
    /*UI_ERR_TIME_FORMAT*/       { L"参数有误：时间格式无效（%s）", L"Invalid time format (%s)" },
    /*UI_ERR_UNKNOWN*/           { L"参数有误：无法识别（%s）", L"Unrecognized argument (%s)" },
    /*UI_ERR_DURATION_ZERO*/     { L"参数有误：时长必须大于 0 分钟（%s）", L"Duration must be greater than 0 min (%s)" },
    /*UI_ERR_TOO_MANY*/          { L"参数有误：参数太多了（共 %d 个）", L"Too many arguments (%d)" },
    /*UI_ERR_SLEEP_ZERO*/        { L"参数有误：睡眠时间必须大于 0 分钟", L"Sleep duration must be greater than 0 min" },
    /*UI_INFO_CLOSED*/           { L"已关闭运行中的 %s", L"Closed running %s" },
    /*UI_INFO_CLOSE_PENDING*/    { L"已发出关闭请求，但 %s 未退出", L"Close request sent, but %s did not exit" },
    /*UI_INFO_UNREACHABLE*/      { L"检测到 %s 进程但无法通信", L"Found %s process but it is unreachable" },
    /*UI_INFO_NONE*/             { L"当前没有运行中的 %s", L"No running %s" },
    /*UI_INFO_AUTOCLOSE*/        { L"本窗口 %d 秒后自动关闭", L"This window closes in %d s" },
    /*UI_ALERT_TITLE*/           { L"%s 告警", L"%s Alert" },
    /*UI_ALERT_BODY*/            { L"强制睡眠失败：系统拒绝了睡眠请求。\n请检查电源策略、驱动或是否有程序在阻止睡眠。\n详细信息见日志：%s",
                                   L"Force sleep failed: the system refused the sleep request.\n"
                                   L"Check power policy, drivers, or a program blocking sleep.\n"
                                   L"Details in log: %s" },
    /*UI_DEADLINE_TODAY*/        { L"今日 %02d:%02d", L"%02d:%02d today" },
    /*UI_DEADLINE_TOMORROW*/      { L"明日 %02d:%02d", L"%02d:%02d tomorrow" },
    /*UI_NONE_POINT*/            { L"无", L"none" },
};

static_assert(_countof(kUi) == UI_COUNT, "kUi 条数必须与 UiId 一致");

// 按当前界面语言取一条文案
static inline const wchar_t* T(UiId id)
{
    return g_bEnglish ? kUi[id].en : kUi[id].zh;
}

// 以下三个小工具把“模板 + 参数”拼成 wstring，避免每处都写 _snwprintf_s
static std::wstring FmtStr(const wchar_t* tmpl, const std::wstring& a)
{
    wchar_t buf[1024] = { 0 };
    _snwprintf_s(buf, _countof(buf), _TRUNCATE, tmpl, a.c_str());
    return buf;
}

static std::wstring FmtInt(const wchar_t* tmpl, int v)
{
    wchar_t buf[1024] = { 0 };
    _snwprintf_s(buf, _countof(buf), _TRUNCATE, tmpl, v);
    return buf;
}

static std::wstring FmtIntStr(const wchar_t* tmpl, int v, const std::wstring& a)
{
    wchar_t buf[1024] = { 0 };
    _snwprintf_s(buf, _countof(buf), _TRUNCATE, tmpl, v, a.c_str());
    return buf;
}

// 提示窗口的逻辑宽度：英文句子更长，留 520
static inline int NotifyWidth()
{
    return g_bEnglish ? NOTIFY_WIDTH_EN : NOTIFY_WIDTH;
}

// 日志文件的实际路径（打开成功后填入），供 START 行与 WARN 行引用
static std::wstring g_logPath;
static std::wstring g_logPrimaryDir;   // 首选目录：exe 所在目录

// 打开日志文件（追加写，新文件写 UTF-8 BOM）
static bool OpenLogAt(const std::wstring& file)
{
    g_hLogFile = CreateFileW(file.c_str(), FILE_APPEND_DATA,
                             FILE_SHARE_READ | FILE_SHARE_WRITE, // 允许 /close 进程同时写日志
                             NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (g_hLogFile == INVALID_HANDLE_VALUE) {
        return false;
    }

    LARGE_INTEGER size = { 0 };
    if (GetFileSizeEx(g_hLogFile, &size) && size.QuadPart == 0) {
        const unsigned char bom[3] = { 0xEF, 0xBB, 0xBF };
        DWORD written = 0;
        WriteFile(g_hLogFile, bom, sizeof(bom), &written, NULL);
    }

    g_logPath = file;
    return true;
}

// 取 %LOCALAPPDATA%\SlTimer 目录（不存在就创建）；取不到返回空串
static std::wstring GetFallbackLogDir()
{
    wchar_t buf[MAX_PATH] = { 0 };
    if (FAILED(SHGetFolderPathW(NULL, CSIDL_LOCAL_APPDATA, NULL, 0, buf))) {
        return std::wstring();
    }

    std::wstring dir(buf);
    dir += L"\\SlTimer";
    CreateDirectoryW(dir.c_str(), NULL);   // 已存在时返回 FALSE，忽略
    return dir;
}

// 首次写日志时打开文件：
// ① 优先写在 exe 同目录（便携风格，日志跟着程序走）；
// ② exe 目录不可写（典型：被放进 C:\WINDOWS 这类受保护目录）时回退到
//    %LOCALAPPDATA%\SlTimer\SleepTimerWin.log，并补一条 WARN，避免“黑盒无日志”
static void LogOpenOnce()
{
    if (g_hLogFile != INVALID_HANDLE_VALUE) return;

    g_logPrimaryDir = GetExeDir();
    if (OpenLogAt(g_logPrimaryDir + L"SleepTimerWin.log")) {
        return;
    }

    std::wstring dir = GetFallbackLogDir();
    if (!dir.empty() && OpenLogAt(dir + L"\\SleepTimerWin.log")) {
        // 这里 Log 内部会再次调用 LogOpenOnce，但句柄已有效，会立即返回，不会递归
        Log(L"WARN 程序位于不可写目录（%s），日志已回退到 %s",
            g_logPrimaryDir.c_str(), g_logPath.c_str());
        return;
    }

    // 两处都打不开：只能放弃写日志，主流程照常
}

// 日志文件的实际路径；调用前会先把日志打开（供 START 行显示）
static const std::wstring& LogPath()
{
    LogOpenOnce();
    return g_logPath;
}

// 追加一条带时间戳的日志（UTF-8 编码写入）；写日志失败不影响主流程
void Log(const wchar_t* fmt, ...)
{
    LogOpenOnce();
    if (g_hLogFile == INVALID_HANDLE_VALUE) return;

    SYSTEMTIME st;
    GetLocalTime(&st);

    wchar_t body[1024] = { 0 };
    va_list ap;
    va_start(ap, fmt);
    _vsnwprintf_s(body, _countof(body), _TRUNCATE, fmt, ap);
    va_end(ap);

    wchar_t line[1200] = { 0 };
    _snwprintf_s(line, _countof(line), _TRUNCATE,
                 L"[%04d-%02d-%02d %02d:%02d:%02d] %s\r\n",
                 st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, body);

    int need = WideCharToMultiByte(CP_UTF8, 0, line, -1, NULL, 0, NULL, NULL);
    if (need <= 1) return;

    std::string utf8(need, '\0');
    WideCharToMultiByte(CP_UTF8, 0, line, -1, &utf8[0], need, NULL, NULL);
    utf8.resize(need - 1); // 去掉结尾的 '\0'

    DWORD written = 0;
    WriteFile(g_hLogFile, utf8.data(), (DWORD)utf8.size(), &written, NULL);
}

// ----------------------------------------------------------------------------
// 提示音
// ----------------------------------------------------------------------------

// 播放某档位的提示音；用独立线程放音，绝不阻塞计时线程
// minutesLeft > 0 表示还有 N 分钟，= 0 表示最后 10 秒的每秒提示
void PlayRemindSound(int minutesLeft)
{
    // 若 exe 同目录放了 remind.wav，优先播它
    if (!g_wavePath.empty()) {
        PlaySoundW(g_wavePath.c_str(), NULL, SND_FILENAME | SND_ASYNC | SND_NODEFAULT);
        return;
    }

    if (minutesLeft <= 0) {
        std::thread([]() { Beep(1000, 90); }).detach();
        return;
    }

    // 音型：20/10 分钟一声，5 分钟两声，1 分钟三声短促
    int count = 1;
    if (minutesLeft == 5) {
        count = 2;
    }
    else if (minutesLeft == 1) {
        count = 3;
    }

    std::thread([count]() {
        for (int i = 0; i < count; ++i) {
            Beep(880, 160);
            if (i + 1 < count) {
                Sleep(150);
            }
        }
    }).detach();
}

// ----------------------------------------------------------------------------
// 显示器 / 全屏状态判定（三层自适应提醒）
// ----------------------------------------------------------------------------

// 动态取目标显示器的有效 DPI，取不到时按 96 处理
typedef HRESULT(WINAPI* PFN_GetDpiForMonitor)(HMONITOR, int, UINT*, UINT*);

static UINT GetMonitorDpi(HMONITOR hMon)
{
    static PFN_GetDpiForMonitor pfn = NULL;
    static bool tried = false;

    if (!tried) {
        tried = true;
        HMODULE hShcore = LoadLibraryW(L"shcore.dll");
        if (hShcore) {
            pfn = (PFN_GetDpiForMonitor)GetProcAddress(hShcore, "GetDpiForMonitor");
        }
    }

    if (pfn && hMon) {
        UINT dpiX = 96, dpiY = 96;
        if (SUCCEEDED(pfn(hMon, 0 /*MDT_EFFECTIVE_DPI*/, &dpiX, &dpiY)) && dpiX > 0) {
            return dpiX;
        }
    }
    return 96;
}

// 取当前用户通知状态；取不到时按“正常状态”处理
static QUERY_USER_NOTIFICATION_STATE QueryState()
{
    QUERY_USER_NOTIFICATION_STATE state = QUNS_ACCEPTS_NOTIFICATIONS;
    if (FAILED(SHQueryUserNotificationState(&state))) {
        return QUNS_ACCEPTS_NOTIFICATIONS;
    }
    return state;
}

// 枚举回调：找到第一块非主屏的显示器
static BOOL CALLBACK EnumSecondMonitorProc(HMONITOR hMon, HDC hdc, LPRECT rc, LPARAM lParam)
{
    UNREFERENCED_PARAMETER(hdc);
    UNREFERENCED_PARAMETER(rc);

    POINT origin = { 0, 0 };
    HMONITOR hPrimary = MonitorFromPoint(origin, MONITOR_DEFAULTTOPRIMARY);
    if (hMon != hPrimary) {
        *(HMONITOR*)lParam = hMon;
        return FALSE; // 找到一块即可
    }
    return TRUE;
}

// 提示窗的放置结果
struct Placement {
    bool         show;   // 是否显示
    HMONITOR     hMon;   // 目标显示器
    RECT         rcWork; // 目标显示器工作区
    std::wstring desc;   // 日志用描述
};

// 决策：正常桌面弹主屏；独占全屏时有副屏弹副屏、否则不显示；锁屏/息屏不显示
static Placement ResolvePlacement()
{
    Placement pl = { false, NULL, { 0, 0, 0, 0 }, L"" };

    POINT origin = { 0, 0 };
    HMONITOR hPrimary = MonitorFromPoint(origin, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO mi = { 0 };
    mi.cbSize = sizeof(mi);

    QUERY_USER_NOTIFICATION_STATE state = QueryState();

    // 锁屏 / 息屏 / 屏保：窗口反正看不见，直接不显示，只保留提示音
    if (state == QUNS_NOT_PRESENT) {
        pl.desc = L"锁屏或息屏";
        return pl;
    }

    bool fullscreen = (state == QUNS_RUNNING_D3D_FULL_SCREEN ||
                       state == QUNS_PRESENTATION_MODE ||
                       state == QUNS_QUIET_TIME ||
                       state == QUNS_BUSY);

    if (!fullscreen) {
        pl.show = true;
        pl.hMon = hPrimary;
        if (GetMonitorInfoW(hPrimary, &mi)) {
            pl.rcWork = mi.rcWork;
        }
        pl.desc = L"主屏";
        return pl;
    }

    // 独占全屏 / 演示 / 勿扰：优先弹到副屏，不让窗口压在主屏画面上
    HMONITOR hSecond = NULL;
    EnumDisplayMonitors(NULL, NULL, EnumSecondMonitorProc, (LPARAM)&hSecond);
    if (hSecond && GetMonitorInfoW(hSecond, &mi)) {
        pl.show = true;
        pl.hMon = hSecond;
        pl.rcWork = mi.rcWork;
        pl.desc = L"副屏（全屏避让）";
        return pl;
    }

    pl.desc = L"独占全屏且单屏";
    return pl;
}

// ----------------------------------------------------------------------------
// 提示窗口（非模态、置顶、不抢焦点、可点击关闭）
// ----------------------------------------------------------------------------

// 距离自动关闭还剩多少秒（向上取整）
static int SecLeft()
{
    ULONGLONG now = GetTickCount64();
    if (g_view.hideTick <= now) {
        return 0;
    }
    return (int)((g_view.hideTick - now + 999) / 1000);
}

// 刷新“N 秒后自动关闭”那一行
static void RefreshSecondsLine()
{
    if (g_view.secLineIndex < 0 || (size_t)g_view.secLineIndex >= g_view.lines.size()) {
        return;
    }
    wchar_t buf[256] = { 0 };
    _snwprintf_s(buf, _countof(buf), _TRUNCATE, g_view.secTemplate.c_str(), SecLeft());
    g_view.lines[g_view.secLineIndex].text = buf;
}

// 把睡眠时刻格式化成“今日 23:30 / 明日 01:00”
static std::wstring FormatDeadlineText(ULONGLONG deadlineFileTime)
{
    FILETIME ftUtc = { 0 }, ftLocal = { 0 };
    ftUtc.dwLowDateTime = (DWORD)(deadlineFileTime & 0xFFFFFFFFULL);
    ftUtc.dwHighDateTime = (DWORD)(deadlineFileTime >> 32);
    FileTimeToLocalFileTime(&ftUtc, &ftLocal);

    SYSTEMTIME st = { 0 };
    FileTimeToSystemTime(&ftLocal, &st);

    SYSTEMTIME now = { 0 };
    GetLocalTime(&now);
    bool tomorrow = (st.wDay != now.wDay || st.wMonth != now.wMonth || st.wYear != now.wYear);

    wchar_t buf[32] = { 0 };
    // 时间措辞跟随界面语言：中文“今日/明日 23:05”，英文“23:05 today / 23:05 tomorrow”
    _snwprintf_s(buf, _countof(buf), _TRUNCATE,
                 T(tomorrow ? UI_DEADLINE_TOMORROW : UI_DEADLINE_TODAY), st.wHour, st.wMinute);
    return buf;
}

// 本次生效的提醒档位文案，如“20/10/5/1”
static std::wstring PointsText()
{
    if (g_activePoints.empty()) {
        return T(UI_NONE_POINT);   // 中文“无”、英文“none”
    }
    std::wstring s;
    for (size_t i = 0; i < g_activePoints.size(); ++i) {
        if (i > 0) {
            s += L"/";
        }
        s += std::to_wstring(g_activePoints[i]);
    }
    return s;
}

// 距离睡眠还剩多少分钟（按墙上时钟与截止时刻算，重复启动时也是真的剩余）
static int RemainingMinutes()
{
    ULONGLONG dl = g_deadlineWall.load();
    ULONGLONG now = WallClock();
    if (dl <= now) {
        return 0;
    }
    return (int)((dl - now) / 600000000ULL);
}

// 生成“启动摘要”的四行文字（10 秒自动关闭；fromResummary=重复启动触发的重弹）
static void BuildSummaryLines(bool fromResummary)
{
    std::wstring when = FormatDeadlineText(g_deadlineWall.load());

    g_view.mode = MODE_SUMMARY;
    g_view.logicalHeight = NOTIFY_HEIGHT_SUMMARY;
    g_view.isCountdown = false;
    g_view.exitOnHide = false;
    g_view.secLineIndex = -1;
    g_view.lines.clear();

    std::wstring main;
    if (g_usedDefault) {
        // 不带参数启动：仍按默认 90 分钟，摘要里明示，避免“静默启动”的困惑
        main = FmtStr(T(UI_SUM_MAIN_DEFAULT), when);
    }
    else if (fromResummary) {
        main = FmtStr(T(UI_SUM_MAIN_RUNNING), when);
    }
    else {
        main = FmtStr(T(UI_SUM_MAIN_STARTED), when);
    }

    g_view.lines.push_back({ main, 22, true, RGB(20, 20, 20), false });
    g_view.lines.push_back({ FmtIntStr(T(UI_SUM_LEFT), RemainingMinutes(), PointsText()),
                                 15, false, RGB(110, 110, 110), false });
    g_view.lines.push_back({ L"", 13, false, RGB(150, 150, 150), false });
    // 家长限制用途：只留 /close 关键字，不带程序名（孩子看得到窗口也拼不出完整
    // 命令）；程序名仍由 ExeName() 在用法示例等别处动态取，这里刻意不用
    g_view.lines.push_back({ T(UI_SUM_CLOSE_HINT), 13, false, RGB(150, 150, 150), false });

    // 第三行带字符数，逐 200ms 刷新
    g_view.secLineIndex = 2;
    g_view.secTemplate = T(UI_SUM_AUTOCLOSE);
    g_view.hideTick = GetTickCount64() + SUMMARY_AUTOCLOSE_MS;
    RefreshSecondsLine();
}

// 生成“参数错误 + 完整用法”的多行文字（15 秒自动关闭）
static void BuildUsageLines(const std::wstring& reason)
{
    g_view.mode = MODE_USAGE;
    g_view.logicalHeight = NOTIFY_HEIGHT_USAGE;
    g_view.isCountdown = false;
    g_view.exitOnHide = true;   // 显示完就退出进程
    g_view.secLineIndex = -1;
    g_view.lines.clear();

    g_view.lines.push_back({ reason, 18, true, RGB(180, 40, 40), false });
    g_view.lines.push_back({ T(UI_USAGE_HEADER), 13, false, RGB(90, 90, 90), false });
    // 用法行不加前导空格：文字是左对齐的，空格会让行看起来缩进不一致；
    // 程序名取实际 exe 基名，改名部署后示例跟着变（名字过长时由绘制端缩字号、必要时省略号兜底）
    const std::wstring& exe = ExeName();
    g_view.lines.push_back({ FmtStr(T(UI_USAGE_DURATION), exe), 13, false, RGB(40, 40, 40), false });
    g_view.lines.push_back({ FmtStr(T(UI_USAGE_AT_TIME), exe), 13, false, RGB(40, 40, 40), false });
    g_view.lines.push_back({ FmtStr(T(UI_USAGE_NO_ARG), exe), 13, false, RGB(40, 40, 40), false });
    // 家长限制用途：这里不再列出 “exe /close” 示例——本窗每条示例都以程序名开头，
    // 保留它等于把程序名与 /close 一起递给被限制用机的人；用法只剩三种时间写法
    // （/close 仍可用，只是不出现在界面上，仅见本文件头记录与设计文档）

    g_view.hideTick = GetTickCount64() + USAGE_AUTOCLOSE_MS;
}

// 生成“一句话结果提示”（/close 用，2 秒自动关闭）
static void BuildInfoLines(const std::wstring& main)
{
    g_view.mode = MODE_INFO;
    g_view.logicalHeight = NOTIFY_HEIGHT_REMIND;
    g_view.isCountdown = false;
    g_view.exitOnHide = true;   // 显示完就退出进程
    g_view.secLineIndex = -1;
    g_view.lines.clear();

    g_view.lines.push_back({ main, 22, true, RGB(20, 20, 20), false });
    g_view.lines.push_back({ L"", 15, false, RGB(110, 110, 110), false });

    g_view.secLineIndex = 1;
    g_view.secTemplate = T(UI_INFO_AUTOCLOSE);
    g_view.hideTick = GetTickCount64() + INFO_AUTOCLOSE_MS;
    RefreshSecondsLine();
}

// 以下两个函数定义在窗口创建之后，这里先声明，供窗口过程使用
static Placement PrimaryPlacement();
static void PlaceAndShow(HWND hwnd, const Placement& pl, int logicalHeight);

// 自绘窗口内容（双缓冲，避免闪烁）
static void PaintNotify(HWND hwnd, HDC hdc)
{
    RECT rc;
    GetClientRect(hwnd, &rc);

    HDC memDC = CreateCompatibleDC(hdc);
    HBITMAP memBmp = CreateCompatibleBitmap(hdc, rc.right, rc.bottom);
    HBITMAP oldBmp = (HBITMAP)SelectObject(memDC, memBmp);

    // 白色背景
    HBRUSH brush = CreateSolidBrush(RGB(255, 255, 255));
    FillRect(memDC, &rc, brush);
    DeleteObject(brush);

    // 细边框
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(170, 170, 170));
    HPEN oldPen = (HPEN)SelectObject(memDC, pen);
    HBRUSH oldBrush = (HBRUSH)SelectObject(memDC, GetStockObject(NULL_BRUSH));
    Rectangle(memDC, rc.left, rc.top, rc.right, rc.bottom);
    SelectObject(memDC, oldPen);
    SelectObject(memDC, oldBrush);
    DeleteObject(pen);

    SetBkMode(memDC, TRANSPARENT);

    UINT dpi = (g_view.dpi > 0) ? g_view.dpi : 96;

    // 字体按界面语言选：英文用 Segoe UI（更像原生英文界面），中文仍用微软雅黑
    const wchar_t* uiFont = g_bEnglish ? L"Segoe UI" : L"微软雅黑";

    int padX = MulDiv(18, (int)dpi, 96);

    // 用法窗按左对齐排版，看起来像一张“用法表”；逐行居中会让各条命令的左边缘参差
    bool leftAlign = (g_view.mode == MODE_USAGE);
    if (leftAlign) {
        padX = MulDiv(34, (int)dpi, 96);
    }

    int innerW = rc.right - padX * 2;
    if (innerW < 40) {
        innerW = 40;
    }
    int gap = MulDiv(4, (int)dpi, 96);

    // 先算所有行的总高度，再整体垂直居中，各模式留白一致
    int totalH = 0;
    for (size_t i = 0; i < g_view.lines.size(); ++i) {
        totalH += MulDiv(g_view.lines[i].pt + 9, (int)dpi, 96);
        if (i + 1 < g_view.lines.size()) {
            totalH += gap;
        }
    }

    int y = rc.top + ((rc.bottom - rc.top - totalH) / 2);
    if (y < MulDiv(6, (int)dpi, 96)) {
        y = MulDiv(6, (int)dpi, 96);
    }

    // 逐行绘制；单行文字超出宽度时自动缩字号，不再用省略号截断中文
    for (size_t i = 0; i < g_view.lines.size(); ++i) {
        const DrawLine& ln = g_view.lines[i];

        int pt = ln.pt;
        HFONT font = NULL;
        SIZE sz = { 0, 0 };
        while (true) {
            font = CreateFontW(-MulDiv(pt, (int)dpi, 96), 0, 0, 0,
                               ln.bold ? FW_BOLD : FW_NORMAL, FALSE, FALSE, FALSE,
                               DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                               CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, uiFont);
            HFONT oldF = (HFONT)SelectObject(memDC, font);
            GetTextExtentPoint32W(memDC, ln.text.c_str(), (int)ln.text.size(), &sz);
            SelectObject(memDC, oldF);

            if (ln.wrap || sz.cx <= innerW || pt <= 11) {
                break;
            }
            DeleteObject(font);
            font = NULL;
            pt -= 2;
        }

        int boxH = MulDiv(ln.pt + 9, (int)dpi, 96);
        RECT rcLine = { padX, y, padX + innerW, y + boxH };

        HFONT oldFont = (HFONT)SelectObject(memDC, font);
        SetTextColor(memDC, ln.color);

        // 换行模式留给少数多行场景；左对齐行缩到 11 号仍放不下时用省略号兜底，不硬裁右边缘
        UINT fmt = ln.wrap ? (DT_LEFT | DT_WORDBREAK)
                           : (leftAlign ? (DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS)
                                        : (DT_CENTER | DT_SINGLELINE | DT_VCENTER));
        DrawTextW(memDC, ln.text.c_str(), -1, &rcLine, fmt);

        SelectObject(memDC, oldFont);
        DeleteObject(font);

        y += boxH + gap;
    }

    // 右上角关闭标记
    HFONT fontX = CreateFontW(-MulDiv(18, (int)dpi, 96), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                              DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                              CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"微软雅黑");
    HFONT oldFont = (HFONT)SelectObject(memDC, fontX);
    SetTextColor(memDC, RGB(130, 130, 130));

    RECT rcX = rc;
    rcX.left = rc.right - MulDiv(34, (int)dpi, 96);
    rcX.top += MulDiv(8, (int)dpi, 96);
    rcX.bottom = rcX.top + MulDiv(22, (int)dpi, 96);
    DrawTextW(memDC, L"×", -1, &rcX, DT_CENTER | DT_TOP | DT_SINGLELINE);

    SelectObject(memDC, oldFont);
    DeleteObject(fontX);

    BitBlt(hdc, 0, 0, rc.right, rc.bottom, memDC, 0, 0, SRCCOPY);

    SelectObject(memDC, oldBmp);
    DeleteObject(memBmp);
    DeleteDC(memDC);
}

LRESULT CALLBACK NotifyWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg) {
    case WM_MOUSEACTIVATE:
        return MA_NOACTIVATE; // 点击不抢前台，不影响正在运行的程序/游戏

    case WM_APP_NOTIFY: {
        int minutesLeft = (int)wParam;
        int secondsLeft = (int)lParam;

        Placement pl = ResolvePlacement();
        if (!pl.show) {
            // 独占全屏无副屏 / 锁屏息屏：不挂窗口，只在日志留痕，睡眠时刻不变
            Log(L"REMIND 档位=%d分钟 未显示视觉提示（%s）", minutesLeft, pl.desc.c_str());
            return 0;
        }

        g_view.mode = MODE_REMIND;
        g_view.logicalHeight = NOTIFY_HEIGHT_REMIND;
        g_view.lines.clear();
        g_view.secLineIndex = -1;
        g_view.exitOnHide = false;
        g_view.isCountdown = (minutesLeft <= 0);

        if (minutesLeft > 0) {
            g_view.lines.push_back({ FmtInt(T(UI_REMIND_LEFT_MIN), minutesLeft),
                                     22, true, RGB(20, 20, 20), false });
            g_view.lines.push_back({ L"", 15, false, RGB(110, 110, 110), false });
            // 第二行带秒数，逐 200ms 刷新；5 秒后自动关闭
            g_view.secLineIndex = 1;
            g_view.secTemplate = T(UI_REMIND_AUTOCLOSE);
            g_view.hideTick = GetTickCount64() + REMIND_AUTOCLOSE_MS;
        }
        else {
            g_view.lines.push_back({ FmtInt(T(UI_REMIND_COUNTDOWN), secondsLeft),
                                     22, true, RGB(20, 20, 20), false });
            g_view.lines.push_back({ T(UI_REMIND_COUNTDOWN_HINT),
                                     15, false, RGB(110, 110, 110), false });
            g_view.hideTick = 0; // 倒计时窗随睡眠动作结束而消失，不做自动关闭
        }

        RefreshSecondsLine();
        g_view.dpi = GetMonitorDpi(pl.hMon);

        // 在目标显示器工作区居中显示，全程不激活、不抢焦点
        PlaceAndShow(hwnd, pl, g_view.logicalHeight);

        Log(L"REMIND 档位=%d分钟 显示于%s", minutesLeft, pl.desc.c_str());
        return 0;
    }

    case WM_APP_RESUMMARY: {
        // 重复启动：重弹启动摘要，显示真实剩余时间
        if (g_view.isCountdown) {
            Log(L"SUMMARY 已在最后倒计时阶段，忽略重弹摘要请求");
            return 0;
        }
        Log(L"SUMMARY 收到重复启动请求，重弹启动摘要（剩余 %d 分钟）", RemainingMinutes());

        Placement pl = PrimaryPlacement();
        BuildSummaryLines(true);
        g_view.dpi = GetMonitorDpi(pl.hMon);
        PlaceAndShow(hwnd, pl, g_view.logicalHeight);
        return 0;
    }

    case WM_APP_CLOSE: {
        // /close 请求：正常退出，不强行杀进程，让日志完整落盘
        if (g_sleepStarted.load()) {
            Log(L"CLOSE pid=%lu 忽略：睡眠动作已开始，/close 无法阻止睡眠", GetCurrentProcessId());
            return 0;
        }
        Log(L"CLOSE pid=%lu 收到 /close 请求，准备退出（当前处于%s）",
            GetCurrentProcessId(), g_view.isCountdown ? L"最后倒计时阶段" : L"计时阶段");

        KillTimer(hwnd, TIMER_AUTOCLOSE);
        ShowWindow(hwnd, SW_HIDE);
        if (g_hQuitEvent) {
            SetEvent(g_hQuitEvent);   // 唤醒计时线程的 WaitForSingleObject，让它直接返回
        }
        PostQuitMessage(0);           // 让主线程的消息循环退出，进程正常结束
        return 0;
    }

    case WM_APP_HIDENOW:
        KillTimer(hwnd, TIMER_AUTOCLOSE);
        ShowWindow(hwnd, SW_HIDE);
        return 0;

    case WM_TIMER:
        if (wParam == TIMER_AUTOCLOSE) {
            if (g_view.hideTick != 0 && GetTickCount64() >= g_view.hideTick) {
                KillTimer(hwnd, TIMER_AUTOCLOSE);
                ShowWindow(hwnd, SW_HIDE); // 倒计时结束，自动关闭
                if (g_view.exitOnHide) {
                    PostQuitMessage(0);    // 用法窗 / 结果提示：显示完直接退出进程
                }
                return 0;
            }
            RefreshSecondsLine();
            InvalidateRect(hwnd, NULL, FALSE);
            UpdateWindow(hwnd);
            return 0;
        }
        break;

    case WM_LBUTTONUP:
        // 点击窗口任意处关闭；关闭提示不影响睡眠时刻
        KillTimer(hwnd, TIMER_AUTOCLOSE);
        ShowWindow(hwnd, SW_HIDE);
        Log(L"USER 手动关闭提示窗口（不影响睡眠时刻）");
        if (g_view.exitOnHide) {
            PostQuitMessage(0);
        }
        return 0;

    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        PaintNotify(hwnd, hdc);
        EndPaint(hwnd, &ps);
        return 0;
    }

    case WM_ERASEBKGND:
        return 1; // 背景由自绘负责，阻止默认擦除避免闪烁

    case WM_CLOSE:
        ShowWindow(hwnd, SW_HIDE); // 不再锁死关闭
        return 0;

    default:
        break;
    }

    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

// 注册窗口类并创建常驻（初始隐藏）的提示窗口
static bool CreateNotifyWindow()
{
    static bool registered = false;

    if (!registered) {
        WNDCLASSEXW wc = { 0 };
        wc.cbSize = sizeof(WNDCLASSEXW);
        wc.lpfnWndProc = NotifyWndProc;
        wc.hInstance = GetModuleHandleW(NULL);
        wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
        wc.hbrBackground = NULL;
        wc.lpszClassName = L"SlTimerNotifyWnd";

        if (!RegisterClassExW(&wc)) {
            Log(L"ERR 注册提示窗口类失败 lastError=%lu", GetLastError());
            return false;
        }
        registered = true;
    }

    g_hNotifyWnd = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
        L"SlTimerNotifyWnd", T(UI_TITLE),
        WS_POPUP,
        0, 0, NotifyWidth(), NOTIFY_HEIGHT_REMIND,
        NULL, NULL, GetModuleHandleW(NULL), NULL);

    if (!g_hNotifyWnd) {
        Log(L"ERR 创建提示窗口失败 lastError=%lu", GetLastError());
        return false;
    }
    return true;
}

// 摘要 / 结果提示固定弹主屏：启动时人就在看主屏，不做三层判定
static Placement PrimaryPlacement()
{
    Placement pl = { true, NULL, { 0, 0, 0, 0 }, L"主屏" };
    POINT origin = { 0, 0 };
    pl.hMon = MonitorFromPoint(origin, MONITOR_DEFAULTTOPRIMARY);

    MONITORINFO mi = { 0 };
    mi.cbSize = sizeof(mi);
    if (GetMonitorInfoW(pl.hMon, &mi)) {
        pl.rcWork = mi.rcWork;
    }
    return pl;
}

// 按模式高度在目标显示器工作区居中显示，并启动自动关闭定时器
static void PlaceAndShow(HWND hwnd, const Placement& pl, int logicalHeight)
{
    UINT dpi = (g_view.dpi > 0) ? g_view.dpi : 96;

    int w = MulDiv(NotifyWidth(), (int)dpi, 96);
    int h = MulDiv(logicalHeight, (int)dpi, 96);
    int x = pl.rcWork.left + ((pl.rcWork.right - pl.rcWork.left) - w) / 2;
    int y = pl.rcWork.top + ((pl.rcWork.bottom - pl.rcWork.top) - h) / 2;

    SetWindowPos(hwnd, HWND_TOPMOST, x, y, w, h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    ShowWindow(hwnd, SW_SHOWNOACTIVATE);
    SetTimer(hwnd, TIMER_AUTOCLOSE, 200, NULL);
    InvalidateRect(hwnd, NULL, TRUE);
}

// 建窗、显示一条即走即消的提示，跑消息循环直到窗口自己关闭
static void ShowOneShotAndRunLoop()
{
    if (!CreateNotifyWindow()) {
        return;
    }

    Placement pl = PrimaryPlacement();
    g_view.dpi = GetMonitorDpi(pl.hMon);
    PlaceAndShow(g_hNotifyWnd, pl, g_view.logicalHeight);

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
}

// 参数有误：显示完整用法（15 秒自动关闭），然后退出进程
static void ShowUsageAndExit(const std::wstring& reason)
{
    HWND hwndConsole = GetConsoleWindow();
    if (hwndConsole) {
        ShowWindow(hwndConsole, SW_HIDE);
    }
    FreeConsole();

    Log(L"ARG %s", reason.c_str());
    BuildUsageLines(reason);
    ShowOneShotAndRunLoop();
}

// /close 的结果提示（2 秒自动关闭），然后退出进程
static void ShowInfoAndExit(const std::wstring& main)
{
    HWND hwndConsole = GetConsoleWindow();
    if (hwndConsole) {
        ShowWindow(hwndConsole, SW_HIDE);
    }
    FreeConsole();

    Log(L"CLOSE pid=%lu %s", GetCurrentProcessId(), main.c_str());
    BuildInfoLines(main);
    ShowOneShotAndRunLoop();
}

// /close：向运行中的实例发退出请求，并等窗口真的消失后再报结果
static void DoCloseRequest()
{
    HWND hwnd = FindWindowW(L"SlTimerNotifyWnd", NULL);
    if (hwnd) {
        Log(L"CLOSE pid=%lu 向运行中的实例发送退出请求 hwnd=0x%p", GetCurrentProcessId(), hwnd);
        PostMessageW(hwnd, WM_APP_CLOSE, 0, 0);

        // 最多等 1.5 秒确认对端已退出，避免“发了就算成功”的假反馈
        bool gone = false;
        ULONGLONG t0 = GetTickCount64();
        while (GetTickCount64() - t0 < 1500) {
            if (!IsWindow(hwnd)) {
                gone = true;
                break;
            }
            Sleep(50);
        }

        ShowInfoAndExit(gone ? FmtStr(T(UI_INFO_CLOSED), ExeName())
                             : FmtStr(T(UI_INFO_CLOSE_PENDING), ExeName()));
        return;
    }

    // 窗口没找到：看互斥体是否还在，判断“进程在但没窗口/没响应”
    HANDLE hMutex = OpenMutexW(SYNCHRONIZE, FALSE, L"SlTimer_SingleInstance");
    if (hMutex) {
        CloseHandle(hMutex);
        Log(L"CLOSE pid=%lu 未找到提示窗口，但单实例互斥体存在，判定进程无响应", GetCurrentProcessId());
        ShowInfoAndExit(FmtStr(T(UI_INFO_UNREACHABLE), ExeName()));
        return;
    }

    ShowInfoAndExit(FmtStr(T(UI_INFO_NONE), ExeName()));
}

// ----------------------------------------------------------------------------
// 计时与睡眠
// ----------------------------------------------------------------------------

static ULONGLONG WallClock() // 墙上时钟（100 纳秒），用来判断中间是否真的睡过
{
    FILETIME ft;
    GetSystemTimeAsFileTime(&ft);
    ULARGE_INTEGER v;
    v.LowPart = ft.dwLowDateTime;
    v.HighPart = ft.dwHighDateTime;
    return v.QuadPart;
}

// 等待到指定时刻；期间每秒可被退出事件打断。返回 false 表示收到退出信号
static bool WaitUntil(std::chrono::steady_clock::time_point tp)
{
    while (true) {
        auto now = std::chrono::steady_clock::now();
        if (now >= tp) {
            return true;
        }

        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(tp - now).count();
        DWORD waitMs = (ms > 1000) ? 1000 : ((ms < 1) ? 1 : (DWORD)ms);

        if (WaitForSingleObject(g_hQuitEvent, waitMs) == WAIT_OBJECT_0) {
            return false;
        }
    }
}

// 发出一次提示：先出声（任何场景都有声音），再通知 UI 线程弹窗
void PostNotify(int minutesLeft, int secondsLeft)
{
    PlayRemindSound(minutesLeft);

    if (!g_hNotifyWnd) {
        return;
    }
    // 弹窗失败（例如窗口已销毁）绝不能影响后续睡眠，只记录
    if (!PostMessageW(g_hNotifyWnd, WM_APP_NOTIFY, (WPARAM)minutesLeft, (LPARAM)secondsLeft)) {
        Log(L"NOTIFY 通知 UI 线程失败 lastError=%lu", GetLastError());
    }
}

// 执行睡眠：与任何提示窗口的状态无关
void DoSleep()
{
    Log(L"SLEEP 开始执行强制睡眠");

    // 先隐藏提示窗，避免“即将睡眠”窗口留在画面上
    if (g_hNotifyWnd) {
        PostMessageW(g_hNotifyWnd, WM_APP_HIDENOW, 0, 0);
        Sleep(150);
    }

    BOOL ok = SetSuspendState(FALSE /*不进休眠*/, TRUE /*force*/, FALSE);
    if (ok) {
        // SetSuspendState 在系统被唤醒之后才返回
        Log(L"RESUME pid=%lu 已从睡眠中恢复", GetCurrentProcessId());
        Log(L"EXIT pid=%lu 睡眠完成，进程退出", GetCurrentProcessId());
        ExitProcess(0);
    }

    DWORD err = GetLastError();
    Log(L"SLEEP SetSuspendState 失败 lastError=%lu，改用 rundll32 降级", err);

    ULONGLONG t0 = WallClock();

    STARTUPINFOW si = { 0 };
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi = { 0 };
    wchar_t cmd[] = L"rundll32.exe powrprof.dll,SetSuspendState 0,1,0";

    if (CreateProcessW(NULL, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
        WaitForSingleObject(pi.hProcess, 3000);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        Log(L"SLEEP 已发出 rundll32 降级睡眠请求");
    }
    else {
        Log(L"SLEEP 降级进程创建失败 lastError=%lu", GetLastError());
    }

    Sleep(3000);

    // 用墙上时钟判断这期间是否真的睡眠过（睡眠期间墙上时钟继续走）
    ULONGLONG t1 = WallClock();
    if (t1 > t0 && (t1 - t0) / 10000000ULL > 10ULL) {
        Log(L"RESUME pid=%lu 已从睡眠中恢复（rundll32 方式）", GetCurrentProcessId());
        Log(L"EXIT pid=%lu 睡眠完成，进程退出", GetCurrentProcessId());
        ExitProcess(0);
    }

    // 仍未睡眠：系统/驱动拒绝了请求，必须人工介入
    Log(L"ALERT pid=%lu 强制睡眠失败，弹出人工告警", GetCurrentProcessId());
    Beep(1200, 800);
    std::wstring alertTitle = FmtStr(T(UI_ALERT_TITLE), ExeName());   // 标题跟随实际程序名与界面语言
    // 日志可能回退到 %LOCALAPPDATA%，告警里直接给出真实路径，避免用户去程序目录白找
    std::wstring alertText = FmtStr(T(UI_ALERT_BODY), LogPath());
    MessageBoxW(NULL,
                alertText.c_str(),
                alertTitle.c_str(),
                MB_OK | MB_ICONERROR | MB_TOPMOST | MB_SETFOREGROUND);
    Log(L"EXIT pid=%lu 睡眠失败，进程退出", GetCurrentProcessId());
    ExitProcess(0);
}

// 定时睡眠线程：按绝对截止时刻触发提醒，到点无条件睡眠
void SleepTimer()
{
    auto deadline = std::chrono::steady_clock::now() + std::chrono::minutes(sleepTime);
    Log(L"TIMER 计时开始，%d 分钟后睡眠，预计睡眠时刻 = %s，提醒档位 = %s",
        sleepTime, FormatDeadlineText(g_deadlineWall.load()).c_str(), PointsText().c_str());

    // 提醒档位：20/10/5/1 分钟，比总时长还长的档位已在 RunInBackground 里剔除
    for (size_t i = 0; i < g_activePoints.size(); ++i) {
        int p = g_activePoints[i];

        auto trigger = deadline - std::chrono::minutes(p);
        if (std::chrono::steady_clock::now() >= trigger) {
            continue; // 启动时该点已过，直接跳过
        }

        if (!WaitUntil(trigger)) {
            Log(L"EXIT pid=%lu 计时线程收到退出信号（档位 %d 分钟前），结束", GetCurrentProcessId(), p);
            return;
        }
        PostNotify(p, 0);
    }

    // 最后 10 秒倒计时（总时长不足 10 秒时按实际秒数走）
    int totalSec = sleepTime * 60;
    int countdownSec = (totalSec >= 10) ? 10 : (totalSec > 0 ? totalSec : 1);
    for (int s = countdownSec; s >= 1; --s) {
        if (!WaitUntil(deadline - std::chrono::seconds(s))) {
            Log(L"EXIT pid=%lu 计时线程收到退出信号（最后倒计时 %d 秒），结束", GetCurrentProcessId(), s);
            return;
        }
        PostNotify(0, s);
    }

    if (!WaitUntil(deadline)) {
        Log(L"EXIT pid=%lu 计时线程收到退出信号（到点前），/close 生效，本次不睡眠", GetCurrentProcessId());
        return;
    }

    g_sleepStarted.store(true); // 从这一刻起 /close 无法阻止本次睡眠
    DoSleep();
}

// ----------------------------------------------------------------------------
// 命令行解析（原逻辑保留）
// ----------------------------------------------------------------------------

// 解析时间字符串（格式为 HH:MM）
bool ParseTime(const std::wstring& timeStr, int& hours, int& minutes)
{
    size_t colonPos = timeStr.find(':');
    if (colonPos == std::wstring::npos || colonPos == 0 || colonPos == timeStr.length() - 1) {
        return false;
    }

    try {
        hours = std::stoi(timeStr.substr(0, colonPos));
        minutes = std::stoi(timeStr.substr(colonPos + 1));
    }
    catch (const std::exception&) {
        return false;
    }

    if (hours < 0 || hours > 23 || minutes < 0 || minutes > 59) {
        return false;
    }

    return true;
}

// 计算距离目标时间的分钟数；nextDay 输出目标时刻是否落在明天
int CalculateMinutesUntilTargetTime(int targetHours, int targetMinutes, bool& nextDay)
{
    // 获取当前时间
    auto now = std::chrono::system_clock::now();
    std::time_t nowTime = std::chrono::system_clock::to_time_t(now);
    tm localTime;
    localtime_s(&localTime, &nowTime);

    // 计算当前时间的总分钟数
    int currentMinutes = localTime.tm_hour * 60 + localTime.tm_min;

    // 计算目标时间的总分钟数
    int targetMinutesTotal = targetHours * 60 + targetMinutes;

    // 目标时间已过去，或者恰好等于当前分钟：都按第二天算
    // （原来是“< 当前分钟”，导致 SlTimer 21:00 在 21:00 整启动时算出 0 分钟，
    //   被后面的“必须大于 0”判成非法参数；按明日 1440 分钟更符合直觉）
    nextDay = false;
    if (targetMinutesTotal <= currentMinutes) {
        targetMinutesTotal += 24 * 60;
        nextDay = true;
    }

    return targetMinutesTotal - currentMinutes;
}

// ----------------------------------------------------------------------------
// 后台运行：隐藏控制台、建窗口、弹启动摘要、起计时线程、消息循环
// ----------------------------------------------------------------------------
// 已有实例在跑：请它在屏幕上重弹一次启动摘要（带真实剩余时间），然后本进程退出
static void NotifyExistingInstanceAndExit()
{
    HWND hwnd = NULL;
    ULONGLONG t0 = GetTickCount64();
    while (GetTickCount64() - t0 < 800) {   // 对端可能刚启动、窗口还没建好
        hwnd = FindWindowW(L"SlTimerNotifyWnd", NULL);
        if (hwnd) {
            break;
        }
        Sleep(50);
    }

    if (hwnd) {
        PostMessageW(hwnd, WM_APP_RESUMMARY, 0, 0);
        Log(L"EXIT pid=%lu 已有实例在运行，已请求其重弹启动摘要", GetCurrentProcessId());
    }
    else {
        Log(L"EXIT pid=%lu 已有实例在运行，但找不到其提示窗口，本次静默退出", GetCurrentProcessId());
    }
}

void RunInBackground()
{
    // 隐藏控制台窗口（如果存在）
    HWND hwndConsole = GetConsoleWindow();
    if (hwndConsole) {
        ShowWindow(hwndConsole, SW_HIDE);
    }

    // 分离控制台（避免显示在任务管理器中）
    FreeConsole();

    g_hQuitEvent = CreateEventW(NULL, TRUE, FALSE, NULL);

    // 本次实际生效的提醒档位：比总时长还长的档位不列，摘要里也不会出现
    const int points[] = { 20, 10, 5, 1 };
    g_activePoints.clear();
    for (int p : points) {
        if (p < sleepTime) {
            g_activePoints.push_back(p);
        }
    }

    // 记下睡眠时刻（墙上时钟），摘要显示“几点”以及重复启动时算真实剩余都靠它
    ULONGLONG nowWall = WallClock();
    g_deadlineWall.store(nowWall + (ULONGLONG)sleepTime * 60ULL * 10000000ULL);

    // 可选：exe 同目录放 remind.wav 就用它当提示音
    std::wstring wave = GetExeDir() + L"remind.wav";
    if (GetFileAttributesW(wave.c_str()) != INVALID_FILE_ATTRIBUTES) {
        g_wavePath = wave;
        Log(L"SOUND 使用自定义提示音 %s", wave.c_str());
    }

    // 提示窗口必须在跑消息循环的线程里创建
    if (!CreateNotifyWindow()) {
        Log(L"ERR 提示窗口创建失败，本次只按时间睡眠，没有视觉提示");
    }

    // 启动摘要：启动后第一眼就能看到“几点会做什么”，10 秒后自动关闭
    if (g_hNotifyWnd) {
        Placement pl = PrimaryPlacement();
        BuildSummaryLines(false);
        g_view.dpi = GetMonitorDpi(pl.hMon);
        PlaceAndShow(g_hNotifyWnd, pl, g_view.logicalHeight);
        Log(L"SUMMARY 已显示启动摘要：%s 进入强制睡眠（剩余 %d 分钟）",
            FormatDeadlineText(g_deadlineWall.load()).c_str(), RemainingMinutes());
    }

    // 启动定时睡眠线程
    std::thread timerThread(SleepTimer);
    timerThread.detach();

    // 主线程消息循环：提示窗口的显示、刷新、自动关闭都在这里处理
    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    Log(L"EXIT pid=%lu 消息循环结束，进程退出", GetCurrentProcessId());
}

// ----------------------------------------------------------------------------
// 应用程序入口点
// ----------------------------------------------------------------------------
int APIENTRY wWinMain(_In_ HINSTANCE hInstance, _In_opt_ HINSTANCE hPrevInstance, _In_ LPWSTR lpCmdLine, _In_ int nCmdShow) {
    UNREFERENCED_PARAMETER(hPrevInstance);
    UNREFERENCED_PARAMETER(lpCmdLine);
    UNREFERENCED_PARAMETER(hInstance);
    UNREFERENCED_PARAMETER(nCmdShow);

    // 让提示窗口在高分屏上清晰绘制（动态调用，老系统上自动跳过）
    typedef BOOL(WINAPI* PFN_SetDpiAwarenessContext)(HANDLE);
    HMODULE hUser32 = GetModuleHandleW(L"user32.dll");
    if (hUser32) {
        PFN_SetDpiAwarenessContext pfnSetDpi =
            (PFN_SetDpiAwarenessContext)GetProcAddress(hUser32, "SetProcessDpiAwarenessContext");
        if (pfnSetDpi) {
            // -4 = DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2
            pfnSetDpi((HANDLE)(LONG_PTR)-4);
        }
    }

    // 解析命令行参数：先复制到 vector，随即释放 CommandLineToArgvW 的内存
    std::vector<std::wstring> args;
    {
        int argc = 0;
        LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
        if (argv) {
            for (int i = 1; i < argc; ++i) {
                args.push_back(argv[i]);
            }
            LocalFree(argv);
        }
    }

    // 界面语言：先按系统界面语言判定，再由 /lang:zh|/lang:en 覆盖（隐藏参数，仅供自测：
    // 中文系统上也能看英文界面）。解析完立刻从参数表剔除，不参与时长/用法判定，
    // 也不出现在摘要与用法示例里
    g_bEnglish = DetectEnglishUi();
    for (size_t i = 0; i < args.size();) {
        if (_wcsnicmp(args[i].c_str(), L"/lang:", 6) == 0) {
            const std::wstring lang = args[i].substr(6);
            if (_wcsicmp(lang.c_str(), L"en") == 0) {
                g_bEnglish = true;
            }
            else if (_wcsicmp(lang.c_str(), L"zh") == 0) {
                g_bEnglish = false;
            }
            else {
                Log(L"WARN 无法识别的语言参数（%s），沿用系统判定：英文=%d",
                    lang.c_str(), g_bEnglish ? 1 : 0);
            }
            args.erase(args.begin() + i);
            continue;
        }
        ++i;
    }

    // /close 必须排在单实例检查之前：它自己不要占互斥体，只去关别人的
    if (args.size() == 1 &&
        (_wcsicmp(args[0].c_str(), L"/close") == 0 || _wcsicmp(args[0].c_str(), L"-close") == 0)) {
        DoCloseRequest();
        return 0;
    }

    // 单实例：已有实例在跑时，请它重弹启动摘要（带真实剩余时间），本进程退出
    g_hMutex = CreateMutexW(NULL, TRUE, L"SlTimer_SingleInstance");
    if (g_hMutex && GetLastError() == ERROR_ALREADY_EXISTS) {
        NotifyExistingInstanceAndExit();
        return 0;
    }

    std::wstring badReason;

    if (args.empty()) {
        // 不带参数：仍按默认 90 分钟启动，但在摘要里明示“默认 90 分钟”
        g_usedDefault = true;
        sleepTime = 90;
        isTimeMode = false;
    }
    else if (args.size() == 1) {
        const std::wstring& input = args[0];

        if (input.find(L':') != std::wstring::npos) {
            // 解析时间参数（HH:MM）
            int targetHours = 0, targetMinutes = 0;
            if (!ParseTime(input, targetHours, targetMinutes)) {
                badReason = FmtStr(T(UI_ERR_TIME_FORMAT), input);
            }
            else {
                sleepTime = CalculateMinutesUntilTargetTime(targetHours, targetMinutes, g_targetNextDay);
                isTimeMode = true;
            }
        }
        else {
            // 解析时长参数（分钟）
            try {
                size_t used = 0;
                int v = std::stoi(input, &used);
                if (used != input.size()) {
                    badReason = FmtStr(T(UI_ERR_UNKNOWN), input);
                }
                else if (v <= 0) {
                    badReason = FmtStr(T(UI_ERR_DURATION_ZERO), input);
                }
                else {
                    sleepTime = v;
                }
            }
            catch (const std::exception&) {
                badReason = FmtStr(T(UI_ERR_UNKNOWN), input);
            }
        }
    }
    else {
        badReason = FmtInt(T(UI_ERR_TOO_MANY), (int)args.size());
    }

    if (!badReason.empty()) {
        ShowUsageAndExit(badReason);
        return 1;
    }

    if (sleepTime <= 0) {
        ShowUsageAndExit(T(UI_ERR_SLEEP_ZERO));
        return 1;
    }

    // pid 便于与任务管理器里的条目对上号；日志路径写在启动行里，避免“到底记到哪去了”
    Log(L"START pid=%lu 睡眠时间=%d 分钟 时间模式=%d 是否默认=%d 日志=%s",
        GetCurrentProcessId(), sleepTime, isTimeMode ? 1 : 0, g_usedDefault ? 1 : 0,
        LogPath().c_str());

    // 隐藏窗口并运行在后台
    RunInBackground();

    return 0;
}
