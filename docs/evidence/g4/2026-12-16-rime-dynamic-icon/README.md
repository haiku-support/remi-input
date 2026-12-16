# Rime Deskbar 中英文动态图标（2026-12-16）

- 环境：Docker + QEMU，Haiku R1/beta6 hrev59866+101-6，1280x800
- haikurime：0.0.1-10
- input_server：本地 101-6 包，含 altimitdesk 仓库的
  `patches/haiku-input-server/0003-method-replicant-update-active-icon.patch`

## 行为

`MethodAddOn.cpp` 新增 16x16 B_CMAP8 英文态图标（绿底白色 `A`）。在
`ascii_mode` 变化时调用 `_UpdateMethodIcon()`：

| 状态 | 图标 | 证据 |
| --- | --- | --- |
| 中文 | 蓝底白色 Rime 标记 | `rime-icon-zh-after-inputserver.png` |
| 英文（Shift 切换） | 绿底白色 `A` | `rime-icon-en-after-inputserver.png` |
| 再切回中文 | 蓝底白色 Rime 标记 | `rime-icon-zh-back.png` |
| 英文态重启 Deskbar 前 | 绿色 `A` | `rime-icon-en-before-deskbar-restart.png` |
| 英文态重启 Deskbar 后 | 绿色 `A` | `rime-icon-en-after-deskbar-restart.png` |
| 重启后切回中文 | 蓝色 Rime 标记 | `rime-icon-zh-after-deskbar-restart.png` |

修复前英文态仍显示蓝色，见
`rime-icon-en-before-fix-still-blue.png`。

## input_server 侧缺口

只修改 add-on 时 `SetIcon()` 不会更新 Deskbar 上当前方法的图标。Haiku
的 `MethodReplicant::UpdateMethodIcon()` 只调用菜单项的 `SetIcon()`，
而 Deskbar 图标来自 `fSegments` 缓存。0003 补丁在当前方法处于 marked
状态时同步 `fSegments` 并 `Invalidate()`；与既有 0001
`NotifyActiveMethod()` 配合，英文态可跨 Deskbar 重启保持。

## 冷启动与菜单

冷启动后 Rime 默认激活，输入 `nihao` 候选窗正常
（`rime-cold-boot-composition.png`）。方法菜单只有 `Roman` 和
`Rime >` 两项（`method-menu-after-cold-boot.png`）。

热替换 input_server 时曾观察到两个 `Rime` 菜单项；冷重启后消失。该现象
来自包升级期间 add-on 重复注册，不是 Rime 菜单构建逻辑的稳定行为，本
证据只记录冷启动后的正常状态。
