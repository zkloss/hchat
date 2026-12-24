<div align="center">

<img src="assets/icons/chat.png" width="96" height="96" alt="HChat Logo" />

# HChat (NetherLink)

**基于 Qt Widgets + Python Flask + SQLite / MySQL 构建的现代化轻量级桌面即时通讯系统**

[![Qt](https://img.shields.io/badge/Qt-6.12.1-41CD52?style=flat-square&logo=qt&logoColor=white)](https://www.qt.io/)
[![C++](https://img.shields.io/badge/C++-17-00599C?style=flat-square&logo=c%2B%2B&logoColor=white)](https://isocpp.org/)
[![Python](https://img.shields.io/badge/Python-3.9+-3776AB?style=flat-square&logo=python&logoColor=white)](https://www.python.org/)
[![Flask](https://img.shields.io/badge/Flask-3.0+-000000?style=flat-square&logo=flask&logoColor=white)](https://flask.palletsprojects.com/)
[![SQLite](https://img.shields.io/badge/SQLite-内置免配置-003B57?style=flat-square&logo=sqlite&logoColor=white)](https://www.sqlite.org/)
[![MySQL](https://img.shields.io/badge/MySQL-可选支持-4479A1?style=flat-square&logo=mysql&logoColor=white)](https://www.mysql.com/)
[![WebSocket](https://img.shields.io/badge/WebSocket-Realtime-orange?style=flat-square)](https://websockets.readthedocs.io/)
[![License](https://img.shields.io/badge/license-MIT-blue?style=flat-square)](LICENSE)

[功能特性](#-核心功能特性) • [系统架构](#-系统架构) • [快速开始](#-快速开始) • [双开调试](#-本机双开联调) • [通信协议](#-接口与通信协议) • [常见问题](#-常见问题-faq)

</div>

---

## 📖 项目简介

**HChat** 是一款采用 C++/Qt 与 Python Flask 开发的跨平台现代化桌面 IM 聊天系统。客户端界面基于 Qt Widgets 深度打磨，具备卡片式布局、毛玻璃圆角、自适应换肤与顺滑交互；服务端采用轻量高并发架构，结合 RESTful API 与 WebSocket 长连接实现毫秒级消息流转与在线感知，非常适合作为即时通讯系统设计、C++/Qt 桌面应用、网络编程的学习与二次开发基座。

---

## 🖼️ 界面预览

| 主聊天界面 | 发现页 |
| --- | --- |
| ![主聊天界面](docs/screenshots/chat.png) | ![发现页](docs/screenshots/discover.png) |

---

## ✨ 核心功能特性

### 🎨 现代化交互与主题定制
- **纸感手绘视觉风格**：米白点阵纸底、墨褐粗描边、荧光黄高亮与柿子橙主按钮，窗口式卡片配三色圆点和硬偏移阴影；顶部居中贴纸标签导航。**联系人页**为「页头搜索 + 好友卡片网格 + 右侧好友申请 / 我的名片 / 小贴士」；**发现页**为三列便签墙（朋友圈窗口卡含最新动态预览、游戏中心卡、小工具箱 + 今日一句）；**朋友圈页**为封面名片 + 发布框 + 动态流 + 右侧名片栏；**「我」页**为左栏个人名片 + 纵向设置导航、右栏限宽表单。
- **分类手绘表情包**：内置 24 个 AI 生成的手绘蜡笔贴纸风表情，分为「笑脸 / 情绪 / 手势 / 动物 / 食物 / 日常」六类，每类 4 个，点击直接发送；素材说明见 `assets/emoji/CREDITS.md`。
- **细腻的交互反馈**：页面切换与新消息淡入、贴纸按钮按压下沉（导航、发送、登录注册、联系人卡片、设置保存 / 恢复默认等均配矢量图标）、输入框聚焦描边、对方输入状态动态省略号、未读角标弹跳、登录失败卡片轻抖，以及复制 / 撤回 / 转发 / 换肤时的底部贴纸轻提示。
- **动态强调色切换**：四种手绘主题色一键切换（**柿子橙**、**番茄红**、**草绿**、**湖水蓝**）。
- **真正的深浅模式**：支持深色模式、浅色模式以及跟随系统切换（Qt 6.5+），切换后聊天消息气泡即时重绘，内置 MiSans 字体。
- **智能登录态与记住密码**：支持多账号记住与快捷切换，密码与 Session 安全隔离存储。

### ⚡ 实时双向通讯与状态感知
- **长连接实时推流**：基于 WebSocket 协议建立常驻双向通道，消息直达无需轮询。
- **输入状态提示**：“对方正在输入…” 实时同步，会话列表与聊天页顶部均可感知。
- **好友在线状态感知**：好友上线、离线毫秒级广播，头像角标实时更新状态。
- **单设备互踢保护**：支持多终端登录检测（`session_kicked`），保障账号会话安全。

### 💬 全功能即时消息系统
- **多类型消息**：原生支持文字、内置 Emoji 表情包、图片预览、音视频及任意文件。
- **视频智能抽帧预览**：优先检测系统环境中的 `FFmpeg` 自动抽取首帧画面，未安装时自动安全回退至 Qt Multimedia 解码能力。
- **消息管控能力**：
  - **3 分钟限时撤回**：支持发送后 3 分钟内消息双向撤回，撤回事件全局同步。
  - **复制 / 回复 / 转发**：消息悬停 `···` 或右键打开操作菜单，引用回复与转发历史消息。
  - **本地与会话记录管理**：支持分页拉取历史消息、一键清空会话聊天记录、日期分割线。
- **贴心的聊天体验**：
  - **草稿自动保存**：切换会话时自动保留未发送内容，返回后恢复。
  - **消息搜索与定位**：`Ctrl+F` 或点击放大镜在当前会话内筛选消息。
  - **会话列表搜索与未读筛选**：支持搜索会话以及“全部 / 未读”筛选，窗口激活时自动标记已读。
  - **多行输入框**：`Enter` 发送、`Shift+Enter` 换行，输入框随内容高度自适应。
  - **桌面通知**：新消息到达时可按偏好触发提示音、任务栏闪烁与系统托盘通知。

### 👥 完善的社交关系链
- **用户全局搜索**：支持按用户名、昵称模糊匹配查找好友（已做敏感隐私邮箱脱敏过滤）。
- **好友申请与验证机制**：支持附带验证申请理由，带有未读红点数字角标提醒，支持同意或拒绝。
- **好友卡片与资料弹窗**：好友列表支持搜索、在线状态筛选提示、快捷“聊天 / 详情”操作与删除好友。

### 📸 朋友圈（Moments）
- **发动态**：支持纯文字或文字 + 最多 9 张图片（图片先上传为附件再发布），发布框实时字数统计（上限 500 字）。
- **动态流**：九宫格图片自适应排布（1 / 2 / 4 / 多张），点击图片弹出大图预览；显示相对时间（刚刚 / N 分钟前 / 昨天等）。
- **点赞与评论**：一键点赞 / 取消点赞，点赞名单实时展示；每条动态底部可直接评论，回车即发送。
- **删除**：自己的动态可删除（级联清理评论、点赞与图片关联），他人动态无删除入口。
- **可见范围**：只看自己与好友的动态；好友可下载动态图片，非好友与非作者一律拦截。

### 🎮 探索与趣味内置生态
- **发现页生态**：内置卡片式发现页，集成基于 HTML5 Canvas 开发的经典飞机大战小游戏，工作摸鱼与娱乐兼备。

### 🔒 隐私与安全加固
- **密码哈希防泄露**：密码采用 Werkzeug PBKDF2/SHA256 安全散列加盐存储。
- **严格越权拦截（防 IDOR）**：所有附件与聊天文件下载均经过所属权与会话身份鉴权，杜绝越权下载漏洞。
- **配置与敏感凭证隔离**：提供 `config.example.json` 模板体系，用户凭证与真实配置被 `.gitignore` 彻底隔离，防止误提 GitHub。

---

## 🏗️ 系统架构

```
┌────────────────────────────────────────────────────────┐
│                   HChat Client (Qt 6)                  │
├────────────────────┬───────────────────────────────────┤
│  UI Presentation   │ LoginWindow | MainWindow | Chat   │
│  State & Models    │ AppSettings | NetworkClient       │
│  Network Layer     │ QNetworkAccessManager (HTTP REST) │
│                    │ QWebSocket (Event Push & Sync)    │
└─────────┬──────────────────────────────────────┬───────┘
          │ HTTP :9600                           │ WS :9601
          ▼                                      ▼
┌────────────────────────────────────────────────────────┐
│                   HChat Server (Flask)                 │
├────────────────────┬───────────────────────────────────┤
│  REST API Router   │ Auth | Friends | Messages | Files │
│  Async WebSocket   │ websockets Event Loop & Presence  │
│  Security Layer    │ Bearer Token Auth | IDOR Guard    │
└─────────┬──────────────────────────────────────┬───────┘
          │ SQL Queries                          │ Disk Storage
          ▼                                      ▼
┌──────────────────┐                   ┌─────────────────┐
│ SQLite (默认)     │                   │ backend/uploads │
│ MySQL (可选配置)  │                   │ (UUID 命名存储) │
│  (Auto Bootstrap)│                   └─────────────────┘
└──────────────────┘
```

---

## 📂 项目结构全景

```text
hchat/
├── src/                        # Qt 客户端 C++ 核心源码
│   ├── core/                   # 核心单例与网络层 (NetworkClient, AppSettings)
│   ├── models/                 # 数据模型结构体定义 (User, Friend, Message)
│   ├── ui/                     # 窗口与控件实现
│   │   ├── auth/               # 登录、注册界面 (LoginWindow, RegisterWindow)
│   │   ├── common/             # 通用主题、矢量图标与辅助类 (theme.h)
│   │   └── main/               # 聊天主窗、好友列表、设置中心、发现页、朋友圈页
│   └── main.cpp                # 客户端启动入口
├── ui/                         # Qt Designer 可视化设计文件 (.ui)
├── assets/                     # 客户端打包资源
│   ├── avatars/                # 预设头像
│   ├── emoji/                  # 内置表情图片
│   ├── fonts/                  # MiSans 免费商用字体
│   ├── games/                  # 发现页内置小游戏资源 (plane_battle.html)
│   └── icons/                  # 现代化矢量图标与位图资源
├── backend/                    # Python Flask 服务端
│   ├── app.py                  # 服务端主程序 (REST API + WebSocket 服务)
│   ├── config.example.json     # 服务端配置模板 (SQLite / MySQL 引擎与连接参数)
│   └── requirements.txt        # Python 依赖项清单
├── config/                     # 客户端配置
│   └── client.example.json     # 客户端网络连接配置模板
├── database/                   # 数据库脚本
│   └── schema.sql              # MySQL 数据表结构声明
├── scripts/                    # 实用开发辅助脚本
│   ├── run_two_latest.bat      # Windows 一键双开启动脚本
│   └── run_two_latest.ps1      # 双开 PowerShell 调度逻辑
├── assets.qrc                  # Qt 资源配置文件
├── hchat.pro                   # qmake 工程项目配置文件
└── README.md                   # 项目工程说明文档
```

---

## 🚀 快速开始

### 1. 环境准备

确保你的电脑已安装以下基础环境：
- **客户端**：Qt 6.12.1 (MinGW 64-bit)，同时兼容 Qt 5.15.2 Widgets 环境
- **服务端**：Python 3.9+
- **数据库**：**默认使用 Python 内置 SQLite，无需安装任何数据库即可开箱运行**；如需切换 MySQL 5.7 / 8.0+ 见下方可选配置
- **多媒体（可选）**：[FFmpeg](https://ffmpeg.org/)（加入 PATH 环境变量，可获得更佳的视频预览截帧效果）

---

### 2. 服务端依赖安装与启动（客户端会自动拉起）

> 正常使用时**不需要手动启动后端**：客户端启动时会自动探测 `http://127.0.0.1:9600/api/health`，若尚未运行，会用 `backend/.venv` 里的 Python 在后台启动 `backend/app.py`，就绪后自动继续当前流程。下面的命令用于安装依赖、单独调试服务端或部署到远程服务器。

#### 方式 A：SQLite 开箱即用（推荐，零配置）
无需创建 `backend/config.json`，安装依赖后即可运行，服务端会自动在 `backend/hchat.db` 中建表：
```powershell
cd backend
python -m pip install -r requirements.txt
# 推荐：建一个虚拟环境安装依赖，客户端会自动优先使用它
python -m venv .venv
.venv\Scripts\python.exe -m pip install -r requirements.txt
# 手动单独启动后端（调试用）
.venv\Scripts\python.exe app.py
```

#### 方式 B：使用 MySQL（可选）
进入 MySQL 执行命令创建数据库：
```sql
CREATE DATABASE IF NOT EXISTS hchat_chat DEFAULT CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci;
```
复制模板配置并填写数据库信息：
```powershell
Copy-Item config.example.json config.json
```
```json
{
  "engine": "mysql",
  "host": "127.0.0.1",
  "port": 3306,
  "user": "root",
  "password": "your_mysql_password",
  "database": "hchat_chat"
}
```
然后执行 `python app.py` 启动服务端。

> 首次启动且数据库为空时，会自动创建两个演示账号：`demo / 123456`（小满）与 `linxi / 123456`（林溪），并预置一条演示会话，可直接登录体验。

> **自动启动说明**
> - 客户端会按 `backend/.venv` → `backend/venv` → 系统 Python 的顺序寻找带 Flask / websockets 依赖的解释器，并用 `pythonw` 在后台启动 `backend/app.py`；启动日志位于 `backend/hchat-backend.log`。
> - 服务启动后会常驻后台，关闭客户端不会结束它；下次启动客户端或脚本双开时直接复用，不会重复拉起。
> - 若不想自动启动：设置环境变量 `HCHAT_AUTO_START_BACKEND=0`，或把 `config/client.json` 的 `base_url` 指向远程服务器。
> - 也可用 `HCHAT_BACKEND_DIR` 指定后端目录、用 `HCHAT_PYTHON` 指定 Python 解释器。

控制台输出服务监听成功即代表启动就绪：
- **RESTful API**：`http://127.0.0.1:9600`
- **WebSocket**：`ws://127.0.0.1:9601`
- 可通过 `GET http://127.0.0.1:9600/api/health` 查看当前使用的存储引擎与数据库。

---

### 3. 客户端编译与运行

1. 打开 **Qt Creator**，点击 `打开项目`，选择根目录下的 `hchat.pro`。
2. 构建套件（Kit）选择 `Desktop Qt 6.12.1 MinGW 64-bit`（Qt 5.15.2 MinGW 64-bit 同样可用）。
3. （可选）如果修改了后端监听端口或部署在局域网服务器，复制配置模板并修改：
   ```powershell
   Copy-Item config\client.example.json config\client.json
   ```
4. 点击 Qt Creator 左下角 **运行 (Ctrl + R)**，即可编译并调起登录界面；本地后端未运行时客户端会自动在后台拉起（登录页会短暂提示“正在启动本地服务…”），无需另开终端。

---

## 👥 本机双开联调

为了方便开发者快速测试消息收发、撤回与在线状态广播，项目中内置了双开调试脚本：

```powershell
.\scripts\run_two_latest.bat
```
> 该脚本会自动拉起两个独立的客户端进程，可分别登录不同的账号（例如账号 A 与账号 B）进行即时互动测试。若 Qt 安装在非默认目录，可通过环境变量设置 `QT_BIN` 与 `MINGW_BIN`。

---

## 🔌 接口与通信协议

### 核心 REST API 概览

| 请求方法 | 端点路径 | 权限要求 | 接口说明 |
| :--- | :--- | :---: | :--- |
| `POST` | `/api/register` | 公开 | 用户注册（需提供用户名、邮箱、密码） |
| `POST` | `/api/login` | 公开 | 用户登录，成功返回鉴权 `Token` |
| `GET`  | `/api/profile` | Bearer | 获取当前用户个人资料 |
| `POST` | `/api/profile/update` | Bearer | 更新昵称、个性签名 |
| `GET`  | `/api/user/search?q={keyword}` | Bearer | 用户搜索（已脱敏处理） |
| `GET`  | `/api/friends` | Bearer | 获取好友列表及实时在线状态 |
| `POST` | `/api/friend-requests` | Bearer | 发送好友申请 |
| `POST` | `/api/friend-requests/{id}` | Bearer | 处理好友申请（接受/拒绝） |
| `POST` | `/api/messages/send` | Bearer | 发送私聊消息（文字/附件） |
| `GET`  | `/api/conversations/{id}/messages` | Bearer | 分页拉取指定会话的历史记录 |
| `POST` | `/api/messages/recall/{id}` | Bearer | 撤回消息（3分钟限制） |
| `POST` | `/api/attachments/upload` | Bearer | 上传文件/图片/视频附件 |
| `GET`  | `/api/attachments/{id}/download` | Bearer | 下载附件（严格防越权校验） |
| `GET`  | `/api/moments` | Bearer | 获取自己与好友的朋友圈动态 |
| `POST` | `/api/moments` | Bearer | 发布动态（文字 + 附件 ID 列表） |
| `POST` | `/api/moments/{id}/like` | Bearer | 点赞 / 取消点赞 |
| `POST` | `/api/moments/{id}/comment` | Bearer | 发表评论 |
| `POST` | `/api/moments/{id}/delete` | Bearer | 删除自己的动态 |

### WebSocket 实时推送事件

客户端连接 `ws://{host}:{port}/?token={token}` 鉴权认证后，服务端将通过 JSON 数据帧主动推送以下事件：

```json
// 1. 新消息通知 (message)
{ "type": "message", "conversation_id": 1, "message": { "message_id": 101, "sender_id": 2, "content": "Hello", "created_at": "..." } }

// 2. 好友在线状态感知 (friend_presence)
{ "type": "friend_presence", "user_id": 2, "online": true }

// 3. 消息撤回广播 (message_recalled)
{ "type": "message_recalled", "conversation_id": 1, "message_id": 101 }

// 4. 输入状态同步 (typing)
{ "type": "typing", "conversation_id": 1, "user_id": 2 }

// 5. 多端登录互踢 (session_kicked)
{ "type": "session_kicked", "reason": "账号在其他设备登录" }
```

客户端同样可以发送 `{ "type": "typing", "conversation_id": 1 }` 到 WebSocket，服务端会转发给会话中的其他成员。

---

## ❓ 常见问题 (FAQ)

<details>
<summary><b>Q1: 视频消息无法生成首帧预览图？</b></summary>
客户端首帧抽取逻辑如下：首先检测系统环境变量 <code>PATH</code> 中是否存在 <code>ffmpeg</code> 工具；若存在则以毫秒级抽取清晰首帧；若未检测到则尝试使用 Qt 自带的 Multimedia 解码。如果希望获得最佳体验，建议在本机下载 <a href="https://ffmpeg.org/download.html">FFmpeg</a> 并将其 <code>bin/</code> 目录添加到系统环境变量中。
</details>

<details>
<summary><b>Q2: 启动后端提示 <code>Can't connect to MySQL server</code>？</b></summary>
默认配置下后端使用 SQLite，不会连接 MySQL。只有当你主动创建了 <code>backend/config.json</code> 并设置为 <code>"engine": "mysql"</code> 时才会使用 MySQL；请确认本地 MySQL 服务已启动且配置中的密码、端口与用户权限匹配，或者删除 <code>config.json</code> 直接使用免配置的 SQLite 模式。
</details>

<details>
<summary><b>Q3: 如何在局域网其它电脑上连入该服务端？</b></summary>
1. 启动后端时，将 <code>backend/app.py</code> 末尾的 <code>host="127.0.0.1"</code> 修改为 <code>host="0.0.0.0"</code>，并确保防火墙放行 9600 和 9601 端口。<br>
2. 在其它电脑的客户端目录中，修改 <code>config/client.json</code> 中的 <code>base_url</code> 为服务端的局域网 IP（例如 <code>http://192.168.1.100:9600</code>）即可。
</details>

<details>
<summary><b>Q4: 给控件写了 QSS 却不生效（背景色丢失）？</b></summary>
Qt 的样式表按<b>「离控件最近的样式来源」</b>优先：控件自身 → 各级祖先 → <code>qApp</code>。只要某个祖先容器调用过 <code>setStyleSheet()</code>，它就会成为其所有后代的「最近来源」，并压过更外层样式表里的同名属性——<b>连 ID 选择器（<code>#xxx</code>）也救不了</b>，因为选择器权重只在同一张样式表内部比较。<br><br>
典型症状：在页面上写 <code>#tipsCard { background:#ffe27a; }</code>，但卡片所在的 <code>side</code> 容器上有 <code>side-&gt;setStyleSheet("background:transparent;")</code>，结果 <code>background</code> 被透明的祖先规则吃掉，只剩边框和文字生效。<br><br>
<b>正确做法</b>：不要在纯布局容器（<code>QWidget</code>）上写内联样式表，改为在页面级 QSS 里用选择器声明，例如 <code>#friendsSide, #momentsHeader, #headingRow { background:transparent; border:none; }</code>。内联样式表只留给「自带完整配色、不依赖外部规则」的叶子控件（头像、气泡、徽章等）。
</details>

---

## 🎨 素材致谢

表情面板中的 24 个手绘蜡笔贴纸风表情为本项目使用 AI 图像生成（ImageGen）制作的原创素材；历史消息中可能引用的旧表情来自 [OpenMoji](https://openmoji.org)（v15.0.0，[GitHub](https://github.com/hfg-gmuend/openmoji)），采用 [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/) 授权并保留用于兼容，详见 `assets/emoji/CREDITS.md`。其余界面图标与涂鸦由程序实时绘制。

---

## 📄 开源许可证

本项目基于 [MIT License](LICENSE) 开源许可证发布。欢迎自由学习、交流与提交 PR！
