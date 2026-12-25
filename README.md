[![Github All Releases](https://img.shields.io/github/downloads/kurikomoe/WoH_CHS/total.svg)]()

## 介绍
游戏名：魔法使之夜 (Steam)

游戏链接：https://store.steampowered.com/app/2052410/

汉化：澄空汉化 Switch 版搬运，[传送门](https://mahotsukaicn.github.io/)


## 版权声明

所有版权归游戏开发商和原汉化组所有。

## Steam 汉化补丁 2.0.0（Windows x64）

适用版本为 **Steam ver 1.2，Build 27223256**。补丁包含澄空汉化组的简中译文，以及 [sprinox 的 PR #4](https://github.com/kurikomoe/WoH_CHS/pull/4) 提供的字体对齐和四张章节标题修正。

1. 退出游戏，等待 Steam 完成更新。若曾为旧补丁设置过 Steam 启动选项，请清除这些选项。
2. 在 Steam 库中右键游戏，选择「管理」→「浏览本地文件」。将 `WoH_CHS-2.0.0-x64.7z` **完整解压到该目录并覆盖同名文件**。
3. 在 Steam 点击「开始游戏」，使用简体中文。切换语言后请重启游戏。

标题栏显示「澄空汉化／KurikoMoe 移植」表示补丁已加载。`WoH.exe` 旁应有 `WoH_data.dll`、`steam_appid.txt`、`fonts/` 和 `chapters/`。启动时会在同目录临时生成 `WoH.runtime.exe`，正常退出后自动清理。若提示文件已存在，请确认游戏进程均已退出，再移走残留的临时文件。

**还原原版**时，退出游戏，在 Steam 的「属性」→「已安装文件」中验证游戏文件完整性即可恢复原版主程序。可另外移除本补丁添加的 DLL、`steam_appid.txt`、资源文件夹、说明和日志。Steam 更新可能覆盖补丁，游戏版本变化后请先确认补丁兼容性。

### 构建及测试

使用 x64 MSVC、CMake 3.20+ 和 vcpkg。设置好 `VCPKG_ROOT` 并将 vcpkg 加入 PATH。在仓库根目录运行 PowerShell，将 `$game` 改为装有原版游戏的目录。

```powershell
$game = 'G:\SteamLibrary\steamapps\common\WITCH ON THE HOLY NIGHT'
Set-Location patches/launcher
vcpkg install detours:x64-windows-static
cmake -S . -B build -A x64 "-DWOH_GAME_EXE=$game\WoH.exe"
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
cpack --config build/CPackConfig.cmake -C Release -B build
```

产物为 `patches/launcher/build/WoH_CHS-2.0.0-x64.7z`。构建时校验 Steam 1.2 原版程序的 SHA-256，再将原件作为 Windows 资源编入 `WoH.exe`。构建过程只读取游戏目录。发布包包含游戏原版主程序，分发前请确认再分发权限。适配新版本时需复核游戏行为、资源和特征，再更新 `CMakeLists.txt` 内的版本及摘要。

打包时从 `new_font_build/fonts_patch.7z` 提取配套的 `fonts/remapped.txt` 和 50 张字图，从 `image` 取四份章节图。启动器释放原版程序后回读并核对 SHA-256，通过后才会加载游戏和补丁 DLL。译文和图片由 DLL 在运行时替换，不改写游戏 HFA 文件。

未指定 `WOH_GAME_EXE` 时仍可编译 DLL 和运行旧版 SIG 测试。指定原版程序后，CTest 还会在临时目录内测试资源校验、缺少依赖、临时文件清理及同名文件保护。将补丁解压到 `build/check` 后，可用以下命令对照本机 HFA 测试译文、50 张字图和四张章节图，整个过程不会启动游戏。

```powershell
.\build\Release\woh_tests.exe (Resolve-Path ..\..\Analysis\ida\WoH.exe.unpacked.exe) $game (Resolve-Path .\build\check)
```

### 更新后如何排查

- Steam 版在 DLL 加载时还没有可扫描的最终代码。补丁等到游戏创建主窗口，扫描主模块的 `.text`，用 x64 异常表确定函数入口。特征定义集中在 [signatures.cpp](patches/launcher/hooks/signatures.cpp)。缺失、重复或无效的特征会停用替换，不会回退到旧地址。
- 脚本在 LenZu 包装函数里替换。通过特征中的 `call rel32` 解析游戏分配器，将译文交给游戏管理。原始脚本由 `data00200.hfa` 中的 `script_text_zc.ctd` 按完整内容识别。
- 字库根据 `data00100.hfa` 内简中 MZP 的 MZX0 数据头匹配。只替换解压成功且大小正确的目标页，保留斜体页 38–40。更换字库时要同步更新映射后的译文。
- 章节图使用同一资源加载入口的 `mrgd00` 分支。启动时从 `data02000.hfa` 按名读取 0416、0417、0420、0421，合并简中区域的第 41–60 块及可见性标记，重新计算偏移。保留原图尺寸与其他语言（含 1.2 的韩文）。日志中的 `Chapter images: 4/4 ready` 表示合并完成，实际加载时另记图片名和解码器返回码。资源缺失或布局不符时仅停用章节图。
- 如果日志出现 `Patch disabled`，请记录完整错误和 Steam Build ID。重新编译导致的指令变化、资源格式变化和新增剧本行仍可能需要适配。


## 目录说明：

switch: 澄空switch版 dump，提取澄空汉化文本

Game: 用于测试的游戏放这儿，Archive 里面删除了所有的 hfa 文件

patches: 用于开发汉化补丁

tools: 各种解包和字库生成

unpack: steam 版解包文件，主要放文本和字库图

Analysis: 从各个角落收集的分析

##  分析说明

一些分析文件放在了 Analysis 中，包含 x64dbg db, ida pro 数据库和 note.h

具体的封包格式需要参见 psp-hunex-xx 的 py 文件。

目前 CG 封包的 bmpType == 0xC 还没分析，不过有生之年吧

## 旧版字库重建流程

```shell
tools/ccit 目录下，导出 font ccit 映射信息
> cargo run -- --ccits ..\font3.ccit.bin --ccits ..\H.ccit.bin --ccits ..\italic.ccit.bin --ccits ..\normal.ccit.bin --output orig_ccit.json

tools 目录下,重建字库映射，重建字库图，拷贝到目标文件夹
> python3 build_mapping.py &&  python3 draw_font.py && cp font_rebuild/* ../Game/fonts/ -r

```
