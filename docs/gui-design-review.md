# GUI 与交互设计复核（依据 AGENTS.md）

状态：复核记录，不是验收证据。日期：2026-12-13。

## 1. 三个层次必须先分开

`AGENTS.md` 没有把“预编辑”“bottomline”“候选列表”混为一谈：

| 层 | 归属 | 显示内容 | 生命周期 |
|---|---|---|---|
| 内联预编辑 | 客户端 `BTextView` 等 IME-aware view | `nihao` 组合串、selection、clause | STARTED 开始，CHANGED 更新，STOPPED 结束 |
| BottomlineWindow | input_server（系统） | 同一份预编辑串，白底独立窗 | 非 IME-aware view 的 STARTED 创建，STOPPED 异步销毁 |
| 候选窗 | `ui/CandidateWindow`（engine 进程） | 候选词、标签、注释、高亮 | 有候选快照时显示，提交/取消/失焦后隐藏 |

关键结论：

- 候选窗不是预编辑窗；它不应负责显示 `nihao`。
- Bottomline 是系统兜底，不是我们的候选列表。
- 白框残留首先应判断是 BottomlineWindow 异步退出，还是 CandidateWindow 异步 Hide；两者修复方式不同。
- 候选窗是否显示只取决于“当前事务是否有候选”，与 inline/bottomline 模式无关。

## 2. AGENTS.md 对 GUI 的强制要求

### 2.1 进程与职责（§3.1、§3.3）

- 薄 add-on：键盘归一化、组合事务、IPC、菜单和生命周期；不解析 YAML、不写用户 DB、不加载 Lua。
- 单一 engine 进程：串行 Rime 会话、部署、候选快照、原生非抢焦点候选窗。
- `ui/CandidateWindow`：原生候选、标注、定位、点击、状态显示；不抢焦点、不自行排序。
- `ui/Preferences`：方案、数据、部署、状态、诊断、本地化；不在 GUI looper 上部署、不直接写活动 DB。

`ToolbarWindow` 不在 AGENTS.md 的组件表中。若保留常驻 toolbar，应作为独立设计决策（ADR），不能默认算作“候选窗”或“设置页”。

### 2.2 组合协议（§4.3）

- 每个事务唯一 token。
- STARTED 必须带 `be:reply_to`。
- CHANGED 必须带有效 UTF-8、selection、clause、confirmed。
- LOCATION_REQUEST 的位置/高度数组要校验长度、有限坐标、边界和过期 reply。
- 结束发送 STOPPED；客户端 STOPPED 是失效信号，必须取消而不是跨焦点提交。
- 禁止：未 STARTED 发 CHANGED、重复 STOPPED、取消后提交、从候选显示文本反推 commit。

### 2.3 非内联客户端（§4.4）

- 优先 Haiku 原生 bottomline 路径。
- `be:inline_only`/`be:translated` 只能在做完源码审查和兼容测试后使用。
- fallback 必须只提交一次，支持整句、Unicode、取消和原始快捷键。
- 禁止用全局剪贴板、逐字注入、进程 hack 作为默认 fallback。

### 2.4 候选窗（§4.5）

强制项：

- `B_AVOID_FOCUS` 等属性实测不抢焦点。
- 鼠标选词、键盘翻页、当前高亮、标签/注释。
- 横向或纵向至少一种完整实现，首发建议两种。
- 长句截断或换行。
- caret 坐标定位；底部空间不足上翻；多屏/工作区/缩放变化重排。
- 无位置响应时使用明确安全固定位置或系统 bottomline；不能追鼠标伪造光标。
- 原生布局（`BLayoutBuilder`/`BGroupLayout`），系统字体/颜色，主题切换可用。
- `B_TRANSLATE`/Locale Kit，至少简中/英文。
- 所有窗口变更在对应 looper；跨线程用 BMessenger；无双向锁等待；生命周期可审计。
- 菜单状态与引擎状态一致。

### 2.5 焦点、密码、跨窗口（§4.3）

- 默认一个活动事务，不假设每应用独立 session。
- 接收 client STOPPED、停用、实测可用的焦点失效信号；取消而非跨窗口自动提交。
- 候选点击必须绑定当前事务/快照代际；过期索引丢弃。
- 密码控件无通用公开信号时，必须提供显眼 ASCII/停用路径并披露限制，不能声称自动检测。

## 3. 当前实现与设计的差距

| 项目 | AGENTS 要求 | 当前状态 | 结论 |
|---|---|---|---|
| 预编辑与候选分层 | 明确分层 | 代码上已分；文档/日志仍易混淆 | 补文档和测试 |
| 候选窗显示 | 有候选即显示 | 依赖 snapshot；Show 异步 | 需 Sync/状态确认 |
| 候选窗隐藏 | 提交/取消/失焦消失 | kCancel + 空 snapshot + Sync | 需真实应用验证 |
| Bottomline | 系统兜底 | 使用系统默认路径 | 必须单列测试，避免误判 |
| 候选点击 | 必需 | 未实现 | 阻塞 F04/U07 |
| 翻页/高亮/注释 | 必需 | 仅快照显示，无鼠标交互 | 阻塞 F04/F05 |
| 横/纵布局 | 至少一种完整 | 仅纵向，固定像素逻辑 | 不完整 |
| 本地化 | 简中/英文 | 硬编码中文/英文混用 | 不完整 |
| caret 定位/翻屏 | 必需 | 有 anchor 和上翻逻辑 | 需多屏/边界测试 |
| 输入法菜单 | F05/F07 | SetMenu 关闭 | 阻塞 F05/F07 |
| Preferences | F07 | 未实现 | 阻塞 |
| 常驻 toolbar | 未在 AGENTS 定义 | 已新增 floating toolbar | 需 ADR，防止偏离 |
| 图标 | 原生 Icon Guidelines/唯一 signature | 官方 logo 栅格化 | 需登记来源/许可 |
| engine Deskbar | 不应作为普通应用出现 | `B_BACKGROUND_APP` | 已处理 |
| 测试 | T3/U07/U16 | 仅组件测试 | 不足 |

## 4. 建议的修复顺序（不先做皮肤）

1. 固化“三层”模型：CandidateWindow 只显示候选；预编辑永远由 client/bottomline 负责。日志中分别标记 `inline/bottomline` 与 `candidate show/hide`。
2. 候选窗生命周期：`Show()`/`Hide()` 后 `Sync()`；提交/取消发送 STOPPED + kCancel；空 snapshot 只隐藏候选，不影响预编辑。
3. Bottomline 单独验证：非 IME-aware harness 中确认 STARTED 创建、STOPPED 退出；确认白框归属。
4. 候选窗交互：点击、翻页、标签/注释、横/纵布局、屏幕四边定位。
5. 菜单/Preferences：先做安全的原生菜单，再做设置页；toolbar 由 ADR 决定去留。
6. 自动化测试：真实 input_server + 两个 BWindow + aware/non-aware 控件；截图保存用 `screenshot -s -f png`，像素分析判断候选窗显示/隐藏；崩溃/白屏记录 run-id、栈、截图后再恢复。

## 5. 明确不在本文件解决的事

- 不把 `be:inline_only` 全局打开；需要先有两个客户端的实测证据。
- 不把 Bottomline 当成候选窗来修。
- 不把常驻 toolbar 当成候选窗生命周期的一部分。
- 不在没有真实 input_server 证据时宣称 inline 或候选窗已通过。

## 2026-12-13 决定：inline 冻结，Bottomline 为统一回退

项目负责人决定暂停 inline 交互开发，非 IME-aware 客户端统一使用 Haiku
系统 `BottomlineWindow`。候选窗只在候选列表层显示，不再尝试把预编辑
塞进候选窗。

### 候选窗位置修正

`CandidateWindow::_Place` 现在优先把候选窗放在 location reply 的下方；
只有下方超出屏幕时才翻到上方。location reply 的 line height 设有最小值
16，避免 Pe 的 Bottomline 在屏幕 2/3 位置时候选窗压住 `ni hao`。

候选列表默认横向排列：候选标签、词、注释在同一行，窗口高度为一行。
鼠标点击按候选单元格命中，不再按垂直行号。

### 系统 Bottomline 的硬限制

当前 Haiku `BottomlineWindow` 的几何在 input_server 源码中固定：

```cpp
BWindow(BRect(0, 0, 350, 16), "",
    kLeftTitledWindowLook, B_FLOATING_ALL_WINDOW_FEEL, ...)
```

它不是 add-on 创建的窗口，也不是公开 API；RimeMethod 无法调整它的
350×16 尺寸、字体、颜色或边框。要缩短或重新绘制，只能：

1. 修改 input_server 的 BottomlineWindow（OS patch，不作为项目默认前置）；
2. 使用我们自己的 CompositionPanel，通过 `be:inline_only=true` 接管
   非 aware 客户端的预编辑和提交（新架构，需要 ADR 和 translated
   commit 测试）。

项目负责人确认接受系统 Bottomline 的固定 350px 宽度；Rime 不再尝试
从 add-on 侧修改它。`inline` 交互开发暂时冻结，BTextView 的系统 inline
行为保持现状，Pe 等非 aware 客户端使用 Bottomline。

### 2026-12-13 候选窗标题条修复

Pe 的 Bottomline 位于屏幕 2/3 处时，候选窗的 `B_FLOATING_WINDOW_LOOK`
标题页签会单独绘制一条固定的 “Rime”，正好压在 Bottomline 上方，看起来
像候选列表挡住了 `ni hao`。

修复：候选窗改为 `B_NO_BORDER_WINDOW_LOOK`，不设置标题，删除所有标题
页签。候选内容仍在 Bottomline 下方，`ni hao` 完整可见。

证据：`docs/evidence/g2/2026-12-13-no-title-candidate/`。
