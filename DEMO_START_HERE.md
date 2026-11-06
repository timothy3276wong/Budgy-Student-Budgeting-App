# 在 Mac 上展示 Middleware Demo

这是本次 Sprint 的独立演示程序，复用团队 Qt App 的 C++ 客户端，直接连接已经运行的云端后端。
Mac 只需运行 Qt 程序，不用安装数据库或启动后端。

## 1. 下载本分支

```bash
git clone --branch sprint/qt-auth-breun --single-branch https://code.smithengineering.queensu.ca/elec376/Elec376_F26_group4.git Budgy-Sprint
cd Budgy-Sprint
```

如果从 GitLab 网页下载 ZIP，先确认分支选择的是 `sprint/qt-auth-breun`，然后解压。
如果 GitLab 暂时无法登录，可以使用附带的完整源码 ZIP，解压后操作相同。

## 2. 用 Qt Creator 打开（推荐）

1. Mac 上需要 Qt 6 的 **macOS Desktop** 开发套件、Qt Creator 和 Xcode Command Line Tools。
   已经能在这台 Mac 编译团队 Qt App 的话，通常可以直接继续。
2. 打开 `demos/middleware/MiddlewareDemo.pro`。
3. 选择本机的 **Qt 6 Desktop** Kit（不要选择 iOS、WebAssembly 或 Linux）。
4. 点击左下角绿色运行按钮。首次会编译，然后打开 Demo 窗口。
5. 如果提示缺少 Apple 编译工具，在 Mac 终端运行 `xcode-select --install`，按系统提示安装。

本仓库不包含 macOS 可执行文件。Linux 上编译出的程序不能直接在 Mac 运行。
源码在 Linux Qt 6 实测；macOS 构建需要在目标 Mac 上确认，请提前试运行。

## 3. 已配置 Qt 命令行环境时

在仓库根目录执行：

```bash
./scripts/run-middleware-demo.sh
```

如果终端找不到 qmake，但 Qt Creator 能正常编译，请直接使用 Qt Creator。
脚本构建后会自动打开 macOS 的 `.app` 内可执行文件。

## 4. 现场怎么展示

- 输入一笔支出的名称和金额。
- 指着中间的 C++ 调用，说：“前端通过这个方法，把功能接到服务器上。”
- 点击 **Run live demo**，等待真实结果。
- 展示保存成功、重新登录后数据仍在、另一账号访问被拒绝、错误数据被拒绝。
- 结尾说：“之后增加功能，可以复用这套连接、登录和数据保护，不需要每次重做。”

不需要现场输入密码；Demo 自动创建临时用途的测试账号。需要联网。
每次演示会留下两个测试账号和一条虚构交易；不要短时间连续反复点击（服务有登录频率限制）。
失败时窗口会显示真实错误，不会伪造成功。

## 其他入口

- 完整团队 Qt App：用 Qt Creator 打开 `frontend-qt/Budgy/Budgy.pro`。
- 演示讲稿与下一步计划：[SPRINT_MIDDLEWARE.md](SPRINT_MIDDLEWARE.md)
- 演示详细说明：[demos/middleware/README.md](demos/middleware/README.md)
- 接口说明：https://ttinker.net/budgy-debug/api-docs

![真实运行结果](sprint-evidence/middleware-demo.png)
