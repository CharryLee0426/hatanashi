# 无旗（Hatanashi）

原创的单人第三人称动作 Roguelike，使用 Unreal Engine 5.8，目标平台为 macOS（Apple 芯片）和 Windows x64。故事发生在受日本战国时代启发的架空之地：农民左吉要把被掳走的妹妹阿铃带回家，并由此从足轻、武士、旗本一路走到大将。

分层、命名和分支归属见 [Docs/ARCHITECTURE.md](Docs/ARCHITECTURE.md)，验收项目与记录见 [Docs/QA.md](Docs/QA.md)。

## 当前状态（2026-12-25）

**五章和结局都可以在 Mac 上从头玩到尾，但还没有真人打通过。** 打包后的游戏由机器人从新存档一口气打到结局：两个隐藏关、五名 Boss、四次晋升、存档重载和损坏的存档都走过。唯一一次真人试玩约两分钟，死在第一间房，之后改了开头的教学。过程、报告和没有做过的事见 [Docs/QA.md](Docs/QA.md)。

| 部分 | 状态 |
|---|---|
| 第一章：21 个房间、据点、4 种敌人、权藏、26 种恩赐、枯井隐藏关 | Mac 打包版机器人已实测，每局只经过其中一部分房间。手感、难度、可读性和 20–30 分钟的时长**未验证** |
| 帧率 | M4 Pro、高画质、离屏。1920 × 1080（内部 1280 × 720）：权藏战 64–65 帧，第二到四章 67–73 帧。3440 × 1440（内部 44%）：权藏战 59 帧，第五章 60 帧。最慢 1% 只有 28–34 帧。窗口和全屏只测过第一章 1080p（稳在显示器上限 50 Hz）；更高刷新率和 Windows 没测。逐条见 `Docs/QA.md` 第 3 节 |
| 画面 | 未达到 [Docs/ART.md](Docs/ART.md) 的门槛，人物近景差距最大 |
| 声音 | 全部由脚本合成，没有人听过；第二到五章有配乐，第一章没有，都没有人声 |
| Windows | 没有测试机，没有编译过，全部**未验证** |
| 第二章：3 种新敌人、玄斋、17 个房间 | Mac 打包版机器人已实测，每局只经过其中一部分房间。手感、难度、可读性和时长**未验证**；已知的小毛病还没有修完 |
| 第三章：3 种新敌人、朔与望、17 个房间、隐藏关「无名冢」 | Mac 打包版机器人已实测，每局只经过其中一部分房间。手感、难度、可读性和时长**未验证**；人物的衣服和姿势还在改 |
| 第四章：2 种新敌人（薙刀僧、阵太鼓）、绯垣、争夺军旗、16 个房间 | Mac 打包版机器人已实测，每局只经过其中一部分房间。手感、难度、可读性和时长**未验证**；绯垣在 20 米外的冲锋不容易看清，另有几处动作和摆设的小毛病没有修完 |
| 第五章：黑汐严景、结局、10 步的城内路线，三道令（齐射、突击、护卫） | Mac 打包版机器人已实测。手感、难度、可读性和时长**未验证**；严景发令那一段在一半的自动试玩里仍超过全场的三分之一；结尾屋里偏暗，另有几处人物被画面边缘切到 |

## 下载

```sh
git lfs install
git clone https://github.com/CharryLee0426/hatanashi.git
```

大文件约 4.8 GB，走 Git LFS，GitHub 每月的免费下载流量有限。只想看代码和文档，可以先不下载它们：`GIT_LFS_SKIP_SMUDGE=1 git clone …`，以后要用时再运行 `git lfs pull`。

公开仓库的历史从 2026-12-25 的完整版开始。文档里更早的提交号属于发布前的本地历史，在这里查不到；`Tools/QA/compare_replays.py` 要拿那些提交作基准，所以在这里也跑不了旧基准。

## 准备环境

安装后随时可以运行检查。它只读取信息，不改动机器；有 FAIL 时退出码为 1。

```sh
python3 Build/Scripts/doctor.py
```

两个平台都需要：

- Unreal Engine 5.8，从 Epic Games Launcher 安装，需要本人登录 Epic 账号。安装选项里要包含 Engine Source。
- Git LFS、CMake 3.24 以上、Python 3.9 以上。克隆后运行 `git lfs install --local && git lfs pull`。
- 至少 60 GB 可用空间，建议 150 GB。这是本项目定的数字，不是 Epic 的要求。

**macOS**

- 还需要 Ninja，以及装有 Metal 工具链的 Xcode：`xcodebuild -downloadComponent MetalToolchain`。
- Epic 为 5.8 列出的 Xcode 是最低 26.0、推荐 26.1.1，并注明 26.4 不兼容（[官方页面](https://dev.epicgames.com/documentation/en-us/unreal-engine/macos-development-requirements-for-unreal-engine?application_version=5.8)）。Xcode 27 不在列表中。
- 在 macOS 27 上用 Xcode 27 构建时，引擎必须是 **5.8.4 或更新的 5.8 补丁版**，更早的版本会在生成 `.app` 的最后一步失败（[用户报告](https://forums.unrealengine.com/t/2840411)，[5.8.4 更新说明](https://forums.unrealengine.com/t/5-8-4-hotfix-released/2842775)）。
- 如果 Xcode 27 仍然不行，可以并排安装第二份 Xcode，用 `DEVELOPER_DIR` 指定。Epic 工程师在论坛上说 26.6 可在 macOS 27 上使用（[帖子](https://forums.unrealengine.com/t/2746676)）。下载旧版 Xcode 需要登录 Apple 账号。

**Windows**

- Visual Studio 2022 17.14 以上或 2026，勾选「使用 C++ 的桌面开发」和「使用 C++ 的游戏开发」。
- MSVC 工具集最低 14.44.35211，推荐 14.50.35723，不支持 14.51；Windows SDK 最低 10.0.22621，推荐 10.0.26100 以上（[官方页面](https://dev.epicgames.com/documentation/en-us/unreal-engine/setting-up-visual-studio-development-environment-for-cplusplus-projects-in-unreal-engine)）。

## 打包

macOS（arm64）：

```sh
Build/Scripts/package_mac.sh
# 使用第二份 Xcode
DEVELOPER_DIR=/Applications/Xcode_26.6.app/Contents/Developer Build/Scripts/package_mac.sh
```

Windows（x64）：

```powershell
powershell -ExecutionPolicy Bypass -File Build\Scripts\package_win.ps1
```

默认打 Development 包。发布包加 `--config Shipping`（Windows 为 `-Config Shipping`）；此时如果还有数据目录没有合并，脚本会直接失败。

和别人共用机器时加 `--jobs 4`（Windows 为 `-Jobs 4`），限制同时编译的文件数。

脚本依次运行：环境检查、核心测试、数据与授权检查、编译编辑器、生成启动地图、BuildCookRun，最后启动打好的游戏并加上 `-HataSmoke`。测试时会弹出游戏窗口，几秒后自己关闭。

| 结果 | 退出码 | 含义 |
|---|---|---|
| PASS | 0 | 每一步都检查完整，游戏输出 `HATA_SMOKE PASS` 并传回一张不是单一颜色的画面，而且打包时没有未提交的文件 |
| INCOMPLETE | 3 | 没有失败，但有的检查没做或只做了一部分，或者打包时有未提交的文件。报告会写明是哪一项 |
| FAIL | 1 | 有一步失败 |

PASS 证明的是：能启动、角色出现、镜头没有对着天或地、画出了东西、数据能读、存档能写入并读回。它不能代替完整关卡、Boss 战和帧率实测。

加 `--autoplay slice boss:real death save ch2`（Windows 为 `-Autoplay`）后，打好的游戏还会按脚本自己玩，用的是和玩家相同的按键与摇杆输入。不带 `:real` 时没有画面、比真实时间快；带 `:real` 时开窗口、按真实时间，报告里会有截图和帧率。机器人走得通只说明流程没有断。

要看连续画面，用 `python3 Tools/QA/record_movie.py Dist/Mac-Development/Hatanashi.app boss out/boss.mp4` 录成视频（需要 ffmpeg，没有声音，不能用来判断帧率）。

成品在 `Dist/<平台>-<配置>/`，报告、日志和游戏传回的画面在 `Dist/Reports/`，失败时也有报告。这些都不进 Git。

## 导入资产

`Tools/Editor/import_assets.py` 把 `SourceArt/` 和 `SourceAudio/` 变成 `Content/Hata/` 下的贴图、材质、网格、声音和两间农舍的小关卡。打包脚本不会运行它。

```sh
python3 Tools/Editor/import_assets.py          # 只检查源文件并列出计划，不需要引擎
"/Users/Shared/Epic Games/UE_5.8/Engine/Binaries/Mac/UnrealEditor-Cmd" "$PWD/Hatanashi.uproject" \
  -run=pythonscript -script="$PWD/Tools/Editor/import_assets.py" -unattended -stdout -FullStdOutLogOutput
```

- 只有出现 `HATA_IMPORT PASS` 才算成功。脚本会把导入后的尺寸、位置、LOD、面数、碰撞体、骨骼和材质与 `asset_manifest.json` 对比，不一致就失败；资产此时已经保存，可以打开检查。
- 可以重复运行：源文件没有变的资产会跳过，变了的会重新导入。手工改过的资产在源文件变化后会被覆盖。
- 动画、特效和界面分别由 `import_anim.py`、`import_fx.py`、`import_ui.py` 导入，22 张地图由 `build_rooms.py` 生成，命令写在各文件开头。
- 生成的 `.uasset` 走 Git LFS，每个文件都要在 `LICENSES/assets.csv` 有一行，由 `python3 Tools/QA/record_generated.py` 登记。

## 测试

以下检查都不需要引擎。每次推送时，`.github/workflows/core.yml` 会在 macOS、Windows 和 Linux 上运行同样的内容：

```sh
sh Tests/run.sh                                  # 玩法核心；加 --sanitize 使用内存与未定义行为检查
python3 -m unittest discover -s Tools/QA/tests   # 工具自身的测试
python3 -m unittest discover -s Build/Scripts    # 打包脚本自动游玩部分的测试
python3 Tools/QA/validate_rooms.py               # 房间文件；加 --engine <UnrealEditor 的路径> 会在引擎里走一遍
python3 Tools/QA/validate_data.py                # 各 JSON 之间引用的 id 是否都存在
python3 Tools/QA/validate_licenses.py            # Git 中每个二进制文件的授权和哈希
```

`validate_data.py` 和 `validate_licenses.py` 的退出码：0 表示全部检查过且没有错误，1 表示有错误，3 表示没有错误、但什么都没检查或只检查了一部分。`validate_rooms.py` 只有 0 和 1。`validate_data.py` 会列出缺少的数据和等待它们的 id，加 `--strict` 时缺数据也算错误。`validate_licenses.py` 还要求 `Source*/` 下的每个二进制文件都在 Git LFS 中。

## 目录

| 路径 | 内容 |
|---|---|
| `Source/HataCore` | 玩法规则，纯 C++20，不依赖引擎 |
| `Source/Hatanashi` | 引擎层：角色、输入、镜头、存档读写 |
| `Content/Data` | 数值与文本，JSON |
| `SourceArt`、`Tools/Art` | 资产源文件与生成脚本 |
| `Tools/Editor` | 在编辑器里运行的 Python 脚本 |
| `Tools/QA`、`Tests` | 不需要引擎的检查和测试 |
| `Build/Scripts` | 环境检查与打包 |
| `LICENSES/assets.csv` | 每个二进制资产的来源、作者、授权和 SHA-256 |

## 已知风险

- **macOS 分发**：没有付费的 Apple Developer 账号就无法公证。未公证的版本从网上下载到别的 Mac 后，会被系统拦下。
- **应用标识待确认**：打包后的标识是 `com.hatanashi.game`，由开发方暂定。macOS 按它存放存档，正式发布后不能再改；想换成自己的域名，要在发布前改 `Config/DefaultEngine.ini`。
- **macOS 编辑器启动崩溃**：有用户报告 5.8 在 macOS 26.5 及以后启动即崩溃，加启动参数 `-BindlessOff` 可以绕过，但会降低性能（[帖子](https://forums.unrealengine.com/t/2722969)）。本机用命令行编辑器和打包后的游戏没有遇到，带界面的编辑器还没有打开过。
- **沙盒**：打包后的 macOS 游戏默认在沙盒中运行，存档位于 `~/Library/Containers/` 下，不在项目目录里。
