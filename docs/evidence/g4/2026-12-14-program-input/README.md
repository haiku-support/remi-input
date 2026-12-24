# 物理机多程序输入验证（2026-12-14）

- 机器：`shredder` / Haiku R1~beta6 hrev59866+101 x86_64（192.168.2.52）
- 安装包：现有 `haikurime-0.0.1-3-x86_64.hpkg`，未重新构建或安装
- 输入法：`RimeMethod.so` + `/boot/system/servers/rime_engine`
- 二进制核对：已安装的 `RimeMethod.so` / `rime_engine` 与机器上
  `build/packages/stage-haikurime-test/` 中的产物逐字节一致（UAT/test 构建），
  与 `stage-haikurime/` 不一致。
- 激活：`setmethod2 1 12`，日志确认 `HAIKU MethodActivated(true)` 和
  `menu build status=0 built=1 schemas=9`

## 结果

| 程序 | 输入 | 结果 |
| --- | --- | --- |
| Pe | `nihao` -> 候选 -> `1` | 通过，上屏 `你好` |
| StyledEdit | `nihao` -> 候选 -> `1` | 通过，上屏 `你好` |
| Terminal | `zhongguo` -> 候选 -> `1` | 通过，上屏 `中国` |
| WebPositive textarea | `nihao` -> 候选 -> `1` | 通过，上屏 `你好` |
| WebPositive input | `zhongguo` -> 候选 -> `1` | 通过，上屏 `中国` |

候选窗、数字选词、翻页和提交动作均由 `build/rime-keys.log` 中的
`result key=... consumed=1 actions=...` 记录交叉确认。

## 观察

- WebPositive（WebKit）在 VNC 下刷新明显滞后，截图经常慢一帧；判断以上屏后的
  下一帧或日志为准。
- 候选窗目前固定在屏幕/窗口左下角，不跟随文本光标。
- `_ConnectionLoop()` 每秒执行一次 `Hello`/`Ping` 并写一行 `connection hello`，
  长时间运行会让 `rime-keys.log` 快速膨胀（本次约 2 万行），也可能带来周期性开销。
