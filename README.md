# 基于 WebSocket 的多人对战网页五子棋

![build](https://github.com/mountain-tai-stone/websocket-gomoku/actions/workflows/build.yml/badge.svg)

一个用 C++11 实现服务端、原生 HTML/CSS/JS 实现前端的在线五子棋对战项目。

浏览器通过 HTTP 完成注册/登录拿到会话，之后**只用一条 WebSocket 长连接**完成大厅浏览、邀请对战、落子、聊天、退出的全流程。

---

## 界面预览

| 登录 | 游戏大厅 |
|---|---|
| ![登录页](docs/images/login.png) | ![游戏大厅](docs/images/lobby.png) |

| 对局与聊天 | 胜负结算 |
|---|---|
| ![对局页](docs/images/game.png) | ![胜利结算](docs/images/win.png) |

| 注册 | 收到对战邀请 |
|---|---|
| ![注册页](docs/images/register.png) | ![邀请弹窗](docs/images/invite.png) |

---

## 功能一览

**账号**
- 注册 / 登录，用户信息存 MySQL
- 登录成功后下发 `Set-Cookie: SSID=<会话号>`，后续请求与该 Cookie 绑定

**游戏大厅**
- 实时在线列表：玩家 ID、总场次、胜率、当前状态
- 上线 / 下线即时广播，无需刷新
- 状态可视化：大厅中、邀请中、被邀请中、对战中

**邀请对战**
- 选人 → 邀请 → 对方弹窗同意/拒绝
- 发起方可主动取消
- 邀请期间锁定选人，避免同时向多人发邀请
- 对方掉线 / 取消时自动把自己放回大厅

**对局**
- 15×15 Canvas 棋盘，星位与最后一手标记
- 黑先、白后，未到自己的回合棋盘锁定
- 落子由**服务端**校验（回合、占用、终局）并判定五连
- 胜负结果双方分别弹窗（"你赢了" / "你输了"），可"确定"留在房间继续聊天

**聊天**
- 房间内实时聊天，右侧可折叠面板
- 对方消息在左、自己在右，圆形头像取 ID 前三个字符
- 收起时未读消息在图标上显示红点

**退出**
- 退出房间：离桌回大厅，对手判胜
- 退出游戏：整体下线，回登录页
- 直接关页面：前端尽力发 `exit_game`，服务端在连接断开时兜底处理

---

## 技术栈

| 层 | 选型 |
|---|---|
| 网络 | websocketpp（基于 asio） |
| 数据格式 | jsoncpp |
| 存储 | MySQL（C API 直连） |
| 并发原语 | boost_system、pthread |
| 语言标准 | C++11 |
| 前端 | 原生 HTML + CSS + JavaScript，Canvas 绘图，无框架、无构建步骤 |

---

## 目录结构

```
source/
├── gobang.cpp          程序入口（从环境变量读取数据库配置）
├── server.hpp          HTTP 路由、WebSocket 回调、业务调度、输入校验
├── hall.hpp            大厅管理：玩家状态、邀请/同意/拒绝/取消、退出结算
├── room.hpp            房间管理：棋盘、落子校验、五连判定、房间广播
├── online.hpp          在线表：id ↔ 连接，区分「大厅」与「房间」两张表
├── session.hpp         会话管理：SSID 分配、过期定时、按 id 清理
├── db.hpp              用户表操作：注册、登录、取信息、胜负计数
├── util.hpp            工具：MySQL 连接/转义 / JSON / 字符串 / 文件
├── logger.hpp          日志宏
├── Makefile            构建脚本
└── wwwroot/            前端静态资源
    ├── hall.html       大厅 + 对局 + 聊天（单页）
    ├── login.html      登录页
    ├── register.html   注册页
    ├── 404.html
    └── favicon.ico

docs/
├── 协议文档.md          HTTP / WebSocket 消息格式
├── 开发笔记.md          设计取舍与踩坑记录
└── images/              README 截图

deploy/
├── gobang.service       systemd 服务单元
└── gobang.env.example   环境变量模板
```

---

## 快速开始

### 1. 环境依赖

```bash
# Debian / Ubuntu 为例
sudo apt install g++ make libmysqlclient-dev libjsoncpp-dev libboost-system-dev libwebsocketpp-dev
```

需要一个可用的 MySQL 实例。

### 2. 建库建表

```bash
mysql -h127.0.0.1 -P3306 -u<用户名> -p < sql/schema.sql
```

建表语句见 `sql/schema.sql`，默认库名为 `gobang`。

### 3. 配置数据库连接

连接参数全部通过环境变量传入，源码中不再保存地址和口令：

```bash
export GOBANG_DB_HOST=127.0.0.1
export GOBANG_DB_PORT=3306
export GOBANG_DB_USER=gobang
export GOBANG_DB_PASS='your-password'
export GOBANG_DB_NAME=gobang
export GOBANG_PORT=8888          # 可选，默认 8888
```

Windows PowerShell 使用 `$env:GOBANG_DB_HOST="127.0.0.1"` 这类写法即可。

### 4. 编译

```bash
cd source
make
```

产物为同目录下的 `gobang`。Makefile 会优先通过 `mysql_config` 获取头文件与库路径；如果系统没有 `mysql_config`，则回退到 `-lmysqlclient`。

### 5. 启动

```bash
cd source          # 必须在 source 目录下启动
./gobang
```

服务默认监听 `8888` 端口，可用 `GOBANG_PORT` 覆盖。

> ⚠️ **必须在 `source` 目录下运行**：静态资源根目录写死为 `./wwwroot/`，404 页面也用了相对路径，换目录启动会读不到页面。

### 6. 访问

```
http://<服务器IP>:8888/
```

根路径会返回 `login.html`。注册两个账号，用两个浏览器（或一个正常 + 一个隐私窗口）分别登录，即可体验邀请、对局与聊天。

> 演示环境不要使用真实密码。项目没有 HTTPS/WSS，仅适合内网或本地演示。

---

## 架构说明

### 模块关系

```
                ┌──────────────────────────────┐
   HTTP 请求 ───▶│  server.hpp                  │
                │  ├ /reg /login /info         │
                │  └ 静态文件 wwwroot          │
                └───────────┬──────────────────┘
                            │
   WebSocket ──────────────▶│  /hall 长连接
   （登录后建立）             │
                            ▼
                ┌──────────────────────────────┐
                │  hall_manager                │ 玩家状态机
                │  0 大厅中 1 邀请中           │ 邀请/同意/拒绝/取消
                │  2 被邀请中 3 对战中         │ 退出结算
                └──────┬──────────────┬────────┘
                       │              │
              ┌────────▼───────┐  ┌───▼─────────────┐
              │ online_manager │  │  room_manager   │
              │ 大厅表 / 房间表 │  │  房间 / 棋盘     │
              └────────┬───────┘  └───┬─────────────┘
                       │              │
              ┌────────▼──────┐  ┌────▼──────────┐
              │ session       │  │ user_table    │
              │ SSID → 用户   │  │ MySQL user 表 │
              └───────────────┘  └───────────────┘
```

### 连接模型

- 服务端是**单 io 线程**：所有 HTTP 回调与 WebSocket 回调都在同一个线程里串行执行，因此大厅/在线表上的操作天然不会并发（这也是很多地方能不加锁的原因）。
- **数据库连接开启自动重连**：MySQL 空闲超过 `wait_timeout` 后连接会失效，下一次查询前 `mysql_ping` 会触发重建，避免服务运行数小时后所有注册/登录请求突然失败。
- **一个用户只维持一条 WebSocket 连接**。进入对局不新建连接、也不跳转页面，只是在同一个页面里把「大厅视图」切换成「对局视图」。
- 之所以这样做：WebSocket 的生命周期绑定在当前 document 上，`location.href` 跳转会直接销毁连接。要在整局游戏中保持一条连接，就不能跳页。

### 状态机

```
                 邀请               对方同意
   0 大厅中 ──────────▶ 1 邀请中 ──────────▶ 3 对战中
      ▲  ▲                  │                  │
      │  │   对方拒绝/取消   │                  │ 分出胜负 / 一方退出
      │  └──────────────────┘                  │
      │                                        │
      └──────────── 回到大厅（status 0）────────┘

   被邀请方：2 被邀请中 ──同意──▶ 3 对战中
                      └──拒绝/对方取消──▶ 0 大厅中
```

离线时广播 `status: -1`，前端直接从列表移除该行。

---

## 通信协议

HTTP 接口与 WebSocket 消息的完整字段说明见 **[docs/协议文档.md](docs/协议文档.md)**。

一句话概括：所有 WebSocket 消息都是 JSON，用 `optype` 区分类型；大厅与房间共用同一条连接，靠 `room_id` 归属。

---

## 生产部署（systemd）

仓库提供了 `deploy/gobang.service` 与 `deploy/gobang.env.example`：

```bash
sudo useradd -r -s /sbin/nologin gobang
sudo mkdir -p /opt/gobang
sudo cp -r source sql /opt/gobang/
sudo cp deploy/gobang.service /etc/systemd/system/
sudo cp deploy/gobang.env.example /etc/gobang.env
sudo chmod 640 /etc/gobang.env
sudo chown root:gobang /etc/gobang.env
# 编辑 /etc/gobang.env，填入真实数据库口令
sudo systemctl daemon-reload
sudo systemctl enable --now gobang
```

日志写入 `/var/log/gobang.log`。更新版本后执行 `sudo systemctl restart gobang` 即可。

---

## 已知限制

这些是实现时明确知道、但受时间/复杂度限制没有做的点：

1. **密码哈希强度不足**。`user.password` 使用 MySQL `PASSWORD()` 函数存储，属于无盐 SHA1 变体，且 MySQL 8.0 已移除该函数；仅适合教学/演示，生产应改为 bcrypt / Argon2。
2. **会话过期策略不完整**。登录后会话为 30 秒临时态，建立长连接后改为永久；但 `/info` 里会把过期时间重置回 30 秒，导致「刷新大厅页后长时间不操作会掉线」。建议去掉 `/info` 中的续期，或仅在无长连接时续期。
3. **无断线重连**。网络抖动导致连接断开后需要重新登录，重连后进入的是大厅而非原对局。
4. **无观战 / 回放**。对局只支持两人，第三人看不到棋盘。
5. **聊天敏感词是硬编码的单个词表**，仅做演示用途。
6. **在线列表一次性全量下发**（`/info`），没有分页，人数很多时会有压力。
7. **无 HTTPS / WSS**。当前是明文 HTTP + 明文 WebSocket，仅适合内网或演示环境。
8. **SQL 使用转义而非预处理语句**。注册/登录已做长度、字符集校验，并用 `mysql_real_escape_string` 转义；生产环境仍建议改用 `mysql_stmt_*` 预处理接口。
9. **服务端是单 io 线程**。当前规模下逻辑简单、无需加锁；如果要支撑更大并发，需要引入多线程 io 与更细粒度的状态同步。

## 安全说明

- 用户名限制为 1–32 位字母、数字、下划线或连字符；密码限制为 6–18 位。
- 数据库连接参数全部从环境变量读取，仓库中不包含任何主机地址或口令。
- 静态资源处理拒绝 `..` 与反斜杠，避免目录穿越。
- 这仍然是一个教学/演示项目，不建议直接部署到公网承载真实用户。

---

## 开发过程中的设计取舍

项目从"能登录"一路迭代到"能下完整一局"，中间有几个关键决定，记录在 **[docs/开发笔记.md](docs/开发笔记.md)**，包括：

- 为什么最终把两个页面合并成单页
- WebSocket 消息里 `optype` 类型混用的坑
- 服务端为什么不能信任客户端上报的对手 id
- 终局后退出为什么会重复结算、怎么修的
- 两个会让进程直接崩溃的 C++ 细节

对理解这份代码的设计意图会有帮助。
