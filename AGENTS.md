# AGENTS.md — Rime for Haiku 原生移植工程规范

> 文档版本：1.0.0 | 调研日期：2026-12-12 | 状态：工程约束已拟定，尚未进行目标机编译和 UAT
>
> 本文件是仓库级开发指令、架构决策、质量门禁和交付契约。人类开发者及代码代理均须遵守。MUST / 必须为强制要求，SHOULD / 应为默认要求，MAY / 可以为可选项。除项目负责人明确批准外，不得降低强制门限，不得将未验证能力标记为已完成。

## 0. 目标与优先级

将 Rime 中州韵移植为 Haiku OS 原生、系统级、离线可用的输入法。以最小平台适配代价完整保留 Rime 的输入能力，而非实现一个只能逐字拼音转换的演示程序。最终用户应能安装 HPKG、选中 Rime、直接输入中文，并通过原生界面管理方案、词库和部署；不需要命令行、编译器、网络或手工配置才能完成首次使用。

优先级：系统键盘可用性和数据完整性 > 正确性及上游功能一致性 > 原生交互及可维护性 > 性能 > 新功能。不得以减少输入能力、删除失败用例、绕过输入协议换取较低代码量。

**默认决策（项目负责人可修改）**：项目暂称 HaikuRime；目标为当前用户实际安装的 Haiku x86_64（在 G0 固定发行版及 hrev），首发支持一个稳定发行版及一个明确固定的较新 nightly（若稳定版与当前系统不同则均测）；C++17 为项目基线，CMake 为独立工程构建系统；HaikuPorts/HPKG 为正式分发方式。x86_gcc2/32 位及其他架构不宣称支持，待后续单独验证。项目新增代码暂建议 MIT 或 BSD-3-Clause，未经负责人确认不得正式选择或更改许可。采用原生 Input Kit、Interface Kit、Application Kit、Storage Kit、Locale Kit；不引入 Qt、GTK、WebView、X11 服务、D-Bus、IBus、Fcitx 或 Chromium。

## 1. 已核对的技术事实与依据

以下为公开资料调研结果，不能替代固定版本源码复核和实机试验。方括号编号对应文末 URL；所有性能数值均是本项目设定的验收目标，不是上游实测。

| 事实 / 决策依据 | 工程含义 |
|---|---|
| Haiku 提供 `BInputServerMethod`，继承 `BInputServerFilter`；公开工厂、激活、消息入队、菜单接口 [H1–H3] | 原生 method add-on 即可接入，原则上无需修改 OS |
| 内联组合使用 `B_INPUT_METHOD_EVENT` 及 STARTED、CHANGED、STOPPED、LOCATION_REQUEST 协议 [H1,H4] | 必须实现完整事务，不能仅发送模拟按键 |
| 当前 InputServer 源码有非 IME-aware 视图的 Bottomline 回退及 `be:inline_only` 分支；BTextView 以 UTF-8 字节处理部分文本偏移，并按字符产生位置响应 [H5,H6] | 回退路径及偏移转换必须按目标版本源码和应用实测，不把私有字段当稳定 ABI |
| `librime` 有版本化 C API、会话、候选、状态、配置、部署及同步接口 [R1–R4] | 不重写语言模型、排序、词典数据库、拼音算法，不依赖私有 C++ 类 |
| Rime 键值兼容 X11 keysym 语义 [R5] | 只需要键值定义/兼容头和转换，不需要 X Server |
| 现代方案（如雾凇）会使用 Lua [R6,R7] | 只移植核心库而不支持 Lua 不得称为完整移植 |
| BeCJK 可作为系统接入行为参考，但其组件有 GPL-2 / LGPL-2 条款 [H7] | 默认独立实现适配层，不直接复制不兼容授权代码 |
| HaikuPorts recipe 定义构建、安装、依赖与包元数据 [P1,P2] | 正式包由 recipe 生成，不能依赖写入只读 packagefs |

未确认事项：目标机实际 hrev、依赖包和 devel 包可用性、键盘焦点失效通知的覆盖范围、密码框是否存在可依赖的公开信号、add-on 热卸载行为、各应用的 IME 协议支持、Haiku 官方编码指南当前完整内容（网页访问受限）。G0 必须逐项补齐；不得据此猜测存在某个 API、软件包或已可运行的移植。

## 2. 完整功能范围与兼容性契约

“完整”指所固定的 librime 及所声明支持的插件、方案在 Haiku 上的功能等价，以及可日用的原生前端。不是承诺支持第三方所有插件、所有 Lua 脚本或复刻 Windows/macOS 前端的每个专属 UI 功能。每项兼容声明必须有明确版本、测试数据及结果。

| ID | 首发强制功能 |
|---|---|
| F01 | 系统输入法注册、选择、激活、停用、与其他 IME 共存，英文直通及中英文切换 |
| F02 | 全拼、简拼、混拼、整句、分词、智能组词、词频及用户学习；以方案配置决定具体功能 |
| F03 | 双拼（至少小鹤）、五笔（至少一个上游固定方案）、繁简转换及中英文标点、全半角 |
| F04 | 内联预编辑、光标/选择/分段、候选翻页、候选点击、选字键、退格、删除候选（按 API 能力）、撤销未提交输入及部分上屏 |
| F05 | 方案选单、方案切换、动态选项、候选标签和注释、Rime 自定义快捷键；不硬编码数字选词 |
| F06 | Rime YAML 方案、词典、自定义 patch、OpenCC、自定义 Lua 及 Lua processor/translator/filter 等实际使用组件 |
| F07 | 原生设置/菜单：选方案、切换状态、重新部署、打开用户目录、备份/恢复、手动同步、诊断及版本信息 |
| F08 | 不联网首次初始化、用户词典持久化、升级/降级策略、导入标准 Rime 用户配置、故障恢复 |
| F09 | 原生及非内联应用输入、窗口焦点和工作区切换、重复按键、国际键盘布局、Unicode 多字节及补充平面字符 |
| F10 | 安全退回普通键盘、无明文输入日志、安装/卸载/重启/升级均保持系统可用 |

**数据方案**：最小随包基线采用上游 prelude、essay、朙月拼音及简化配置、一个双拼及一个五笔方案（选定版本并核实各自许可）。日用智能拼音配置以完整雾凇拼音（含所需 Lua）为强制兼容对象；若许可审计通过则提供独立可选 HPKG，默认可安装并在界面切换，至少保证离线包分发。若选定许可或依赖使其不能随包分发，则必须提供合法离线导入、测试该组合并经负责人批准发行方式；不能只交付基础朙月。万象及语法模型属于扩展兼容目标，须核实 `librime-octagram` 等具体依赖、模型格式与许可；未通过不得宣称支持。其他 Rime schema 不预设语言限制，按其真实依赖测试后登记兼容矩阵。

不纳入首发：云联想、在线账户、输入内容遥测、跨设备自动联网同步、私有应用注入、重写 Rime、全量任意第三方插件兼容。手动文件同步仍属 F07/F08。禁止以这些非目标掩盖已承诺的原生基本功能。

## 3. 架构原则：最小适配，系统故障域分离

### 3.1 逻辑结构

```text
Haiku applications (BTextView / terminal / WebKit / Qt ports ...)
       ^ native input events / bottomline compatibility
       |
Haiku input_server
  + RimeMethod.so (thin BInputServerMethod add-on)
    - key/event normalization, native composition transaction
    - bounded transport, activation, failure bypass, menu
       |
       | local versioned IPC (request/response + generation)
       v
  HaikuRimeEngine (native BApplication/service, one per desktop session)
    - serialized Rime session owner, public C API adapter
    - deploy/backup/sync coordination, user DB exclusive ownership
    - candidate snapshots -> native non-activating candidate window
    - librime + Lua plugin + OpenCC + standard dependencies
       |                         |
  packaged read-only data     user settings/data/build/log directories

HaikuRime Preferences (native application; same engine control protocol)
```

不修改 kernel、app_server、input_server 或第三方应用作为首发前置条件。项目可提交独立上游 bugfix，但只有已复现、已定位、已评估可移植替代并经负责人批准才能引入 OS patch；正式制品默认适配原版 Haiku。

### 3.2 为什么采用薄 add-on + 单一引擎进程

直接在 add-on 中链接 librime 是代码最少的原型，然而其崩溃、阻塞、Lua 及词库 I/O 可能拖垮系统级输入。首发正式制品默认隔离引擎，复用一个原生进程承担引擎、候选窗口及部署调度，避免多守护进程和额外框架。不是安全沙箱：同用户（Haiku 的权限模型以实机为准）仍不能信任任意 Lua。进程隔离仅限制部分故障影响，不替代隐私和权限控制。

允许 G1 先做直接链接的 CLI 或临时 add-on spike 验证接口；它不等同于最终架构。若 IPC 在低端目标机达不到门限，先测量、优化或简化消息；改回进程内方案必须提供 ADR、故障注入和同等级系统安全证据，不能自行取消隔离。

### 3.3 组件边界

| 模块 | 唯一职责 | 禁止事项 |
|---|---|---|
| `platform/haiku/Method` | 工厂、InitCheck、Filter、MethodActivated、EnqueueMessage、菜单及生命周期 | 不直接解析 YAML、写用户 DB、加载 Lua |
| `platform/haiku/KeyMapper` | Haiku BMessage → Rime keycode/mask；消费/放行配对 | 不自行决定拼音算法、候选排序 |
| `platform/haiku/Composition` | 事务事件、UTF-8 偏移、确认、取消、位置、回退 | 不用剪贴板/全局注入替代正常协议 |
| `ipc` | 类型化、版本化、有界消息；序列、代际及错误处理 | 不传递指针或原生 C++ 对象地址；不开放 TCP |
| `engine/RimeAdapter` | `rime_get_api` 及资源封装、会话、状态快照、配置操作 | 不调用 Haiku GUI 或私有 librime 类 |
| `engine/Coordinator` | 独占写入、会话生命周期、部署状态、超时恢复 | 不允许部署和输入并发访问同一 DB |
| `ui/CandidateWindow` | 原生候选、标注、定位、点击与状态显示 | 不抢输入焦点、不自行排序或修改候选 |
| `ui/Preferences` | 管理方案、数据、部署、状态、诊断及本地化 | 不在 GUI looper 上执行部署；不直接写活动 DB |
| `storage` | 路径、原子配置、备份、迁移及受控清理 | 不写 packagefs、不扫描无关个人文件 |

核心模型数据（KeyEvent、CompositionSnapshot、CandidatePage、Commit、SessionToken 等）仅用值语义，不持有 BMessage/窗口指针；引擎适配层尽量可在 Linux 构建并运行同一测试。不得为了未来假想多平台而引入大型通用框架。

### 3.4 IPC、顺序、失败策略

优先公开的 Haiku `BMessenger`/`BMessage` 或有界本地 port；G1 对比传输耗时与故障行为后固定一个实现。不默认使用私有 API。请求含协议版本、engine generation、method activation generation、composition/session token、request sequence、操作码、有限载荷。响应必须绑定请求和代际，过期响应丢弃。候选点击/翻页须携带快照代际和候选标识，不使用已过期索引。

键盘事件路径必须保持顺序。允许使用短同步请求获得是否消费及提交结果，但必须同时限制发送、接收及总预算（首发单事件总上限 50ms）；不能在 Filter 内等待部署、网络、无限锁或引擎启动。所有等待都须有实际退出机制，不能只写一个未生效的超时参数。UI 更新异步，队列有界；可合并旧 UI 快照，不可悄悄丢弃已确认提交。

- 请求未被消费或引擎明确不可用：按原始 BMessage 放行，不改键值。
- 请求已成功消费：只走一条提交路径；保证按键及 commit 不重复、不跨目标。
- 请求超时且处理结果不确定：不得盲目重试/重放已提交文本；终止旧代际、丢弃晚到结果、取消未提交组合、隐藏候选，后续输入恢复直通；对当前未确定键按经测试的单次放行策略处理，并记录不含内容的故障。不可声称故障中的学习/未确认预编辑一定无损。
- 恢复后新建代际和会话，不自动重发旧输入；仅在引擎明确 ready 后恢复 Rime。
- 候选窗口点击产生的提交只可在当前有效事务中处理。若无法确认焦点/事务仍有效，必须取消而不是向新焦点写入。
- 守护进程崩溃或缺失时，普通键盘必须可用；启动有退避，不可无限重启循环。不可通过修改系统全局键盘或禁用其他输入法作为修复。

## 4. Haiku 原生接入规范

### 4.1 工厂、生命周期与事件所有权

使用目标 SDK 的公开 `InputServerMethod.h`、`InputServerFilter.h`、`AppDefs.h`、`Message.h`。导出 C linkage 的 `instantiate_input_method()`（符号可见性按原生 SDK/示例核实），构造 `BInputServerMethod` 子类。实现 `InitCheck()`、`Filter(BMessage*, BList*)`、`MethodActivated(bool)` 及析构；`SetName`、`SetIcon`、`SetMenu` 按实际签名使用。不能将输入法实现成全局 filter 或虚拟键盘设备来绕过系统 method 选择机制。

构造/InitCheck 不做重型词库部署；初始化失败须明确返回状态，保证其他键盘路径不受损。激活后才接受 Rime 输入；停用、卸载、停止、引擎退出时清理预编辑、菜单/窗口引用、回调及线程。确保退出不留下后台回调访问已卸载代码。通过目标版本源码核查 input_server 的消息所有权（Filter 返回值、outList、EnqueueMessage 成败）并单测，不将原始事件随意 delete 或在异步线程保留裸指针。

### 4.2 键盘规范

解析实际 BMessage 字段并检查类型、范围及缺失情形（例如 key、bytes、raw_char、modifiers、重复计数，以 SDK 与实测为准）。建立表驱动的 Haiku → Rime keysym/modifier 映射，明确区分物理键码、字符、控制字符、左右修饰键、按下/释放、重复事件、死键及数字键盘。使用上游公开键名转换或固定版本兼容定义；不要引入 X11 运行时。Rime 释放位及修饰键掩码以固定上游头文件为准。

必须测试 US、至少一种非 US（如 German/French）、AltGr、CapsLock、Shift、Ctrl、Alt、Command/Option 实际映射、F1–F12、Esc、Tab、Enter、Space、箭头、Home/End、PgUp/PgDn、Backspace/Delete。按住 Shift 单独切换、中英文模式及方案快捷键由配置决定；不能把 Ctrl+C/V/X/A、Alt+Tab、系统菜单、终端控制键无差别吞掉。记录消费的按下/释放配对以避免系统卡修饰键；未消费键保持原消息和顺序。鼠标/滚轮默认放行，除经验证的事务和候选交互。重入的合成消息不能再次进入 Rime 造成循环。

### 4.3 组合文本协议（规范状态机）

```text
Inactive -> Idle -> Composing -> Confirmed/Cancelled -> Idle
                ^      |  |
                |      |  +-- client STOPPED / deactivate / focus invalid -> Cancel
                |      +----- update / location / paging -> Composing
                +------------ engine ready; generation changed
Any -> Bypass/Recovering on failure -> Idle only after ready
```

每个事务须有唯一 token。STARTED 带 `be:reply_to` 的 `BMessenger`；CHANGED 带有效 UTF-8 `be:string`、按协议需要的 `be:selection`、配对的 clause 字段、`be:confirmed`；LOCATION_REQUEST 及其位置/高度回复按照当前 Haiku 实现处理；结束发送 STOPPED。禁止发送 CHANGED 到未启动事务、重复 STOPPED、在取消后提交；实际取消是否需要清空预编辑及具体消息顺序由原生文本控件行为试验固定。客户端 STOPPED 是重要失效信号。

偏移处理必须区分 UTF-8 字节、Unicode 标量、用户可见字符和 Rime 字段约定。对 `RimeComposition` 的 cursor/selection 不做未经确认的字节假设；通过上游测试及 UTF-8 多字节场景核实，转换到目标控件所需的字节边界。位置响应是点/高度数组，索引不等于字节偏移；必须校验数组长度、有限坐标、边界及过期 reply。支持空预编辑、候选无结果、部分上屏后继续组合、带中文/emoji 的预编辑、选中文本替换。使用 `get_commit` 的实际输出，而不是从候选显示文本推算提交。

**焦点与密码限制**：公开 method API 不保证提供可用于每个控件的焦点身份和密码属性，不能假设每应用天然有独立 Rime session。默认一个活动输入事务，接收 client STOPPED、停用及实测可用的焦点失效信号，取消而非跨窗口自动提交；只有能证明目标身份时才启用独立会话。必须在 G2 证明异步提交不会误写新焦点；否则禁用该不安全路径并实现同等安全的原生交互，未解决则阻断发行。密码/隐藏输入控件如有可靠公开信号即自动旁路并禁止学习；若无通用信号，提供显眼的即时 ASCII/停用路径、默认不记录内容、测试主要密码控件，并明确告知系统限制。不得声称对所有密码框自动检测；如果目标密码场景仍出现泄露、学习或跨窗口写入，阻断发行，直到修复或负责人正式调整支持范围。不得读取应用文本或 hook 私有接口来推断密码。

### 4.4 非内联客户端

优先使用 Haiku 原生 bottomline 路径。审查固定版本 `InputServer.cpp`、`BottomlineWindow.cpp`、`BTextView` 行为；当前 master 有 `be:inline_only` 和 `be:translated` 的实现分支，但它们不是本项目可直接假设的通用协议。只有在源码/实测证明需要且有兼容测试时才使用对应分支。正式 fallback 必须仅提交一次，支持整句、Unicode、取消及原始快捷键；不能用全局剪贴板粘贴、逐字注入或进程 hack 作为默认实现。若系统原生兼容路径本身转换为按键，则按其实现测试，不再重复模拟。每种应用路径需实测，不能以 BTextView 测试推断 Terminal 或 WebPositive 已通过。

### 4.5 原生 UI 与交互

候选窗使用 BWindow/BView 或合适的原生控件，`B_AVOID_FOCUS` 等窗口属性必须实测不夺取应用输入焦点。支持鼠标选词、键盘翻页、当前高亮、候选注释/标签、横向或纵向布局（至少一种完整实现，首发建议两种）、长句截断或换行、适配 Haiku 字体和系统配色。基于 caret 坐标在屏幕边界内放置；底部空间不足时上翻，多屏/工作区/缩放变化重排；无位置响应时使用明确的安全固定位置或系统 bottomline，不无限等待、不追随鼠标伪造光标。

使用 `BLayoutBuilder`、`BGroupLayout` 等原生布局（不硬编码像素或字体），`B_TRANSLATE`/Locale Kit 管理本地化，至少简体中文、英文界面。使用系统颜色、字体和字号，主题切换可用；原生应用图标遵循 Haiku Icon Guidelines，资源/应用 MIME signature 唯一。菜单状态与引擎状态一致。所有窗口变更在对应 looper 线程执行，跨线程用 BMessenger/消息；无双向锁等待。窗口销毁及回调生命周期必须可审计。

## 5. 引擎与依赖移植规则

### 5.1 先验证上游，不重写引擎

G0 固定 Haiku SDK/系统版本、编译器、librime release tag + commit、librime-lua commit、依赖版本、词库/方案 commit 和各自 SHA-256。优先使用已发布稳定版本，不追逐 master；通过该版本的真实头文件、构建选项、许可和 ABI 决定配置，不沿用网上未知版本的命令。`docs/dependencies.lock` 记录 source URL、revision、hash、license、package、build flags、补丁及验证结果。

在 Haiku 上收集（命令为起点，按目标系统实际工具修正）：

```sh
uname -a
getarch
cc --version
c++ --version
cmake --version
pkgman list-repos
for name in rime boost leveldb marisa opencc yaml lua glog gflags gtest xorgproto; do
    pkgman search "$name"
done
```

逐项核实已安装头文件、pkg-config/CMake config、共享库实际 SONAME、编译器 ABI 以及系统/secondary architecture 区别。`pkgman search` 的结果不等于包已经安装或可链接；G0 输出可重复的 package/version/architecture 列表。不要根据猜测直接批量执行 `pkgman install`。

依赖优先顺序：现有 HaikuPorts 正式包 → 已有 recipe 的最小更新 → 新 recipe（上游未提供） → 仅原型阶段受控本地构建。正式制品不得混装多个 ABI 版本、下载未锁定源码或把所有依赖偷偷静态塞进 add-on。

| 组件 | 处理方法 / 必须验证 |
|---|---|
| librime | 共享库优先；上游 CMake；C API console、完整上游测试、动态链接及部署；只添加必要 Haiku 平台适配 |
| Boost | 核实固定版本实际使用组件（特别是 regex 等）、头文件及 ABI；使用系统包，不重新实现 |
| LevelDB | POSIX 文件、锁、rename、mmap、同步、并发及重启恢复；不得更换用户词典格式 |
| marisa-trie | 编译、序列化、词典 mmap、对齐及文件兼容 |
| yaml-cpp | 方案 YAML、自定义 patch、编码及异常处理 |
| OpenCC | 库及字典数据路径、简繁/地区转换、方案自带转换表 |
| Lua + librime-lua | 固定可兼容 Lua 版本、插件 ABI 及初始化；完整加载雾凇配置，不用删 Lua 的变种冒充通过 |
| glog/gflags、GTest | 按固定版本实际构建要求启用；生产日志须遵守隐私；测试工具不得变成运行时多余依赖 |
| X11 keysym headers | 仅使用必要编译期键值定义；若上游需要则使用适当的 xorgproto 或合法等价头；不安装 X Server 作为运行依赖 |
| 额外插件/模型 | 按方案依赖显式启用、许可审计、单独兼容性测试；未启用的可选项不得宣称兼容 |

首先编译上游未修改版本并记录首个实际错误，禁止预先堆砌平台补丁。每个 patch 必须有独立目的、失败复现、上游 issue（如适用）和移除条件。优先修正 CMake 探测、`__HAIKU__` 平台适配、pthread/POSIX 差异、路径及编译器选项；不能通过跳过真实功能、返回假成功或放宽上游断言来通过测试。若目标版本不生成 Haiku 的 `rime.pc` 或导出路径错误，优先修复上游 CMake 平台条件；实际是否发生由构建证据确认。

示例构建形态（选项以固定版本 `cmake -LH` 为准，不保证直接在尚未装依赖的系统运行）：

```sh
cmake -S vendor/librime -B build/librime \
  -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=ON -DBUILD_TEST=ON
cmake --build build/librime --parallel 2
ctest --test-dir build/librime --output-on-failure
```

实际 G1 先执行一次未打补丁构建，再用最小 patch 重跑；并验证安装目录、RPATH/运行时依赖及 `rime_api_console`。插件优先采用上游支持的合并构建或正式插件机制，不创建自定义 ABI；选择以固定版本的 CMake 与许可兼容性为准。完整 G1 还必须用真实方案测试 Lua 组件。若上游测试依赖网络，准备锁定的本地数据和离线测试，不得将失败直接列为跳过。

### 5.2 Rime C API 使用契约

通过 `rime_get_api()` 获取版本化函数表；按照头文件规定初始化 traits 和结构体（`RIME_STRUCT` 或同等方式），检查 API 可用性（如 `RIME_API_AVAILABLE`，以固定版宏为准）。禁止把编译时存在的成员直接视为运行时必然可用。`setup`、`initialize`、维护、`finalize` 生命周期唯一所有者为引擎进程；所有调用由同一串行执行器发起；通知回调可能来自其他线程，只复制有限事件并投递，不重入 API、不直接操作 GUI。

| 任务 | C API 路径（最终以锁定版本头文件为准） |
|---|---|
| 生命周期 | setup / initialize / finalize；create_session / find_session / destroy_session |
| 输入 | process_key；必要时 clear_composition / commit_composition |
| 获取结果 | get_commit / free_commit；get_context / free_context；get_status / free_status |
| 候选 | select_candidate_on_current_page、select_candidate、change_page、delete_candidate_on_current_page 等实际可用接口；缺失时采用经上游配置验证的等价键事件 |
| 方案/选项 | get_schema_list / free_schema_list、select_schema、get_current_schema、set_option / get_option |
| 部署/同步 | start_maintenance / join_maintenance_thread、deploy / sync_user_data、必要时公开的 levers API |
| 配置与扩展 | 公开 config API、插件初始化；不依赖 `rime::Engine` 等内部实现 |

每个成功 get 必须对应 free；使用 RAII 封装 Rime 结构体和 session handle。把 candidate、preedit、commit、labels、comments、状态等复制为自有快照，再释放上游内存；禁止跨线程引用上游临时缓冲区。候选顺序、选择键、页码及注释以引擎为唯一权威，前端不得自行排序。对一次键处理读取所有应读取的 commit，并更新快照；不要仅根据 `process_key` 布尔值推断是否发生提交。输入、点击、部署、选项等调用序列与上游行为逐项做差分测试。

### 5.3 用户数据、配置与部署

通过 `find_directory()`、`BPath`、`BDirectory` 等定位原生路径，不硬编码 `$HOME` 或 `/boot/system`；下表是典型布局，G0 用 `finddir` 及包目录核验，实际 traits 指向解析后的路径。

```text
系统 packagefs（只读）
  add-ons/input_server/methods/Rime
  apps/HaikuRime Preferences
  lib/ ...                           # 包管理的共享库（依赖包）
  data/rime-data/ ...                # 上游 YAML、词典、OpenCC 等
用户目录（可写）
  ~/config/settings/HaikuRime/       # 原生前端配置、状态、Rime 用户目录
    rime/                            # *.custom.yaml、用户词典、build/（按 traits）
    backups/                         # 显式备份、恢复点
    diagnostics/                     # 默认不含输入内容
```

可用的 `RimeTraits` 包括 shared_data_dir、user_data_dir、distribution 信息、日志及预构建/暂存路径等（检查 API 版本后使用）。固定逻辑目录，保持 Rime 用户目录格式，不将 YAML 或用户词典复制进自定义数据库；`build/` 和其他产物采用上游默认或明确受支持的目录。所有运行时生成文件均写可写目录。正式安装包不得覆盖用户的 `.custom.yaml`、用户词典、学习数据。

首次运行检查引擎、词库、权限和可用空间，异步部署，显示进度/失败原因，期间普通键盘可用。已有可用预编译产物可作为优化，但必须证明与固定架构/版本兼容且具有再生成能力；不得只发预编译字典而缺原始数据及许可。部署、sync、备份、恢复均为显式维护状态：停止接收新的 Rime 组合、结束或取消旧会话、释放 DB、运行真实维护、验证完整结果、重新初始化；不能在引擎活动期间用另一个进程修改同一用户 DB。

备份须包含用户自定义、词典及恢复所需元数据（排除可重建缓存由设计决定），带版本/hash。配置更新用同文件系统临时文件 + 校验 + rename；测试磁盘满、权限异常、进程中断、旧数据损坏及 schema 不存在。不得声称 LevelDB 的全事务回滚由普通文件 rename 自动保证；需要关闭数据库后备份/恢复或使用上游支持的迁移能力。迁移失败保留旧目录，不自动清除用户词库。降级不兼容时，显式恢复版本对应备份，不强制打开新格式旧引擎。备份清理由用户可见策略控制。

### 5.4 隐私与安全

默认全离线，运行时不发 DNS/HTTP、不自动下载词库；本地 IPC 不暴露网络端口。安装和显式更新源码可以联网，日常输入、方案部署和学习不需要联网。日志只记录错误码、版本、计时、计数、状态；不记录原始键序列、预编辑、候选、提交、密码、剪贴板、用户词典内容。调试测试用合成数据，默认关闭详细引擎日志，并检查上游 glog/Lua 的实际行为。不得将真实用户词典提交仓库或上传。

第三方 Lua 是可执行代码，不视为无害词库；仅随包加载审计过的固定脚本，自定义 Lua 的信任提示和授权须清楚，不能宣称进程隔离是 Lua 沙箱。数据导入限制路径穿越、symlink 逃逸、文件数量、大小和递归，未知格式拒绝且保留原数据。IPC 验证所有字段、来源（在平台能力范围内）、消息类型、最大长度及协议版本；未知命令失败关闭管理权限而不影响普通键盘。Haiku 本地账户隔离能力需实测，不能宣称对同权限恶意进程提供安全边界。

## 6. Haiku 工程开发守则

### 6.1 规范来源和代码风格

遵循 Haiku 官方 Coding Guidelines、Interface Guidelines、Icon Guidelines 与当前固定 SDK 的原生源码风格 [H8–H11]；G0 下载/归档实际版本并记 SHA-256。当前调研中官方站点部分页面不可访问，因此下述是项目约束与已核对源码惯例，不冒称已逐条核实官方规范全文。若冲突，以固定官方版本和负责人裁决为准。

- C++17、RAII、明确所有权，使用 Haiku 类型（`status_t`、`int32`、`uint32`、`bigtime_t` 等）处理 OS API；使用固定宽度整数处理 IPC，不能传裸指针或含 padding 的 C++ struct。
- 类/函数 `InterCaps`，成员 `fName`，私有辅助方法 `_Name`，局部变量 `lowerCamelCase`；tab 缩进、Haiku 风格括号及函数定义换行；具体行宽、类声明格式采用固定官方指南与 `haiku-format` 配置。不要把第三方源码全量重格式化。
- `status_t` 传播真实错误，检查每个系统调用、Add/Find、分配、线程启动、IPC 发送、文件操作和 Rime API 返回值。边界不得泄漏异常；add-on 入口和回调必须有异常与失败处理。不得以 `assert` 代替输入校验，Release 构建也要安全。
- 优先 `BString`、`BMessage`、`BMessenger`、`BLooper`、`BLocker`、`BAutolock`、`BPath`、`BFile`、`BResources` 等公开 API；跨平台核心使用 STL。明确谁持有锁、何时释放及锁顺序；GUI looper 禁止等待引擎长任务；Filter 禁止无界等待。
- 使用原生 MIME signature、版本资源、应用图标、本地化 catalog；不得冒用系统或其他输入法名称/signature。UI 文本可翻译；不在代码中散落硬编码中文。文档默认中文，源代码标识符与 commit 信息建议英文。
- 不使用私有 OS 头文件、内部符号或复制系统服务实现来规避公开 API；如必须诊断私有行为，可在测试中只读观测并记录版本，不链接私有 ABI。所有正式新增依赖须 ADR，禁止为简单功能引入重量级库。
- 函数尽量单职责；避免重复包装和空壳抽象。新增代码用 `-Wall -Wextra` 等目标编译器支持的诊断，项目自有代码不得引入新警告；上游警告另表登记，不能全局屏蔽。避免 UB、整数溢出、UTF-8 越界和未初始化字段。

### 6.2 建议目录（可小幅调整，不得破坏责任边界）

```text
AGENTS.md
CMakeLists.txt
cmake/                       # Haiku 构建探测及安装逻辑
src/
  common/                    # 值类型、UTF-8、协议和有界队列
  engine/                    # RimeAdapter、Coordinator、service entry
  platform/haiku/            # Method、KeyMapper、Composition
  ui/                        # CandidateWindow、Preferences
  storage/                   # paths、backup、migration
resources/                   # icons、catalogs、rdef
ports/                       # HaikuPorts recipes、最小上游补丁
schemas/                     # 项目自身默认配置；外部方案按锁定来源构建
scripts/                     # bootstrap/build/test/package/rollback
vendor/                      # 可选，锁定上游来源；不提交私有词库
tests/                       # 测试
  unit/ differential/ integration/ fixtures/ fuzz/ uat/
docs/
  adr/ dependencies.lock compatibility.md build.md troubleshooting.md
  evidence/ release-checklist.md
```

`AGENTS.md` 不替代 README；README 面向最终用户和简明构建，详细运行记录在 docs/evidence。保持模块可单独测试。测试数据应小而真实可复现，使用合成或公开许可文本，不提交巨大构建目录。大模型/字典制品通过锁定来源及校验下载或离线包管理。

### 6.3 代码代理执行纪律

1. 每次启动先读取本文件、ADR、锁定依赖、最近一次实际测试证据；检查 `git status --short`，保护用户修改，禁止未经授权 reset/clean、删除数据或重置系统。
2. 每个任务先明确目标、最小修改范围、复现步骤和验证命令；先复现失败再改，优先检查上游实现。一次提交仅包含一个可验证意图；不得批量无关重构。
3. 能在 Haiku 上执行的集成测试必须在真实 Haiku VM/实机执行；Linux mock、交叉编译、静态检查不能替代实际执行。没有 Haiku 环境时可完成可移植层工作，但必须标为未在目标平台验证。
4. 未运行、失败、跳过、通过分别记录。不得捏造执行输出、修改测试阈值、删除失败样本、用 stub 返回成功、针对固定句子写补丁、以候选窗截图冒充功能完整。
5. 所有外部网络和系统修改最小化，安装、重启 input_server、故障注入仅在专用 VM/授权测试机实施；先保存回滚方法。不得在日用机无保护地替换正在加载的 add-on。
6. 每次提交附：命令、环境、版本、退出码、测试统计、失败原因、尚未验证项和对应 UAT ID。默认报告状态为“可跑 / 不可跑 / 执行中”，另列实际通过范围。测试日志与报告可回溯至 commit，不得以过期报告覆盖新改动。
7. 优先让目标机自身能构建、运行、调试：使用 Haiku Terminal/SSH、CMake/编译器及目标机可用 debugger；异地 CI 仅补充。没有 SSH 授权或目标机不可达时，不声称做过实机验证。

## 7. 构建、部署与 HPKG

### 7.1 开发构建

顶层项目使用 CMake，建立独立 target：`rime_method`（MODULE）、`rime_engine`、`rime_preferences`、平台无关单元/差分测试。原生 Haiku 链接库（如 `be` 等）以及 add-on 编译选项以目标 SDK 实际编译为准；用 `CMAKE_SYSTEM_NAME` 判断 Haiku，`GNUInstallDirs`/自定义 Haiku 安装变量及 `DESTDIR` 适配 staging。不得把 `-L/boot/home/...` 等开发机私有路径写入制品。

仓库应提供可重复执行的 `scripts/bootstrap-haiku.sh`、`build.sh`、`test.sh`、`package.sh`、`install-dev.sh`、`rollback-dev.sh`（具体名称可调整）；脚本检查依赖、退出码、版本和安装范围，默认不进行破坏性操作。以下为未来项目接口，不是当前已经存在的命令：

```sh
cmake -S . -B build/haiku -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build/haiku --parallel 2
ctest --test-dir build/haiku --output-on-failure
```

开发安装优先使用用户 non-packaged add-ons 的 `input_server/methods` 子目录和对应可写 bin/lib/data 目录，具体由 `finddir` 确认（包括 `B_USER_NONPACKAGED_ADDONS_DIRECTORY` 是否由该目标版本实际扫描）。正式安装用 HPKG。验证同名 add-on 的目录优先级、已加载镜像和依赖实际位置；不得仅覆盖文件就宣称已热加载。目标版本若需要重启 input_server 或注销/重启系统，应提供经实测的安全步骤及明确提示。

### 7.2 安全调试与恢复

先在快照 VM 安装纯 passthrough method 并验证正常键盘，再接引擎。保存 VM 快照、原始键盘方法和安装清单，预先验证 SSH 或控制台恢复可用。记录目标系统当前受支持的 input_server 启停方式；未经核实不硬编码 launch_roster 服务名或假设 `kill` 后必然自动重启。不得为测试关闭密码保护或直接开放 SSH 公网。

准备回滚步骤：切换原生键盘 → 停止/移除测试 add-on（或卸载 HPKG）→ 按目标版本安全重载/重启 → 验证普通键盘、鼠标、Terminal 输入 → 检查用户数据仍在。若 GUI 不可操作，走预先测试的 SSH/安全模式/VM 恢复路径。所有命令在 G2 形成明确的目标机操作手册；至少完整演练一次，不得只写理论说明。

### 7.3 正式软件包

依照 HaikuPorter Guidelines / BuildRecipes [P1,P2]，建立必要的 librime、插件、数据包和前端 recipe（复用已存在的 port）。原则上分为 engine library/devel、frontend、基础 schema data、可选现代方案包；若合并更符合实际维护成本可经 ADR 调整，但必须确保声明依赖及许可证边界清楚。选择 HaikuPorts 合适分类，使用真实包名、`PROVIDES`、`REQUIRES`、`BUILD_REQUIRES`、`BUILD_PREREQUIRES`、`ARCHITECTURES`、`COPYRIGHT`、`LICENSE`、来源及校验字段；版本与 SONAME 一致。正式安装通过 recipe 的 `INSTALL()` 和 `$addOnsDir`、`$dataDir`、`$appsDir` 等变量，将文件安装到 staging/包路径。不得写 packagefs 或靠 post-install 修改系统配置才能启动；尽量不使用安装后脚本。

HPKG 应能通过 HaikuDepot/标准包管理安装卸载；目标机 clean VM 不含开发工具也可运行，安装完成不需要管理员手动移动文件；依赖未安装时由包管理解析。另提供完整离线依赖包集合及校验清单，验证断网安装。使用 HaikuPorter 做 clean build 和 TEST（若 recipe 支持），将 `package` 工具实际支持的 inspect/list 命令和结果入证据。禁止把运行时需要的共享库错误留在 devel 包、遗漏 Lua 或词典数据。应用菜单和输入法菜单中可找到制品；安装不抢默认键盘设置，卸载不删用户配置，清除数据需用户明确执行。

## 8. 开发阶段与强制退出门禁

各阶段可以并行开展独立任务，但未通过前置门禁不得宣称后一阶段验收通过。下面是工程依赖顺序，不是时间承诺。

| Gate | 工作 | 退出门禁 / 交付证据 |
|---|---|---|
| G0 调研锁定 | 源码、SDK、依赖、版本、许可、目标机、性能基线 | 锁定清单、源码协议笔记、兼容矩阵初版、VM/实机恢复能力；所有未知 API/包明确验证计划 |
| G1 核心 | 上游原生编译、最小补丁、Lua、CLI、IPC spike | Haiku 上游测试通过（或有审批的严格上游环境限制清单）；朙月及完整雾凇 CLI 可跑；Linux/Haiku 差分通过；IPC 延迟/故障可测 |
| G2 系统协议 | passthrough method、事务、焦点、fallback、引擎隔离 | 原生与非 inline 测试客户端正确；键盘不中断；崩溃/超时/停用/焦点交叉试验通过；回滚实测；密码能力限制结论 |
| G3 日用功能 | 候选窗、原生菜单、设置、schema、部署、用户数据 | F01–F10 均有测试；真实应用矩阵通过；完整雾凇及双拼、五笔、OpenCC、Lua 等工作 |
| G4 产品化 | HPKG、许可、升级、离线安装、稳定性及性能 | clean VM 安装/卸载/升级/备份恢复；UAT 全门禁；无未关闭的发行阻断；制品及证据齐备 |
| G5 发布 | 独立复跑、负责人 UAT、签署与冻结 | release commit/tag、HPKG hash、依赖锁定、已知限制及回滚说明；真实用户 UAT 签署，不允许代码代理代签 |

最小路径：先 CLI 原生验证依赖与算法一致性，再纯键盘 method 验证系统接口，再接 IPC、候选窗及完整数据方案，最后产品化。不得先花费大量时间做 UI 皮肤、配置编辑器或重写词库再验证基础输入。首次失败优先定位最低层，不用复杂补丁掩盖上游兼容性错误。

## 9. 测试原则及自动化结构

### 9.1 测试分层

| 层级 | 内容 | 执行要求 |
|---|---|---|
| T0 上游 | 固定 librime/插件及关键依赖上游测试 | 原生 Haiku 实际执行；保留测试名、总数、失败、跳过原因 |
| T1 单元 | 键值、modifier、UTF-8、状态机、候选快照、路径、IPC、错误映射 | 每次提交；Linux 与 Haiku 共用可移植测试；新增关键分支必须覆盖 |
| T2 差分 | 同版本 Linux 参考引擎 vs Haiku 原生引擎；同配置和初始数据 | 每次引擎/依赖/方案变更；逐事件比较结果，不以最终一句相同替代 |
| T3 集成 | 真实 input_server、原生 BTextView 及非内联 harness、候选窗、部署、设置 | Haiku VM 实跑；不以 mock 当成真实 OS |
| T4 应用兼容 | 独立发布的原生及移植应用 | 记录具体版本、输入区域、实际文字、截图/视频、预期与结果 |
| T5 故障与压力 | 引擎崩溃、IPC、焦点、磁盘、输入服务器重启、长时间输入 | 专用 VM + 目标实机关键场景；可重复、受控注入 |
| T6 制品 | clean 安装、离线、升级、卸载、回滚及合规 | 必须以实际拟发布的 HPKG 而非开发目录运行 |

创建原生测试客户端：两个独立 BWindow、BTextView/BTextControl、一个故意不支持输入法事件的输入控件、一个隐藏输入控件、可记录合成测试事件的 BView。用于验证事件数量/顺序、实际文本、焦点和候选窗位置，不修改系统应用来增加可测试性。用系统允许的 UI 自动化或物理键盘验证真实事件路径；测试工具可注入合成键，但生产输入法不得依赖测试注入接口。

### 9.2 差分标准与语料

参考机使用同一 release/commit、插件版本、字典源码、方案 patch、编译设置和确定性用户词典快照。冻结配置/时间相关变量、locale、同步目录；每个 case 从明确的初始状态启动，学习测试有单独连续序列。使用同一 `RimeApi` 测试驱动（例如独立 CLI），在 Linux 和 Haiku 分别跑真实引擎。

逐事件比较：处理结果、commit UTF-8 字节、preedit、cursor/selection、candidate text/order/comments/labels、页码、高亮、schema、options、用户学习后排序。剔除仅明确列出的非语义字段（如绝对路径、时间戳、进程 ID）；不能自动归一化候选顺序、标点、空格或 Unicode 差异。如果上游自身存在非确定性，先复跑证明并锁定可控输入或制定经审批的精确允许差异规则；不能仅因差异而放宽门限。

至少 500 条固定场景、10,000 个实际键事件，其中 100 条为 ≥10 个汉字的整句；覆盖普通全拼、缩写、混拼、歧义、长句、拼写错误（仅承诺方案自身支持的纠错）、中英文、数字日期、符号、专名、繁简、双拼、五笔、候选选择/翻页、重复学习及删除候选、Lua 动态翻译/过滤等。应包含实际公开许可或人工构造自然中文，不只用随机字符。每类至少 20 条（允许重叠），整句输入与学习测试须有已知预期；冻结独立 held-out 集 ≥20%，禁止对测试语料硬编码。

另使用固定 seed 的生成测试 ≥100,000 事件，覆盖随机合法键、损坏字段、过期响应、重复消息、长 UTF-8、截断字节、边界候选、错误 IPC；记录 seed 与最小复现。Fuzz/随机测试检验稳定性和状态不变量，不能替代自然中文语料。若目标平台无 ASan/UBSan，则在 Linux 对可移植代码运行，在 Haiku 用可用调试器、资源计数及故障注入补齐，不伪造 sanitizer 支持。

### 9.3 原生兼容矩阵（最低要求）

以实际可安装版本为准，应用不可用则标阻塞并选择经负责人批准的同类替代，不可自行省略整个类别。

| 客户端 | 强制场景 |
|---|---|
| StyledEdit | 整句、选区替换、换行、撤销、长文本、复制粘贴、中文标点 |
| Tracker | 文件夹/文件重命名、中文搜索/文本字段、取消及特殊字符 |
| Terminal | shell 命令行中文、UTF-8 文件名、交互 TUI、Ctrl+C/D/Z、箭头/历史、不把预编辑送入 PTY |
| WebPositive | 普通 input、textarea、contenteditable、网页搜索、密码字段、焦点切换 |
| Mail 或其他原生应用 | 多行正文和单行控件、跨窗口切换 |
| 一个实际安装的 Qt 等移植应用 | 非原生控件的组合/回退、选词及取消；记录 toolkit 版本 |
| 原生专用测试客户端 | inline/no-inline、隐藏字段、两个窗口、失焦和消息序列、极端 UTF-8 |

每个普通文本客户端至少 20 个场景，覆盖 10 项通用动作（激活、停用、英文、中文整句、候选选择、翻页、取消、快捷键、焦点切换、候选定位或回退）及该应用特有场景；每个 case 都检查最终文本、额外字符、焦点、未提交残留。密码场景只用合成测试串，必须按第 4.3 节安全约束验证。

## 10. 最终制品 UAT：量化发行门限

以下为首发工程验收值，不是实测结果或官方指标。所有“必须”项为硬门禁。测试负责人必须在 G0 固定参考硬件（建议至少一台低端 x86_64 实机，物理 RAM 2–4 GiB 可作为压力目标；如无该硬件则记录可得实机并用 2 GiB VM 补充，未经批准不得用高性能机器替代低端门限），Haiku 版本、CPU、磁盘、字体、分辨率、方案、输入节奏、测试工具及样本。VM 和实机结果分开。性能门限若不适合目标机，仅允许基于实测和用户批准修订，不得测试失败后自行移动门槛。

| ID | 门禁 | 合格条件（均为强制，除明确标注） |
|---|---|---|
| U01 构建 | 原生可重复构建 | 两次 clean build 均成功；全部自有测试通过；上游相关失败 0；任何 skip 需事先审批并列出替代证据；编译及链接日志、依赖锁定齐备 |
| U02 引擎等价 | T2 差分 | ≥500 场景、≥10,000 键事件，已定义语义字段一致率 100%；未批准差异 0；commit 逐字节一致率 100% |
| U03 日用功能 | F01–F10 | 全部强制功能通过；完整雾凇（含 Lua）、朙月、小鹤及五笔、OpenCC 均有真实执行证据；不能以单字拼音代替整句 |
| U04 系统协议 | T3 事件与文字 | ≥1,000 组合事务；已确认文本丢失/重复/跨窗口写入 0；取消残留 0；非法序列 0；UTF-8 无损 100% |
| U05 应用兼容 | T4 | 第 9.3 节各类别及场景 100% 通过；英文直通、系统快捷键无回归；实际应用可输入完整句子 |
| U06 键盘正确性 | 放行/消费 | ≥10,000 passthrough/快捷键/修饰键事件，非消费键丢失、重排、重复 0；修饰键卡住 0；压力含 US/非 US 和重复按键 |
| U07 焦点与候选 | 多窗口/工作区 | ≥500 次焦点切换、≥100 次候选点击及 ≥100 次翻页；跨窗口提交、焦点抢夺、过期候选误选 0；候选窗在可定位客户端可见区域内，无遮挡或有经测可接受回退 |
| U08 延迟 | 暖态响应，参考低端实机 | 常规组合键 Filter 端到端（含 IPC）p95 ≤10ms、p99 ≤25ms；正常情况下单键不得 >50ms；故障路径 Filter 总等待 ≤50ms（另记录调度超限）；键入至候选实际显示 p95 ≤50ms、p99 ≤100ms；参考引擎差分显示额外平台成本 |
| U09 内存/CPU | 核心和基础方案 | 活跃但空闲时 60s 平均 CPU ≤单核 1%；基础方案部署后热态进程新增私有常驻内存/可得等价指标合计 ≤80 MiB；雾凇 ≤180 MiB；共享页与 mmap 单列，不得通过不计进程隐瞒；8h 后相对暖态增长 ≤10 MiB（排除有证据的合法用户词典增长另报） |
| U10 启动与部署 | 离线初次及重复启用 | 已部署基础方案从激活到可输入 ≤2s，首次部署 ≤120s；完整雾凇首次部署 ≤600s（参考机、本地数据、冷缓存）；始终可英文直通，有进度/错误提示；无网络访问；重复部署 10 次无损 |
| U11 稳定性 | 耐久与 fuzz | 8h 实际 Haiku 连续/间歇压力 + ≥100,000 生成事件；崩溃、死锁、input_server 异常退出、已确认文本错误、检测到的越界/UAF/UB 0；两类结果均须通过 |
| U12 故障隔离 | 受控 kill/超时/坏响应 | ≥50 次引擎 kill/超时/IPC 异常（每类 ≥10），系统键盘仍可用，故障后普通键盘在 1s 内恢复响应；不得重启 OS 才能恢复输入；引擎恢复后 ≤5s 可重新使用已部署方案（磁盘/依赖正常）；旧事务跨焦点提交 0 |
| U13 数据持久化 | 学习/备份/升级 | ≥100 条学习测试跨重启正确、正常升级用户词典/自定义数据丢失 0；≥20 次部署中断/磁盘满/权限故障（每类 ≥5）；恢复后可读取上一可用版本或清楚保留恢复路径；无静默数据重置 |
| U14 安全与隐私 | 离线/日志/密码/IPC | 断网可用，默认出站连接 0（监测引擎/前端，区分 OS 自身网络）；测试输入明文日志 0；恶意/损坏消息不崩溃；受支持的密码控件无学习/泄露，系统缺乏自动检测时执行明确 ASCII 安全路径并披露限制；跨焦点泄露 0 |
| U15 安装与更新 | 实际 HPKG | 每个承诺版本 clean VM 各 ≥3 次 install→use→uninstall；一次离线依赖全集安装；至少 3 次 N-1→N 更新/回滚（首发用真实预发布 N-1 包构造）；不要求编译器；用户文件保留；普通键盘不受损 |
| U16 原生体验 | 最低屏幕与本地化 | 800×600、1024×768、常见高分辨率均无关键控件裁切；候选支持屏幕四边定位；英文/简中 UI 正常、CJK 字体正常；无硬编码字体绝对路径；设置全部核心操作可用；截图及人工验证 |
| U17 许可证与制品 | 合规可追溯 | 100% 外部组件/词库/模型有锁定来源、许可、hash；需提供的对应源码/声明齐备；无未知授权制品；完整 HPKG 清单、SHA-256、依赖及回滚说明 |
| U18 真实使用 | 负责人验收 | 至少 60 分钟实际输入（≥3 类应用、≥1,000 汉字），测试长句、错误修正、词频、切换、设置和重启；P0/P1 问题 0，P2 经明确审批；由人签署，不得代理模拟签字 |

### 10.1 性能测量口径

- U08 记录单调时钟：Filter 入口/返回、引擎接收/结束、响应接收、候选绘制完成（以可观测的原生绘制/同步点为代理，注明与物理屏幕显示的区别）。分别报告冷态和暖态，不把后台部署混入正常键入；正常测试包含长句、候选翻页、10Hz 连续输入、短时 30Hz 自动重复及混合操作。每轮 ≥10,000 键，≥3 轮，每轮均满足 p95/p99；同时报告最大值及样本数。超时测试另报实际耗时，不能只报告配置值。
- U09 使用 Haiku 可用的 team/area 等指标和目标机工具，先验证其定义。记录 input_server 增量、engine、UI 所有新增进程；如果工具不提供可靠私有常驻内存，选可验证替代指标并先取得负责人批准，同时列总驻留/映射大小，不自行把虚拟地址空间当 RSS。CPU 按实际 CPU 时间除墙钟时间（单核尺度），不是多核平均掩盖占用。
- U10 标记冷缓存/暖缓存、方案及磁盘；ready 以真实成功输入并显示候选为准，而非进程已创建。部署完成以真实可输入及词库验证为准。断电/kill 测试不声称每一个尚未刷盘的学习记录都必然持久，但已确认备份数据不得丢失，必须记录恢复点。
- U11 不以高速循环在几秒内生成事件冒充 8h 耐久。必须包含真实时间的空闲、切换、输入、维护和重启；测试脚本及时间戳可审计。
- 合格率分母是计划测试总数，失败/未运行/无证据均不是通过；仅允许已审批的非适用项从分母剔除，必须说明理由，不能用 skip 拉高通过率。

### 10.2 缺陷等级、否决条件

P0：系统键盘/鼠标不可用、系统崩溃、死锁、用户数据丢失、跨窗口写入或隐私泄露。P1：任一强制功能缺失、输入错误、关键应用不兼容、包不可安装、正常操作超时/门限失败。P2：非阻断的 UI 小缺陷或明确非目标功能缺陷；须有记录、影响范围与负责人批准。P3：建议性优化。

**发行一票否决**：任何 U01–U17 硬门禁未通过、U18 未签署、P0/P1 未解决、未审计许可、未测安装/回滚、无实际目标机证据、测试作假、数据或输入隐私风险。不得用总分、平均通过率或“基本可用”覆盖硬门禁。允许发布明确标注的实验构建，但不得冠以生产可用、完整移植或正式版。

## 11. 测试证据、制品及发布记录

每次有效验证在 `docs/evidence/<gate>/<run-id>/` 留存 `environment.txt`、`commands.txt`、`results.json`、原始日志、必要截图、失败复现、hash 及 commit；不能保存真实敏感输入。`results.json` 至少包含：

```json
{
  "gate": "G2",
  "commit": "<actual git SHA>",
  "haiku_revision": "<actual revision>",
  "target": "<actual architecture and hardware>",
  "engine_revision": "<actual locked commit>",
  "test_id": "U04",
  "status": "not_run",
  "expected": "1000 transactions; zero incorrect commits",
  "observed": null,
  "exit_code": null,
  "artifact_sha256": null,
  "evidence": [],
  "limitations": ["example only; no target run"]
}
```

每个结果只可为 `pass`、`fail`、`not_run`、`not_applicable_approved`。若正在执行可在工作日志标记 running，最终记录必须归入上述结果；模板不是通过证据。对非适用项附负责人批准。证据记录测试样本、预期、观察、命令、exit code、版本、实际运行时间，截图必须对应真实 commit/制品。

最终发行目录包含：

```text
release/<version>/
  *.hpkg                         # frontend、所需引擎/插件/数据包，依实际 recipe
  SHA256SUMS
  dependencies.lock
  SBOM.spdx.json (或 CycloneDX 等价格式)
  LICENSES/ + 对应源码/补丁或合规获取方式
  source archive / git tag reference
  install-and-rollback.md        # 原生安装、离线安装、恢复键盘
  user-guide.md                  # 输入、设置、词库、自定义、部署、隐私限制
  compatibility.md              # Haiku、应用、方案、插件真实版本
  UAT-report.md + machine-readable results
  release-notes.md
```

发布前按最终 HPKG hash 独立复跑关键 UAT，禁止测试 A 包而发布 B 包。SHA-256 需在干净机器验证，签名若使用须记录流程和验证公钥来源，不编造签名。构建可重复性优先要求锁定输入、相同功能及包文件清单；若声称 byte-for-byte reproducible，必须证明两次包 hash 相同并控制时间戳等因素，不能仅凭 clean build 推定。

## 12. 首次执行清单（交给代码代理的起始任务）

- [ ] 检查仓库状态；创建文档和证据目录；不修改系统。
- [ ] 确定目标 Haiku 版本、架构、编译器和实际可用软件包；记录 `finddir`、SDK 头文件及原生输入法样例。
- [ ] 固定 Haiku/librime/lua/方案及依赖源码版本，核对 LICENSE，编制 lock；归档官方 Haiku 开发规范。
- [ ] 阅读目标版本 InputServer、BottomlineWindow、BTextView、InputServerMethod/Filter，形成事件顺序、所有权、焦点和密码属性能力矩阵；阅读 BeCJK 及一个可用现代 Rime 前端作为行为参考，不复制不兼容代码。
- [ ] 编译原版 librime → 记录实际错误 → 最小 patch → 上游测试 → CLI 真实朙月及雾凇 → 差分。
- [ ] 建立纯 passthrough method；在 VM 完成安装、激活、停用、卸载及 SSH/控制台恢复；只有安全恢复得到证据才加载真实引擎。
- [ ] 对 IPC、事务失效、底部回退和候选点击做最小原型及故障注入；用数据决定具体实现。
- [ ] 按 G2–G5 推进，不得跳过验收。首次报告必须包含已实跑的命令、错误、最小下一步和未验证项。

## 13. 调研资料与追溯索引

本节链接为可供开发者复查的公开入口。部分链接是滚动 master，正式开发必须记录对应 commit 或发行版；本文件不假称已经锁定用户机器的版本。H8 官方站点部分内容访问受限，H7 的 src 树本轮未能展开，P3 具体依赖 recipe/HaikuDepot 状态需在 G0 实测。其余已阅读或检索到相关公开接口/源码；下列标注“待核”者是后续必要参考，不是已审查结论。

### Haiku

- [H1] Haiku Book, BInputServerMethod：<https://api.haiku.nz/system-overview/input/input-server-method.html> — 创建、安装、事务及位置回复。
- [H2] Haiku public header, InputServerMethod.h：<https://github.com/haiku/haiku/blob/master/headers/os/add-ons/input_server/InputServerMethod.h> — MethodActivated、EnqueueMessage、菜单接口。
- [H3] Haiku public header, InputServerFilter.h：<https://github.com/haiku/haiku/blob/master/headers/os/add-ons/input_server/InputServerFilter.h> — Filter、InitCheck。
- [H4] Haiku Book, Input message constants：<https://api.haiku.nz/kits/input/message-constants.html>。
- [H5] Haiku InputServer.cpp：<https://github.com/haiku/haiku/blob/master/src/servers/input/InputServer.cpp> — 原生/非 inline 路由及 BottomlineWindow 使用；配套 BottomlineWindow.cpp 待固定版本核查。
- [H6] Haiku BTextView 实现：<https://github.com/haiku/haiku/blob/master/src/kits/interface/TextView.cpp> — 确认、UTF-8、位置回复、取消。
- [H7] BeCJK：<https://github.com/HaikuArchives/BeCJK> — 原生实现、构建入口及分组件许可；src 树本轮未能展开，G0 本地 clone 审查。
- [H8] 官方 Coding Guidelines：<https://www.haiku-os.org/development/coding-guidelines/> — 本轮直接访问受限；必须补取固定版本。配套讨论：<https://discuss.haiku-os.org/t/haiku-coding-guidelines-and-haiku-format/14047>。
- [H9] Haiku Book：<https://api.haiku.nz/>；BWindow：<https://api.haiku.nz/kits/interface/window.html>；官方 Interface/Icon Guidelines 从 <https://www.haiku-os.org/docs/> 或官网开发资料索引获取（具体版本待核）。
- [H10] Haiku 源码：<https://github.com/haiku/haiku>；官方贡献渠道以仓库说明及项目政策为准（不要向只读 GitHub 镜像发送 Haiku OS PR）。
- [H11] Haiku 社区目录讨论（非规范，供核对）：<https://discuss.haiku-os.org/t/solved-haiku-equivalents-for-xdg-base-directories/18600>。

### Rime

- [R1] librime README/依赖及许可证：<https://github.com/rime/librime>。
- [R2] release：<https://github.com/rime/librime/releases>；构建配置：<https://github.com/rime/librime/blob/master/CMakeLists.txt>（固定版本选项待核）。
- [R3] 公共 C API：<https://github.com/rime/librime/blob/master/src/rime_api.h>。
- [R4] 上游 API console：<https://github.com/rime/librime/blob/master/tools/rime_api_console.cc>。
- [R5] 键值语义：<https://github.com/rime/librime/blob/master/src/rime/key_table.h>。
- [R6] librime-lua：<https://github.com/hchunhui/librime-lua>。
- [R7] 雾凇拼音：<https://github.com/iDvel/rime-ice> — 方案、Lua、词典及分发许可需锁定逐项审计。
- [R8] 基础数据：<https://github.com/rime/rime-prelude>、<https://github.com/rime/rime-essay>、<https://github.com/rime/rime-luna-pinyin>。
- [R9] 现代前端参考（待 G0 逐文件审查）：<https://github.com/rime/squirrel>、<https://github.com/fcitx/fcitx5-rime>；参考行为而非直接移植 OS 特有框架。
- [R10] 万象拼音（扩展目标，插件/模型/许可待核）：<https://github.com/amzxyz/rime_wanxiang>。

### HaikuPorts

- [P1] HaikuPorter Guidelines：<https://github.com/haikuports/haikuports/wiki/HaikuPorter-Guidelines>。
- [P2] BuildRecipes：<https://github.com/haikuports/haikuports/wiki/HaikuPorter-BuildRecipes>。
- [P3] HaikuPorts/HaikuPorter：<https://github.com/haikuports/haikuports>、<https://github.com/haikuports/haikuporter> — 各依赖的真实 recipe、版本和包名 G0 确认。

---

**最终约束：** 本项目的成功不是“librime 可以编译”或“能显示几个中文候选”，而是使用未修改的原版 Haiku、正式 HPKG 和已锁定的上游引擎/插件/方案，在实际应用中安全、稳定、完整地完成输入，并通过全部发行门禁。所有未验证结论必须保持未验证状态。
