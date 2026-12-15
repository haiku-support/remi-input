# haikurime 0.0.1-9 验收（2026-12-15）

- 环境：Docker + QEMU 中的 Haiku R1/beta6 hrev59866+101，1280x800
- input_server：101-5（本地打入 `altimitdesk` 的 0002 补丁），md5
  `d1bfef058851f2fbaa475f78297d9ee6`
- haikurime：0.0.1-9 UAT snapshot
- 输入事件：QEMU QMP `input-send-event`

## 0.0.1-9 变更

- `MethodAddOn` 在构造“方案”子菜单后对子菜单项设置 reply target
  （`schemas->SetTargetForItems(fReplyMessenger)`），作为 addon 侧兜底；
- `_ConnectionLoop()` 的 `connection hello` 日志只在
  error/ready/generation 变化时输出，避免每秒刷屏和长期运行日志膨胀；
- 方案菜单的完整修复仍依赖 input_server 侧递归设置 target
  （`patches/haiku-input-server/0002-method-replicant-nested-menu-target.patch`
  于 `altimitdesk` 仓库）。`BMenu::SetTargetForItems()` 不递归子菜单，
  `BMenuItem::Archive()` 又不保存 target，仅靠 addon 侧设置不足以覆盖
  Deskbar 重启后的 archive/instantiate 路径。

## 验收结果

1. 默认雾凇拼音输入 `nihao`：
   `1 你好 2 〇 3 拟好 4 你 5 泥`
2. 长按 Deskbar Rime applet，展开 `Rime > 方案`，9 个方案项均可显示；
3. 选择“中文九键”，同一会话再次输入 `nihao`，候选变为：
   `1 好你好 ni hao 2 口 3 拟好 ni hao 4 你 ni 5 尼 ni`。

日志确认菜单项被 invoke 并送达 addon：

```text
368610358 menu select schema id=t9
368610423 select schema id=t9
```

## 证据

- `01-schema-submenu.png`：展开的方案子菜单；
- `02-rime-ice-baseline.png`：雾凇拼音 `nihao` 候选；
- `03-t9-after-menu-selection.png`：切换到中文九键后的候选；
- `schema-selection.log`：运行环境、Deskbar items 与方案选择日志。

## 备注

- 采证用的 0.0.1-9 包内含临时 `LogKey` 诊断；提交前已删除，行为不变。
- 中文九键验证后已用 `/boot/home/schema_tool rime_ice` 恢复默认方案。
