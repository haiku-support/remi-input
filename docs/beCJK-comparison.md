# BeCJK GUI/交互对照（行为参考，不复制代码）

来源：`HaikuArchives/BeCJK`，本地审查副本
`build/vendor/BeCJK-master`，未提交到仓库。

许可：BeCJK AddOn 为 GPL-2，BeSavager 为 LGPL-2。本文只记录行为、
组件职责和交互顺序，不复制源码、不引入其代码。

## 1. BeCJK 的组件划分

| 组件 | 代码位置 | 职责 | 关键窗口属性 |
|---|---|---|---|
| `SInputAddOn` | `InputAddOn.cpp` | `BInputServerMethod`；Filter、模块/语言状态、菜单、Show/Hide 调用 | 无窗口 |
| `SInputPanel` | `InputPanel.cpp` | 常驻状态/设置 toolbar：中英、模块、角标、标点、信息、拖动条 | `B_FLOATING_ALL_WINDOW_FEEL`、`B_ALL_WORKSPACES`、`B_AVOID_FOCUS`、`B_WILL_ACCEPT_FIRST_CLICK`、`B_ASYNCHRONOUS_CONTROLS` |
| `SInputPopupWindow` | `InputPopupWindow.cpp` | bottom 模式的预编辑窗：白底 `BTextView` + 拖动条 | `B_AVOID_FOCUS`、`B_ALL_WORKSPACES`、`B_WILL_ACCEPT_FIRST_CLICK` |
| `SInputSelector` | `InputSelector.cpp` | 候选列表：原始编码、候选、选字键、高亮、上下翻页、横/纵布局、屏幕边界钳制 | `B_AVOID_FOCUS`、`B_ALL_WORKSPACES`、`B_WILL_ACCEPT_FIRST_CLICK` |
| `SInputAddOnLooper` | `InputAddOn.cpp` | 接收菜单/窗口消息，回到 add-on 的锁和状态 | BLooper |

三者是三个独立窗口、三个独立生命周期：

- `SInputPopupWindow` = bottom 模式的**预编辑**
- `SInputSelector` = **候选列表**
- `SInputPanel` = **常驻 toolbar / 设置入口**

这正好说明我们之前把三者混在一起是错的。

## 2. BeCJK 的实际交互顺序

### 2.1 开始输入

`Filter()` 在模块接受按键后：

1. 若尚未 activated，创建 `B_INPUT_METHOD_STARTED`，带 `be:reply_to`。
2. `AddMessage()`：
   - `popup_style == true`：把 STARTED/CHANGED 发给 `SInputPopupWindow`，不放入 `outList`，系统不会创建 BottomlineWindow。
   - `popup_style == false`：放入 `outList`，由 input_server 交给 IME-aware 客户端内联显示。
3. `Refresh()` 生成候选，`ShowSelector(where)` 显示 `SInputSelector`。

### 2.2 候选列表

`ShowSelector()`：

- 从模块取 `SelectItems()`、`SelectKeys()`、当前页/高亮。
- 取 `where`：调用方传入的 caret/行位置；popup 模式下用 popup 窗口底部 +5。
- `SetItems(origin_buffer, items, selkeys, ...)`：
  - `origin_text` 显示原始编码
  - 候选文本、红色选字键、绿色注释
  - 选中项高亮
  - 有上下页时显示翻页按钮
  - 横向超屏时自动切纵向
- 屏幕边界钳制：右/下越界时移动到屏幕内。
- `Show()`，然后 `Activate(false)`，避免抢焦点。
- 若已有候选但 `AutoHideSelector` 为 false，即使没有候选也显示 origin text。

### 2.3 结束/上屏

`MethodStopped()`：

- 重置模块、`activated = false`
- 显式 `HideSelector()`，对 selector 加锁后 `Hide()`
- popup 模式由 `B_INPUT_METHOD_STOPPED` 触发 `SInputPopupWindow::Hide()`
- 不依赖“空 snapshot”来隐藏候选列表

### 2.4 bottom 模式的提交

`SInputPopupWindow::MessageReceived()`：

- STARTED：清空 text，`Show()`，`Activate(false)`
- CHANGED 非 confirmed：更新 text
- CHANGED confirmed：把提交文本按 UTF-8 字符拆成 `B_KEY_DOWN`/`B_KEY_UP`，由 `input_addon->EnqueueMessage()` 发回 input_server
- STOPPED：`Hide()`

因此 BeCJK 的 bottom 模式不是系统 `BottomlineWindow`，而是 add-on 自己拥有的白底窗口；
它的显示/隐藏由 add-on 的显式状态机控制。

### 2.5 toolbar / 菜单

- `SInputPanel` 在 add-on 构造函数/激活时创建，`Run()` 启动自己的 looper。
- 面板包含中英切换、模块选择、角标、标点、信息按钮和拖动条。
- `SetMenu(input_addon_menu, msgr)` 使用 add-on 的 looper 作为菜单 target。
- 面板显示状态通过 `Shift+F3` 切换，位置/显示状态写入设置。
- 菜单和面板都直接读 add-on 状态，不存在跨进程异步状态不一致。

## 3. 为什么 BeCJK 这三块稳定

1. **单进程、单状态源**：输入状态、selector、popup、panel 都在 add-on 内，锁和状态直接可见。
2. **显式生命周期**：STARTED/CHANGED/STOPPED 和 Show/Hide 成对出现，不靠超时或空快照推断。
3. **候选列表与预编辑分离**：selector 是候选列表；popup 是 bottom 预编辑；panel 是 toolbar。
4. **窗口属性明确**：`B_AVOID_FOCUS` + `B_ALL_WORKSPACES` + `B_WILL_ACCEPT_FIRST_CLICK` + `Activate(false)`。
5. **定位有边界处理**：`SetItems()` 内对屏幕右/下边界钳制，横向超宽切纵向。
6. **bottom 模式自己画预编辑**：不依赖系统 BottomlineWindow 的异步创建/退出，因此没有“系统白框残留”这一类问题。
7. **菜单/工具栏在同一 looper**：不会出现 engine 窗口与 add-on 状态不同步。

## 4. 与本项目的差异

| 项目 | BeCJK | 当前 HaikuRime |
|---|---|---|
| UI 进程 | add-on 进程 | engine 进程 |
| 候选列表 | add-on 的 `SInputSelector` | engine 的 `CandidateWindow` |
| bottom 预编辑 | add-on 自己的 popup 窗口 | 系统 `BottomlineWindow` |
| toolbar | add-on 的 `SInputPanel` | engine 的临时 `ToolbarWindow` |
| 菜单 | add-on `SetMenu` + looper | 目前关闭 |
| 候选显示/隐藏 | 显式 Show/Hide | snapshot + kCancel，异步 |
| 候选交互 | 点击、翻页、横/纵、编码/注释 | 仅显示列表 |
| 窗口定位 | where + 屏幕边界钳制 | anchor + 上翻，未完整边界测试 |

这解释了为什么 BeCJK 的 bottom、候选列表、toolbar 稳定，而我们的系统 Bottomline 白框和 engine 候选窗异步隐藏会出问题。

## 5. 可借鉴的行为，不是代码

1. 候选列表的显示/隐藏由 `STARTED/STOPPED` 显式驱动，不能只靠空 snapshot。
2. bottom 预编辑窗口如果要做稳定，必须由我们拥有并显式 Show/Hide；系统 Bottomline 只能作为兼容回退。
3. toolbar 是独立的状态/设置窗口，不属于候选窗；应和候选窗、预编辑窗分离。
4. 候选列表必须支持 origin preedit、选字键、注释、高亮、翻页、屏幕边界钳制。
5. 菜单 target 和 UI 状态应属于同一个 looper，避免跨进程状态不同步。
6. 窗口统一 `B_AVOID_FOCUS`、`B_ALL_WORKSPACES`、`B_WILL_ACCEPT_FIRST_CLICK`，显示后 `Activate(false)`。

## 6. 需要项目负责人决定的架构问题

AGENTS.md §3.1 规定候选窗在 engine 进程；BeCJK 的稳定实现则把所有 UI 放在 add-on 进程。
两者不能同时默认成立，必须先做 ADR：

- 方案 A：保留 AGENTS 架构，engine 拥有候选窗/toolbar，但补齐显式生命周期和 UI 确认。
- 方案 B：engine 只做 headless Rime，add-on（或独立 UI 进程）拥有候选窗、bottom 预编辑、toolbar，接近 BeCJK 的稳定性。
- 方案 C：新增独立 UI 进程，engine 和 add-on 都不持有窗口。

在 ADR 批准前，不应继续在 engine 里叠加 toolbar 或重写候选窗交互。
