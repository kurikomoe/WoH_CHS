魔法使之夜 Steam 简体中文补丁（x64，SIG 扫描版）

适用于 Windows 上的 Steam 正版，已在 ver 1.2（Build 27223256）测试。
译文来自澄空汉化组 Switch 版，KurikoMoe 移植。感谢 sprinox 提供字体对齐和章节标题修正。
项目 https://github.com/kurikomoe/WoH_CHS/pull/4 。版权归原权利人所有。

安装与启动
1. 退出游戏。若曾安装覆盖主程序的旧版补丁，请先恢复 Steam 原版 WoH.exe。
2. 将本压缩包内容解压到 WoH.exe 所在目录。若已有同名文件或 fonts 目录，请先备份。
3. 登录并保持 Steam 运行，双击 WoH_CHS.exe。游戏内使用简体中文，切换语言后需退出并重新启动汉化启动器。
4. 标题栏出现“澄空汉化／KurikoMoe 移植”表示挂钩成功。直接从 Steam 启动 WoH.exe 仍为原版。

请保留配套的 fonts/remapped.txt 和 50 张字图。chapters 包含四张章节图的修正，
启动时仅合并简中部分，保留新版的其他语言，无需运行 DeltaPatcher。移走 chapters 可单独关闭章节修正。
steam_appid.txt 指明游戏 ID 2052410，
使独立启动时 Steam 不会重新拉起未加载汉化的游戏进程。本包不含游戏主程序，也不覆盖 HFA 资源包。

排查与卸载
若更新后不能使用，请查看游戏目录的 WoH_CHS.log。正常情况下有 Hooks installed 和
script_text_zc.ctd replaced 记录。缺失或重复的代码特征会停用替换，请保留日志供排查。
Chapter images: 4/4 ready 表示四张修正已准备好。显示 0/4 时使用原版章节图，译文和字体仍可用。
卸载时退出游戏，移除本包添加的文件、fonts、chapters 目录和日志。如有安装前备份，请恢复原文件。
