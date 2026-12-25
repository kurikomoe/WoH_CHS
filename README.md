[![Github All Releases](https://img.shields.io/github/downloads/kurikomoe/WoH_CHS/total.svg)]()

## 介绍
游戏名：魔法使之夜 (Steam)

游戏链接：https://store.steampowered.com/app/2052410/

汉化：澄空汉化 Switch 版搬运，[传送门](https://mahotsukaicn.github.io/)


## 版权声明

所有版权归游戏开发商和原汉化组所有。

## Steam 汉化补丁（x64，SIG 扫描版）

实测版本为 **ver 1.2，Steam Build 27223256**。补丁保留 Steam 原版 `WoH.exe` 和 HFA 资源。

已整合 [sprinox 的 PR #4](https://github.com/kurikomoe/WoH_CHS/pull/4) 提供的字体对齐和四张章节标题修正。无需额外运行批处理或 DeltaPatcher。移走 `chapters` 文件夹即可单独停用标题修正。

1. 若装过会替换主程序的旧补丁，先恢复 Steam 原版 `WoH.exe`。退出游戏，备份同名文件。
2. 将 `WoH_CHS-SIG-x64.7z` 解压到游戏目录。保留包内的 `steam_appid.txt`，否则独立启动时 Steam 可能重新拉起未加载汉化的进程。
3. 登录 Steam，运行 **`WoH_CHS.exe`**，使用游戏内的简体中文。改语言后需退出游戏再启动。直接从 Steam 运行原版仍可用。

标题栏会显示“澄空汉化／KurikoMoe 移植”。游戏目录的 `WoH_CHS.log` 会记录扫描到的 RVA 和替换结果。简中启动后，本次日志应包含 `Hooks installed`、50 张字图和 `script_text_zc.ctd replaced`。卸载时移除本包添加的文件和日志，恢复同名文件的备份。

### 构建及测试

使用 x64 MSVC、CMake 3.20+ 和 vcpkg。设置好 `VCPKG_ROOT` 并将 vcpkg 加入 PATH，在仓库根目录运行 PowerShell。

```powershell
Set-Location patches/launcher
vcpkg install detours:x64-windows-static
cmake -S . -B build -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
cpack --config build/CPackConfig.cmake -C Release -B build
```

产物为 `patches/launcher/build/WoH_CHS-SIG-x64.7z`。打包时从 `new_font_build/fonts_patch.7z` 提取配套的 `fonts/remapped.txt` 和 50 张字图，从 `image` 取四份 MZP，不包含游戏 EXE。支持通过 `just setup` 和 `just package` 构建。

CTest 将仓库旧版 EXE 当作只读数据，验证入口、相对调用、不同编译器生成的指令，以及特征缺失、重复和映像截断时的拒绝行为。已安装补丁后，可追加测试本机 HFA、译文、字库与章节图。测试会比较所有图块和可见性标记，并模拟调用游戏解码器。以下命令不会启动游戏。

```powershell
.\build\Release\woh_tests.exe (Resolve-Path ..\..\Analysis\ida\WoH.exe.unpacked.exe) 'G:\SteamLibrary\steamapps\common\WITCH ON THE HOLY NIGHT'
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

bin2cpp 真好用.jpg，希望下次能直接把 dll 也丢进去，减少分发的文件数量。
> 20250217 直接 enigma-virutalbox-engine 打包算了（


## 旧版字库重建流程

```shell
tools/ccit 目录下，导出 font ccit 映射信息
> cargo run -- --ccits ..\font3.ccit.bin --ccits ..\H.ccit.bin --ccits ..\italic.ccit.bin --ccits ..\normal.ccit.bin --output orig_ccit.json

tools 目录下,重建字库映射，重建字库图，拷贝到目标文件夹
> python3 build_mapping.py &&  python3 draw_font.py && cp font_rebuild/* ../Game/fonts/ -r

在 patches/launcher 下编译并安装到仓库的 Game 测试目录（须已有原版 WoH.exe）
> just run
```



