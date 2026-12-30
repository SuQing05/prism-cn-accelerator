# Prism CN Accelerator

面向 Linux 的非官方 [Prism Launcher 12.0.0](https://github.com/PrismLauncher/PrismLauncher/tree/12.0.0) 下载加速补丁。继续使用 Prism 的「添加实例」和管理界面，不需要再打开一个下载器。

> 这是源码补丁和辅助脚本，不是 Prism 官方发行版。仓库不提供预编译启动器、游戏本体、账号、整合包或 API 密钥。补丁固定在 12.0.0，不会自动获得后续安全修复。

## 做了什么

| 环节 | 处理方式 |
| --- | --- |
| FTB | 尝试匹配 CurseForge 同版本 ZIP，按官方清单校验可复用文件；未命中走原生下载。FTB 自有服务器保持单并发。 |
| CurseForge / Modrinth | 带摘要的公开文件优先尝试 MCIM，失败回源。登录和平台 API 请求不经过文件镜像。 |
| 游戏资产和依赖 | 对配置为 BMCLAPI、具有校验值且能映射的文件，比较实际下载耗时，限流时退避；相同资产只请求一次。 |
| 本地元数据（可选） | 同步官方快照，核对索引，替换下载地址并重算索引摘要。静态服务仅监听 `127.0.0.1:18473`。 |
| 中文界面 | 触发本地已有翻译包重新加载，降低在线翻译更新延迟的影响。 |

网络服务可能限流或缺少新版本，不能保证每个资源都加速。校验用于确认下载内容和上游清单一致，不代表第三方模组安全。只安装你信任的整合包。

## 构建

目标环境为 Arch Linux / CachyOS、Qt 6、systemd 用户会话。按[上游构建说明](https://prismlauncher.org/wiki/development/build-instructions/)安装依赖，另需 Python 3、requests、curl、KDialog。标准构建包含 Java 辅助程序，需要 JDK；建议使用 GNU Make、GCC、CMake、Git、ECM、Qt 6 NetworkAuth、SVG、libarchive、cmark、qrencode、tomlplusplus 和 zlib。

```bash
./build.sh
python3 native-tests/run.py
./install-user.sh
~/.local/bin/prismlauncher-zh
```

不需要 sudo。构建脚本获取上游标签与锁定的 NBT 子模块；`JOBS=2 ./build.sh` 可降低内存占用。安装到 `~/.local/opt/prism-native-12`，不会卸载系统版或替换原菜单。可在 KDE 菜单编辑器将启动命令设为用户主目录下 `.local/bin/prismlauncher-zh` 的绝对路径，保留 `%U` 参数。使用默认数据目录，建议先备份实例、存档，并完全退出已有 Prism。首次运行请正常选择语言和登录。

## 可选：本地元数据与 BMCLAPI

在首次启动生成配置并退出 Prism 后执行：

```bash
~/.local/bin/prism-meta-sync
~/.local/bin/prism-download-source local
```

需要访问 GitHub，首次同步需要数百 MB 磁盘空间。后续通过启动脚本按需启动本地服务，距离上次同步超过一天时在后台检查。若没有可用快照，请先用官方源。切换前退出 Prism，`~/.local/bin/prism-download-source official` 恢复官方元数据和资产地址。`PRISM_NO_MCIM=1 ~/.local/bin/prismlauncher-zh` 可关闭程序内分流和 FTB 批量助手，不会改写已保存的源设置。`pages` 和 `fastly` 是可选第三方元数据，信任边界与官方源不同。

## 验证与限制

- `native-tests/run.py`：18 组模拟网络测试，覆盖双向回退、校验失败、HTTP 429、取消和请求头隔离。需要已构建的 GNU Make 目录。
- `native-tests/ftb.py`：联网测试 FTB StoneBlock 4 1.27.0，需要本机存在 `~/.cache/prism-ftb-bulk`，可能下载超过 1 GB。
- `native-tests/game.py`：联网抽测资产与 LWJGL，需要本机已有 Minecraft 1.21.1 资源索引 17。
- 本地开发版本使用同版本的发行版 Java 辅助文件。公开构建脚本保留上游 JDK 构建流程，未在所有发行版重测。
- 本仓库不负责分发具有第三方服务授权的二进制文件；自行构建和分发时请遵守上游有关服务凭据、商标与许可的要求。

## 许可与致谢

GPL-3.0-only，见 [LICENSE](LICENSE) 和 [上游版权说明](COPYING.md)。本项目独立维护，与 Prism Launcher、FTB、CurseForge、Modrinth 及其镜像服务无隶属关系。

参考：[Prism 官方元数据](https://github.com/PrismLauncher/meta-launcher) · [BMCLAPI](https://bmclapi2.bangbang93.com/) · [MCIM](https://github.com/HyacinthHaru/mcim-rust-api) · [PCL](https://github.com/Meloong-Git/PCL) · [社区元数据映射方案](https://github.com/SheepYhangCN/prism-meta-bmclapi)
