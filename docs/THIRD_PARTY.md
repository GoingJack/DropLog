# 依赖与声明

DropLog 的原创代码、图标和程序生成的插画使用 MIT 许可证。MIT 不覆盖游戏数据、商标、Qt 动态库、Microsoft 运行库或其第三方组件。

## Windows 本地运行包

- DropLog 以动态链接方式使用 Qt 6.8.3 的 Core、Gui、Widgets、Network、Sql 模块及相关插件，按 GNU LGPL v3 使用。这些库由 The Qt Company 和 Qt 贡献者提供，可按其许可条件修改和替换。允许为调试修改后的库而进行逆向工程。
- 运行包中的 `licenses` 目录附含 Qt 的 LGPL v3、GPL v3 许可文本、其他许可文件和 Qt 组件清单。对应的 Qt 源码归档 `qtbase-everywhere-src-6.8.3.tar.xz` 与运行包放在同一目录，亦可从 [Qt 下载站](https://download.qt.io/archive/qt/6.8/6.8.3/submodules/qtbase-everywhere-src-6.8.3.tar.xz) 取得。上游源码中附有各组件的版权及归属信息。
- SQLite 由 Qt 的 QSQLITE 插件提供。详见 [SQLite 版权说明](https://sqlite.org/copyright.html)。
- Microsoft Visual C++ 运行库由 Microsoft 提供，适用其各自的分发条件。构建时请使用有权再分发的运行库。如有需要，可使用 [微软官方安装包](https://learn.microsoft.com/cpp/windows/latest-supported-vc-redist)。
- 公开分发二进制前，请核对所用工具链、模块和第三方许可，同时提供对应版本的 Qt 源码与许可告知。参见 [Qt 开源许可说明](https://www.qt.io/development/download-open-source)。

## 游戏数据

独立开源项目，未经 KRAFTON 或 PUBG Corporation 赞助或背书。数据通过 [PUBG Developer API](https://developer.pubg.com/) 获取，使用须遵守 [官方条款](https://developer.pubg.com/tos)。示例数据均为虚构，地图插画不代表真实地图布局。

PUBG, PLAYERUNKNOWN’S BATTLEGROUNDS and all related logos are trademarks of PUBG Corporation or its affiliates.
