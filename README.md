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
| 双进程房主与好友测试 | `.\Scripts\TestRoom.ps1` |
| 全量打包并从中文路径两次启动 | `.\Scripts\Package.ps1 -Version Dev` |

默认输出 `Builds/Dev/Echo_Kill.exe`。使用 `Esc` 退出。玩家和测试数据分别在程序旁的 `UserData/Player` 和 `UserData/Test`。不要将 `UserData` 放进分发包。

搬运时按空格可在甲板放下箱子，按 Q 标记前方位置 7 秒。

共享电力：在铺内左侧蓝色生产机旁按 E 接电。在沉船橙色母机旁按 E 挂接，队友在码头高吊机旁按 E 切电。再次操作同一设备会断开供电。两台设备各自保留已完成的进度。

九十秒委托：新局在柜台由房主按 R 开始，按 F 选择当前工位的替代操作。柜台可退 4 币延期 18 秒，右侧设备可牺牲 2 点堤防为吊机供电，沉船可拆下控制芯并带回柜台。倒计时结束自动结算，房主按 R 回到试航起点。

局域网测试：标题画面按 H 开房（TCP 27077）。好友按 J，输入房主局域网 IPv4 地址后回车。同机第二个窗口可直接回车使用 `127.0.0.1`。Esc 打开菜单，L 离开房间。当前测试版未实现断线恢复，请用新局测试。

首航：按 Enter 入场。鼠标转向，WASD 行走，Shift 快走。在门外双灯之间按 E 登艇，W/S 前进或倒车，A/D 转舵。驶向高桅灯，靠近后按 E 上沉船，到橙色封箱旁按 E 搬起。原路登艇返回，进门到柜台按 E 入库。Esc 返回菜单，再按一次退出。
