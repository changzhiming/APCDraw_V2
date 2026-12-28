# APCDraw 组态平台

C++17 + Qt 5.14 或更高的 Qt 5 + CMake。`APCDraw` 是编辑器, `apcrun` 运行保存的 `.apc` 工程。设备协议只支持 Modbus TCP。

## 编译与运行

```bash
cmake -S . -B build                 # 自动选用模块齐全的最新 Qt 5
cmake --build build                 # 默认 Release, Visual Studio 需加 --config Release
ctest --test-dir build              # 引擎和界面测试 (内置 Modbus 从站)

./build/APCDraw
./build/apcrun 工程.apc             # 正式运行
./build/apcrun --debug 工程.apc     # 调试模式: 可监视/写入标签
```

要指定 Qt 版本, 配置时加 `-DCMAKE_PREFIX_PATH=<Qt 目录>/gcc_64`; 新装 Qt 后删掉 `build/` 重新配置才会重新选择。

需要 Qt 模块: Quick Controls 2, SerialBus, Sql (SQLite)。驱动插件放在可执行文件旁的 `drivers/`。

## 目录

```
src/app/        两个程序的入口, 给界面用的工程接口 (ProjectStore), 系统辅助 (System)
src/core/       工程文件 (ProjectDb), 运行引擎 (Engine), 报警 (Alarms), 用户 (Users), 历史数据 (History), 驱动接口
src/drivers/    驱动插件
qml/shared/     主题, 工程数据模型, 脚本接口, 控件注册表, 字段定义
qml/page/       页面和控件 (编辑器与运行程序共用)
qml/editor/     编辑器界面
qml/runtime/    运行界面
resources/      SVG 图标
tests/
```

## 使用流程

1. 文件 → 新建工程, 左侧"窗口"点 +
2. 左侧"设备"点 + (IP / 端口 / Unit ID)
3. 工具栏的标签图标 (地址从 0 开始, 不是 40001 写法)
4. 控件库选类型, 在画布上拖出; 右侧属性面板绑定标签、表达式和脚本
5. 工具栏的报警 / 用户图标
6. Ctrl+S 保存, F5 运行

画布操作: 拖动移动, 拖控制点缩放, 框选或 Ctrl+点击多选, 方向键微调, Del 删除, Ctrl+滚轮缩放, Ctrl+Z / Ctrl+Y 撤销重做, Esc 回到选择工具。

标签管理: 分组用 `/` 分级 (如 `一车间/水泵`), Ctrl / Shift 多选后可批量修改。标签改名会同步控件绑定和报警, 表达式和脚本里的名称需要手动改。

## 脚本

```js
GB.tag('液位')                 // 读标签
GB.write('阀', 1)              // 写标签
GB.openPage('窗口名'); GB.closePage('窗口名')
```

表达式中可直接用 `value` (本控件绑定的标签) 和 `tag('名称')`。

配置了用户后, 手动写入需要登录; 定时、变量变化、报警等自动脚本不受登录限制。

## 工程文件

一个工程就是一个 `.apc` 文件 (SQLite), 包含配置、图片、历史版本 (每次保存记录一份, 保留 50 份)、历史数据和日志 (默认保留 90 天)。

- 程序运行时旁边会有 `-wal` / `-shm` 临时文件, 拷贝工程请先关闭编辑器和 apcrun。
- 历史版本和工程在同一个文件里, 防误改但不防文件丢失, 重要工程请另外备份。
- "另存为"复制配置、图片和历史版本, 不带历史数据和日志。

## 扩展

- 新图标: 放进 `resources/icons/` 并登记到 `resources/resources.qrc`。
- 新控件: 在 `qml/page/visuals/` 写一个外观, 在 `qml/shared/Registry.js` 登记; 新增的属性还要在 `ControlItem.qml` 声明, 在 `Schema.js` 加字段。
- 新驱动: 实现 `src/core/driver.h` 的 `Driver` 和 `DriverPlugin`, 编译为插件放入 `drivers/`。设备对话框目前只有 Modbus TCP 的参数。
