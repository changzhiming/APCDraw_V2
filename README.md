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
src/core/       工程文件 (ProjectDb), 运行引擎 (Engine), 界面接口 (Runtime), 存储线程 (Storage), 报警, 用户, 历史数据, 驱动接口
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

设备, 标签, 报警, 用户和窗口的修改都只在内存中, Ctrl+S 时一起写入工程, 都可以撤销。

## 标签质量和写入

- 内存变量重启后归零; 设定值, 累计量等不能丢的数据请存在 PLC 里。
- 质量不正常时控件显示 `---` 或变橙色, 鼠标悬停可看质量和采集时间。超过 5 个刷新周期 (至少 5 秒) 没有新数据算"数据过期"。
- 写入以设备应答为准: 控件外框蓝色为写入中, 绿色为成功, 红色为失败。成功表示设备已接受, 不代表现场机构已经动作, 关键设备请看反馈信号。
- 按钮, 开关, 输入框可勾选"操作确认" (点动按钮不支持)。

## 脚本

```js
GB.tag('液位')                 // 当前值; 质量不正常时为 undefined
GB.quality('液位')             // 正常 / 等待数据 / 通讯中断 / 地址错误 / 设备异常 / 数据过期 / 配置错误
GB.time('液位')                // 最近一次采集成功的时间 (Date), 从未成功为 undefined
GB.unit('液位')                // 单位
GB.write('阀', 1)              // 写标签, 返回是否已提交; 失败时弹出提示
GB.write('阀', 1, function(ok, error) { ... })     // 设备应答后调用, 失败提示由脚本自己处理
GB.confirm('确认启动?', function() { ... })        // 弹出确认框
GB.message('文字')             // 弹出提示
GB.level()                     // 0 访客, 1 操作员, 2 工程师, 3 管理员; 没有配置用户时为 3
GB.openPage('窗口名'); GB.closePage('窗口名')
```

控件脚本里还可以用 `value`, `control` (控件本身) 和 `write(值)`; 窗口脚本里可以用 `page`。

表达式中可直接用 `value` (本控件绑定的标签) 和 `tag('名称')`。

配置了用户后, 手动写入需要登录; 定时、变量变化、报警等自动脚本不受登录限制。

## 运行时的线程

| 线程 | 内容 |
|---|---|
| 采集 | `Engine`: 驱动, 标签, 报警 |
| 存储 | `Storage` / `History`: 历史和日志的写入, 查询, 导出 |
| 界面 | QML 和脚本, 只通过 `Runtime` (QML 中的 `Rt`) 访问引擎 |

- 脚本死循环或查询很慢时, 采集, 报警判断和存储照常进行; 但报警脚本在界面线程执行, 会跟着停。
- 只刷新正在显示的窗口用到的标签, 每 100 ms 一次; 更短的脉冲不会触发"变量变化时"脚本。
- 窗口第一次打开时才创建, 隐藏后停止刷新和脚本。采集, 报警和历史与窗口无关。

## 工程文件

- `工程.apc` (SQLite): 配置, 图片, 历史版本 (每次保存记录一份, 保留 50 份)。
- `工程.history.db` (SQLite): 历史数据和日志, 运行时自动生成, 默认保留 90 天。删掉不影响工程; 损坏时改名保留并新建。


说明:

- 程序运行时旁边会有 `-wal` / `-shm` 临时文件, 拷贝前请先关闭编辑器和 apcrun。
- 历史版本在工程文件里, 防误改但不防文件丢失, 重要工程请另外备份。
- "另存为"不带历史数据。新建工程覆盖同名文件时, 原来的历史数据改名保留。
- 工程文件带格式版本号: 旧版本打开时自动升级 (升级后旧软件不能再用), 更新版本保存的工程会拒绝打开。升级步骤写在 `ProjectDb::upgrade()`。

## 扩展

- 新图标: 放进 `resources/icons/` 并登记到 `resources/resources.qrc`。
- 新控件: 在 `qml/page/visuals/` 写一个外观, 在 `qml/shared/Registry.js` 登记; 新增的属性还要在 `ControlItem.qml` 声明, 在 `Schema.js` 加字段。
- 新驱动: 实现 `src/core/driver.h` 的 `Driver` 和 `DriverPlugin`, 编译为插件放入 `drivers/`。驱动在采集线程运行, 不能阻塞; 接口改动后驱动要和主程序一起重新编译。设备对话框目前只有 Modbus TCP 的参数。
