# DropLog

[![CI](https://github.com/GoingJack/DropLog/actions/workflows/ci.yml/badge.svg)](https://github.com/GoingJack/DropLog/actions/workflows/ci.yml) · [MIT](LICENSE) · [English](README.en.md) · [同类工具调研](docs/MARKET_RESEARCH.md)

用 C++17 和 Qt 6 编写的 PUBG 战绩桌面工具。输入游戏昵称，把近期对局保存在本机，按队友、地图或表现回看比赛。离线可以浏览已存档的记录。

![DropLog 虚构档案。左侧可查看队友或筛选场次，列表与单局详情并排](docs/overview.png)

*截图使用虚构对局和原创风景插画，不含真实玩家数据。*

## 第一次使用

1. 启动应用，先用「离线示例」试用，不需要密钥。查询真实数据时，从 [PUBG 开发者平台](https://developer.pubg.com/) 申请自己的 API Key。
2. 点击左下角「设置 API Key」或右上角齿轮，粘贴密钥并点击「应用」。也可通过进程环境变量 `PUBG_API_KEY` 提供。应用不会把密钥写入配置文件或数据库。
3. 选择 Steam、Kakao、Xbox 或 PlayStation，输入**游戏内昵称**并按回车。无需启动游戏。此 API [不支持 PUBG Mobile](https://developer.pubg.com/faq)。
4. 点击「刷新」更新选中的档案。刷新按稳定的玩家账号 ID 进行，可跟踪昵称变更。停止后已同步的对局会保留。

**历史窗口**　[官方接口](https://documentation.pubg.com/en/making-requests.html#data-retention-period)只提供近 14 天的单局数据。第一次查询无法补回已过期的明细。之后应在窗口到期前定期刷新。「全部时间」指当前电脑中已经收集的对局，软件不会在后台定时同步。

## 如何复盘

- **查队友**　点击左侧「同队玩家」、右侧「小队战绩」或详情弹窗中带箭头的昵称。新版优先按账号 ID 和[对局记录里的平台](https://documentation.pubg.com/en/changelog/changelog.html)查询。旧记录缺少这些信息时使用原平台和当时的昵称，改名后可能查不到。没有密钥时优先打开已有档案。离线示例只切换虚构队友的视角。
- **看共同对局**　点击队友右侧带漏斗的场次按钮，再点「清除筛选」取消。次数按整个档案里的历史昵称汇总，同一玩家改名后可能分成多项。可以叠加时间、地图、组队人数、视角、比赛类型和表现。最右侧的回转箭头重置所有筛选。
- **返回原玩家**　点击玩家名左侧的返回箭头，或按 `Alt+←`，恢复先前的筛选、选中对局和滚动位置。切换查询时会停止上一位玩家尚未完成的同步，已保存的对局会保留。
- **查看详情**　鼠标移到任何一列都会高亮整行。点击表头排序，双击一行或按 `Enter` 打开单局详情。点击柱形图跳转到相应比赛，图中是筛选结果里最近最多 20 场，从左至右由早到晚。
- 对局数、胜率、前十率、场均击杀和场均伤害按**筛选后的场次**计算。排名取玩家的队伍名次，缺失时标为「—」。比赛日按本地日期去重，时间筛选按滚动 24 小时计算。CSV 使用 UTF-8 BOM，保留当前筛选、排序、带时区的开局时间和对局 ID。
- `Ctrl+K` 聚焦搜索，`Ctrl+,` 配置密钥，`F5` 刷新，`Esc` 收起侧栏或停止同步，`Ctrl+E` 导出，选中表格时 `Ctrl+C` 复制对局 ID，`F1` 查看使用说明。

## 窗口与缩放

同一用户、同一桌面会话只运行一个实例。重复启动会唤回原窗口和正在操作的弹窗。进程间只传递唤回请求与确认，密钥不会随请求传递。退出时只将窗口位置、大小和窗口状态保存到本地档案目录的 `window.ini`。

Windows 使用每显示器 DPI 感知 V2，保留系统的 125%、150% 等小数缩放。窗口变窄时通过标题栏的档案图标打开侧栏，双击对局查看详情。高度不足时通过玩家名右侧的图表按钮查看统计。

## 数据与隐私

本地数据库为 Qt `AppLocalDataLocation` 下的 `history.sqlite`，Windows 通常位于 `%LOCALAPPDATA%\DropLog`。右键玩家档案可置顶或删除。删除不会清理已导出的 CSV。数据库和 CSV 都含玩家信息，未加密，请勿上传到公开仓库。

程序只在查询玩家时将密钥发往 `https://api.pubg.com`。单局详情不携带密钥。每批最多并行下载 3 场，优先复用已有记录。没有云端账号、用量统计或访问游戏进程的功能。默认使用系统代理，可在连接设置中切换为直连。

这是一个个人本地客户端。不要把共享密钥编进客户端或提交到 Git。若改为面向公众的托管服务，请遵照[官方密钥说明](https://documentation.pubg.com/en/api-keys.html)，在受控的服务器端处理凭据。

## 构建

需要 CMake 3.21+、C++17 编译器和 Qt 6.4+ 的 Widgets、Network、Sql、QSQLITE 插件与 Test。关闭测试可指定 `-DBUILD_TESTING=OFF`。

### Windows

以下示例使用 Visual Studio 2022、PowerShell 和 Qt 6.8.3 MSVC x64，路径可改为自己的安装位置。

```powershell
$qt = 'C:\Qt\6.8.3\msvc2022_64'
$env:Path = "$qt\bin;$env:Path"
cmake -S . -B build-win -G "Visual Studio 17 2022" -A x64 "-DCMAKE_PREFIX_PATH=$qt"
cmake --build build-win --config Release --parallel
ctest --test-dir build-win -C Release --output-on-failure
.\build-win\Release\DropLog.exe
```

生成独立运行目录与压缩包可使用 `pwsh -File scripts/package-windows.ps1 -QtDir $qt`。脚本针对 Qt 6.8.3 开源版和 VS 2022，要求 PowerShell 7，并下载校验对应的 Qt 源码。默认输出在 `dist`，重复打包需指定新的 `-OutputDir`。分发前请阅读[第三方声明](docs/THIRD_PARTY.md)。

### Ubuntu 24.04

```sh
sudo apt-get install cmake g++ ninja-build qt6-base-dev libqt6sql6-sqlite fonts-noto-cjk
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
./build/DropLog
```

## 测试与故障排查

默认使用构造数据、内存网络响应及临时数据库，不请求真实 API。额外的联网用例要求同时设置 `DROPLOG_LIVE_PLAYER` 和 `PUBG_API_KEY`，仅用于自选的 Steam 玩家。运行 `test_gui live` 时默认使用内存库。可选的 `DROPLOG_LIVE_DIR` 会写入持久化库和 CSV，请指向仓库外的私人目录。不要将这些变量设置在公共 CI 中。

| 现象 | 建议 |
| --- | --- |
| 401 | 检查 API Key 是否完整、是否已撤销 |
| 403 | 检查权限和网络。在允许直连的网络上可试用应用内的直连选项 |
| 404 或查不到玩家 | 确认游戏平台和昵称大小写，避免使用 Steam 数字 ID |
| 429 | 稍后再试。[默认开发额度](https://documentation.pubg.com/en/rate-limits.html)为每分钟 10 次，单局详情不占该额度 |
| 部分对局未同步 | 比赛结束后可能有处理延迟。刷新重试，已保存的记录不会重复下载 |

## 许可

原创代码按 [MIT](LICENSE) 开源。DropLog 与 KRAFTON 或 PUBG Corporation 无隶属关系，请遵守 [PUBG API 使用条款](https://developer.pubg.com/tos)。

PUBG, PLAYERUNKNOWN’S BATTLEGROUNDS and all related logos are trademarks of PUBG Corporation or its affiliates.
