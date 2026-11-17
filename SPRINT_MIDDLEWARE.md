# Sprint：Qt 通过 C++ 客户端调用云端后端

## 本次可以展示的成果

目标：前端像调用 C++ 方法一样新增交易，由服务器验证身份、保存数据，并返回结果。

```text
Qt Add Transaction 窗口
  -> ApiClient::createTransaction(TransactionDraft, callback)
  -> HTTPS + 登录会话
  -> Crow Guard：认证、请求大小/来源检查、请求 ID
  -> 交易接口：字段校验、分类归属校验
  -> 原有 TransactionRepository：按认证用户隔离数据、SQLite 持久化
  -> 返回结果，Qt 更新 Transactions、Dashboard、Budget & Goals
```

服务已部署在 https://ttinker.net/budgy-debug/。运行 Qt 只是在打开客户端，不是在部署服务器。

## 前端看到的调用方式

```cpp
TransactionDraft draft{
    "Sprint groceries", QDate::currentDate(), -2450, std::nullopt
};
ApiClient::instance()->createTransaction(draft, this,
    [this](const QJsonValue& saved, const QString& error) {
        if (!error.isEmpty()) {
            // 在当前页面显示错误。
            return;
        }
        // saved 是服务器保存后的交易，包含 id。
    });
```

现有 Add Transaction 页面已经实际使用这个方法，不是未接入的示例。
客户端还提供 `listTransactions`、`listCategories`、`getFinance`、`login`、`logout`。
其他操作仍可通过统一 `request()` 调用；尚未把全部 18 个 HTTP 操作封装成具名 C++ 方法。

## 4 分钟演示流程

1. **30 秒，架构**：展示上面的调用链。说明旧 C++ 数据库层被服务器复用。
2. **90 秒，真实操作**：打开 Qt，登录自己的演示账号。Budget & Goals 新增一个分类，设置月度预算。
   在 Transactions 新增一笔 $24.50 支出并选择分类，切换 Dashboard 和预算页查看真实支出。
3. **45 秒，持久化**：退出再登录，交易仍然存在。说明数据存在服务器，不是 Qt 内存里的样例。
4. **45 秒，权限**：切换另一个测试账号，数据不共享。展示测试报告中跨用户访问返回 404、普通用户管理账号返回 403 的证据。
5. **30 秒，交接与计划**：展示接口文档，解释后续增加业务模块不必重写登录、网络和数据库基础设施。

启动方式：运行 `scripts/run-qt-demo.sh`，或直接运行本机已经编译的 `build/qt-sprint/Budgy`。
请提前打开 Qt 检查自己的账号。不要在展示时显示密码、token、SSH 私钥或 root 凭据。
使用自己记得的账号；也可以从 Qt 注册两个新测试账号。

## 可以直接说的英文

> We now have a working vertical slice of the middleware architecture. Our existing Qt frontend calls a named C++ client method, which sends an authenticated HTTPS request to our deployed C++ backend. The server validates the request and ownership, reuses our transaction repository, and persists the data in SQLite. The same data drives the transaction list, dashboard, and monthly budget view. We have also tested cross-user isolation and role restrictions. Next, we will extend the typed client interface and integrate additional business modules into this shared infrastructure.

## 实际完成与限制

已完成：服务器部署、HTTPS、账号/会话、角色、交易所有权隔离、基本请求校验、认证接口限流、请求 ID、SQLite 持久化、真实 Qt 联调、18 个操作的接口契约。

安全检查是分层的：中间层负责通用身份检查，业务/数据层负责对象归属和业务规则。
这不是完成安全审计的产品。现有认证限流是小型联调服务的全局配额，不是完整的按用户/IP 限流。
不会把“客户端上传任意代码到服务器编译执行”作为扩展方式。

未完成：完整强类型 SDK、模块化路由注册、统一结构化错误类型、独立服务端模块边界、Goals 储蓄业务接入、生产级安全加固。
现有 FinanceStore/AuthStore 仍同时承担部分业务逻辑和存储职责。
当前业务代码变化仍需编译和部署服务器；不承诺新增任意功能时服务器完全不用改。

## 后续计划与粗估

假设现有分支可用、一名熟悉 C++/Qt 的开发者推进，无新的需求变化：

| 阶段 | 交付目标 | 粗估投入 |
|---|---|---|
| 当前 Sprint | 已有完整调用链 + 具名 C++ 调用 + 实际验证 + 演示说明 | 本次完成；预留 20–30 分钟自行彩排 |
| 下一步 | 覆盖全部现有接口的强类型输入/返回/错误；统一客户端处理 | 1–2 个开发日 |
| 框架整理 | 拆分路由/业务模块，明确注册方式，增加契约自动检查 | 1–2 个开发日 |
| 功能扩展 | 统一 Goals 头文件/实现、持久化、接口，再接 Qt 控件 | 接口和 UI 需求确认后约 2–4 个开发日 |
| 安全加固 | 按身份/IP 限流、权限矩阵、日志/备份恢复测试、独立审查 | 另留至少一个迭代，按实际部署风险确定 |

估算不是交付承诺，团队并行程度与学校 GitLab 上尚未获取的更新会影响时间。

## 交接入口

- 人读文档：https://ttinker.net/budgy-debug/api-docs
- 机器可读契约：https://ttinker.net/budgy-debug/openapi.json
- 架构和接入说明：`backend/docs/backend-integration.md`
- 功能现状：`backend/docs/qt-integration-map.md`
- C++ SDK 源码：`frontend-qt/Budgy/network/ApiClient.h` 与 `.cpp`
- 契约测试：`sprint-evidence/api-contract-tests.txt`（全部 18 个操作、100 个 HTTP 校验）
- 本轮 SDK/Qt 云端实测：`sprint-evidence/qt-sdk-public-test.txt`

本地集成分支：`sprint/qt-auth-breun`。未推送到团队 main。服务器和本地交付物可用于展示；
让队友获得完整代码仍需将集成分支交给团队审查和合并。
