# Echo_Kill

| 项目 | 规格 |
| --- | --- |
| 游戏名称 | Echo_Kill |
| 中文标题 | 锈潮作坊：七号泊位 |
| 运行平台 | Windows 独立游戏（EXE） |
| 启动文件 | `Echo_Kill.exe`（64 位） |

[1.0 开发与验收清单](Docs/ROADMAP.md) · [验收记录](Docs/验收记录.md)

## Windows 本地开发

在工程根目录打开 PowerShell。首次执行 `.\Scripts\Setup.ps1`，下载并校验锁定的两个便携包；已有压缩包则离线复用。使用 Windows 中文字体（优先黑体）。不需要配置全局 PATH 或安装 IDE。

| 目的 | 命令 |
| --- | --- |
| 构建并启动 | `.\Scripts\Run.ps1` |
| 仅构建 | `.\Scripts\Build.ps1` |
| 全量重编译到指定版本 | `.\Scripts\Build.ps1 -Clean -Version Dev` |
| 编译后进行隐藏窗口实机渲染测试 | `.\Scripts\Test.ps1` |
| 复测已有程序 | `.\Scripts\Test.ps1 -NoBuild -Version Dev` |
| 全量打包并从中文路径两次启动 | `.\Scripts\Package.ps1 -Version Dev` |

默认输出 `Builds/Dev/Echo_Kill.exe`。使用 `Esc` 退出。玩家和测试数据分别在程序旁的 `UserData/Player` 和 `UserData/Test`。不要将 `UserData` 放进分发包。
