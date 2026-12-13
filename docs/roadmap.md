# HaikuRime 交互优先路线（提案）

本文件记录 2026-12-13 讨论后确定的交互优先级。它不修改 `AGENTS.md`
的强制门禁；正式调整需项目负责人批准后合入。

## 原则

- 保留 Haiku 原生输入法框架，不重写 input_server。
- 默认使用内联输入：预编辑文本由 `BTextView` 等 IME-aware 控件在光标处显示。
- 候选窗口跟随光标、不抢焦点，提交/取消/失焦后立即消失。
- `BottomlineWindow` 仅作为非 IME-aware 控件的原生兼容回退。
- `be:inline_only` / `be:translated` 是后续 P3 实验项，不与内联路径混用。
- 交互基准：macOS 鼠须管、Windows 小狼毫；不照搬 BeCJK 的独立输入框。

## 阶段

| 阶段 | 验证目标 | 当前状态 |
|---|---|---|
| P0 | 光标内联输入、替换、直接上屏 | 自动验证通过（harness，2026-12-13）；真实应用矩阵待做 |
| P1 | 候选窗跟随光标、不抢焦点 | 基本路径实测通过；翻页/多屏/焦点交叉待测 |
| P2 | 单击 Shift 切换、英文透传、快捷键兼容 | 修饰键透传已实现；待 1000 次实测 |
| P3 | 非内联控件无独立输入框回退 | 未开始；需先做非 IME-aware 测试控件 |
| P4 | librime / 完整雾凇 | librime + librime-lua 已跑通 rime_ice 日期翻译；完整雾凇矩阵待做 |
| P5 | Terminal、WebPositive 等兼容 | 未开始 |
| P6 | HPKG、UAT、产品化 | 未开始 |

## P3 设计约束

方法 add-on 的公开 API 不提供“当前客户端是否 IME-aware”的可靠信号。
因此不能全局设置 `be:inline_only=true`：

- 对 IME-aware 控件会重复显示预编辑（控件内联 + 自己的候选窗预编辑）；
- 对非 IME-aware 控件如果不提供 `be:translated`，确认文本会丢失。

P3 必须先建立两个测试控件（aware / 非 aware），分别验证：

1. `inline_only=false` 时系统 `BottomlineWindow` 的实际行为；
2. `inline_only=true` + `be:translated` 时多字节 UTF-8、取消、焦点切换和密码控件；
3. 候选窗显示预编辑时是否与内联文本重复。

未取得上述证据前，正式路径保持 `inline_only=false`，由系统决定回退。

## 参考

- BeSunPinyin: <https://github.com/DonAnthonyLee/BeSunPinyin>
  （最小原生 method 参考；许可以仓库为准，不复制代码）
- Haiku `InputServer.cpp`、`TextView.cpp`、`InputServerMethod.h`
- BeCJK：仅作行为对照，GPL/LGPL 代码不复制
