# Connect your Qt page

**Use `main`. Open `frontend-qt/Budgy/Budgy.pro` in Qt Creator
with a Qt 6 Desktop kit. Build, register your own account and sign in.**
The server URL is included. No server installation, database setup or SSH is needed.

Keeping a separate Qt project? Copy `network/ApiClient.h` and `.cpp`, then add:

```qmake
QT += network
CONFIG += c++17
INCLUDEPATH += $$PWD
SOURCES += network/ApiClient.cpp
HEADERS += network/ApiClient.h
```

Call through `ApiClient::instance()`. Pass your page as `context` so replies stop
when the page is destroyed. The client handles the session and server connection.

```cpp
ApiClient::instance()->createDebt(
    {"Alex", "Lunch", QDate::currentDate(), 2450}, this,
    [this](const QJsonValue& saved, const QString& error) {
        statusLabel->setTextFormat(Qt::PlainText);
        statusLabel->setText(error.isEmpty() ? "Saved" : error);
    });
```

Call after login. `2450` means $24.50 owed to you; negative means you owe them.

| Your page | Client methods |
|---|---|
| Login / registration | `login`, `registerAccount`, `logout` |
| Transactions | `listTransactions`, `createTransaction`, `changeTransactionCategory` |
| Dashboard / budgets | `getFinance`, `listCategories`, `createCategory`, `setBudgets` |
| Goals | `listGoals`, `createGoal`, `updateGoal` |
| Student Hub | `getStudentHub`, `saveStudentHub` |
| Friends & Debts | `listDebts`, `createDebt`, `deleteDebt` |
| Profile picture | `getAvatar`, `setAvatar`, `deleteAvatar` |
| Budget Wrapped | `getWrappedDetails("2026-10", context, callback)` |

Student Hub: keep the `revision` from GET and send it with your next save. A
conflict means another device changed the plan: reload rather than overwrite.
Its Save button commits the whole plan. Debts save on Add/Delete. The existing
local `friend_debts.json` is not automatically uploaded: it has no account owner.

Clear your page on `sessionChanged`. Never send a user ID to choose whose data to
read. If saving times out, reload before retrying. For HTTP 429, wait a minute.
Send Breun the error/request ID, never passwords or tokens.

Need an operation missing from the table? Send the desired inputs and result to
Breun; add a validated server operation and named client method together.
[Exact method signatures](frontend-qt/Budgy/network/ApiClient.h) ·
[API fields](backend/web/openapi.json)

Wrapped shows last month until this month’s final day, then shows this month.
Prepare expenses in that month when rehearsing. Refresh reads saved server data.

Profile pictures are now stored per account in the server database. The app resizes
uploads to at most 96×96 RGBA pixels. Existing ownerless local pictures are not
automatically imported; select the image again while signed in.

The updated Wrapped page uses `getWrappedDetails`: signed cents, transaction IDs,
configured-budget flag and truncation status. The older `getWrapped` response
remains available for existing clients.
