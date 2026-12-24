# Haiku 本机 GUI 自动化测试记录

日期：2026-12-13。目标：用 VNCServer + VNCDoTool + Python 做
“输入 → 截图 → 保存 → 分析”的循环，不修改 Haiku 源码。

## 已安装/验证的组件

| 组件 | 状态 |
|---|---|
| `vncserver` 1.34 | 已通过 `pkgman install` 安装 |
| `InputEventInjector` | `/boot/system/add-ons/input_server/devices/InputEventInjector` |
| `python3.14` | 已安装 |
| `pillow_python3.14` | 已安装，`PIL 9.2.0` 可导入 |
| `libffi_devel` | 为 cffi/cryptography 构建安装 |
| `vncdotool` | 2.0.0 因 cryptography/cffi 构建失败；改用 **0.13.0** |
| Twisted | 26.10.0，随 vncdotool 0.13 安装 |
| `hey` | 系统自带，可用于窗口属性查询 |

虚拟环境：`build/gui-test/.venv`，使用 `--system-site-packages` 复用系统 Pillow。

## VNC 服务

设置一次性密码（不要把真实口令写进仓库或命令历史）：

```sh
vncpasswd
```

启动时必须禁用 BDirectWindow 读取，否则截图是全黑：

```sh
vncserver portnumber=5900 ScreenReaderBDirect=0
```

验证截图：

```sh
build/gui-test/.venv/bin/vncdo \
  -s "${VNC_SERVER:-127.0.0.1::5900}" -p "$VNC_PASSWORD" -t 10 \
  capture build/gui-test/results/vnc-screen.png
```

实测结果：

```text
1366 x 768
像素统计：黑 597378，白 187914，蓝 86960
```

说明 BScreen 读取路径正常，画面不是全黑。

## 输入注入验证

`vncdo ... move 300 250 click 1 type "abc"` 注入到 `ime_harness`，
harness 日志出现：

```text
harness: inserted "a" at 0
harness: inserted "b" at 1
harness: inserted "c" at 2
```

证明 `InputEventInjector` 和 VNC 键鼠注入路径可用。

## 当前阻塞

1. **Rime 输入法激活不稳定**
   - 设置 Rime cookie 后 engine 日志出现 `req=5`（Activate），
     随后立刻 `req=6`（Deactivate）。
   - 可能原因：Haiku 的 Alt+Space 切换输入法、BeCJK 仍作为相邻方法、
     或键盘状态残留了 Alt。
   - 在解决前，VNC 输入的字符会直接进入 harness（`inserted "a"`），
     不会进入 Rime 组合，因此不能验证 inline/Chinese。

2. **VNCDoTool 2.0 未安装**
   - 依赖 `cryptography` 需要 Rust 构建，pip 构建时间超过当前命令预算；
   - 0.13.0 已安装并支持 `type`、`key`、`capture`、`rcapture`、`expect`。
   - 若必须 2.0，可单独完成 cryptography 构建后再升级。

3. **VNC 监听地址**
   - 当前服务默认监听所有接口；只应在可信本地网络或配合防火墙使用。
   - 测试结束应停止 `vncserver`，不要把示例密码用于长期环境。

## 推荐的测试循环

```sh
# 1. 启动服务
vncserver portnumber=5900 ScreenReaderBDirect=0

# 2. 启动被测程序（例如 ime_harness）
./build/cmake/ime_harness &

# 3. 聚焦并输入
build/gui-test/.venv/bin/vncdo \
  -s "${VNC_SERVER:-127.0.0.1::5900}" -p "$VNC_PASSWORD" \
  move 300 250 click 1 pause 0.5 \
  type "nihao" pause 1 key space pause 1

# 4. 截图并保存
build/gui-test/.venv/bin/vncdo \
  -s "${VNC_SERVER:-127.0.0.1::5900}" -p "$VNC_PASSWORD" \
  capture build/gui-test/results/after-commit.png

# 5. 用 Pillow 做区域/差异断言
python3 build/gui-test/analyze.py results/after-commit.png
```

## 下一步

1. 先解决 Rime 方法激活后立即 deactivate 的问题；在 engine 日志稳定出现
   `req=5` 且无 `req=6` 之前，不继续做候选窗/截图断言。
2. 用 VNC 在 `ime_harness` 中输入 `nihao`，确认：
   - 出现内联预编辑
   - 没有候选窗/toolbar（headless 阶段）
   - 空格提交后文字正确
3. 通过后再恢复候选窗，并用 VNC 截图验证显示/隐藏。
4. 崩溃/白屏时保存 VNC 截图、`/var/log/syslog` 栈、engine 日志和 run-id，
   先恢复 input_server，再分析。

## 后台执行纪律

GUI 测试中的 VNC server、harness 和长时间输入任务必须后台化，agent
只做有界轮询，不能在前台等待：

```sh
scripts/bg.sh start harness ./build/cmake/ime_harness
scripts/bg.sh status harness
scripts/bg.sh tail harness 40
timeout 30 build/gui-test/.venv/bin/vncdo ... capture build/out.png
scripts/bg.sh stop harness
```

VNC 也必须用 `nohup ... </dev/null >log 2>&1 &` 启动；`vncdo` 每次都加
`timeout`。以前台方式启动 `vncserver` 会让 agent 端一直等待其标准输出，
不能据此判断测试失败或成功。


## 2026-12-13 自动验证结果

新增 `scripts/gui-ime-test.sh`，在真实 input_server 上通过 VNC 驱动：

| 检查 | 结果 |
|---|---|
| IME-aware BTextView inline preedit | pass |
| inline 空格提交 `你好` | pass |
| 非 IME-aware BTextView 不产生 inline CHANGED | pass |
| 系统 Bottomline 提交 `你好` | pass |
| 候选窗显示标签/候选 | pass |
| 点击第一行候选提交 `你好` | pass |

证据：`docs/evidence/g2/2026-12-13-inline-bottom-candidate/`。
注意：脚本要求事先在 Deskbar 选中 Rime；不猜测 method cookie。
