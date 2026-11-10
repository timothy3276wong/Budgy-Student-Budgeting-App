# Budgy Middleware

## Setup — Windows

1. Get [branch `integration/team-server-breun`](https://code.smithengineering.queensu.ca/elec376/Elec376_F26_group4/-/tree/integration/team-server-breun).
2. Copy `ApiClient.h` and `ApiClient.cpp` from `frontend-qt/Budgy/network/` into your project's `network/` folder.
3. Add to your `.pro`, then build in Qt Creator with a **Qt 6 Desktop** kit:

```qmake
QT += network
CONFIG += c++17
INCLUDEPATH += $$PWD
SOURCES += network/ApiClient.cpp
HEADERS += network/ApiClient.h
```

Already included if you use this branch's `Budgy.pro`.

## Login and save

Register at [Budgy](https://ttinker.net/budgy-debug/) with a password of at least 12 characters. The client already connects to this server.

Add these helpers to your Qt app. Pass your page's `QLabel* status`. Call `signIn()` from the login button; call `saveExpense()` **after login succeeds**.

```cpp
#include "network/ApiClient.h"
#include <QLabel>

void signIn(const QString& username, const QString& password, QLabel* status) {
    status->setTextFormat(Qt::PlainText);
    ApiClient::instance()->login(username, password, status,
        [status](const QJsonValue&, const QString& error) {
            status->setText(error.isEmpty() ? "Signed in" : error);
        });
}

void saveExpense(QLabel* status) {
    status->setTextFormat(Qt::PlainText);
    TransactionDraft expense{
        "Groceries", QDate::currentDate(), qint64(-2450), std::nullopt
    }; // $24.50 expense, without a category.
    ApiClient::instance()->createTransaction(expense, status,
        [status](const QJsonValue&, const QString& error) {
            status->setText(error.isEmpty() ? "Saved on server" : error);
        });
}
```

Amounts are integer cents: `-2450` = $24.50 spent. `std::nullopt` means no category. Results arrive in callbacks; a nonempty `error` means failure.

## Read data

Call through `ApiClient::instance()`; use your page as `context`:

| Method | Returns |
|---|---|
| `listTransactions(50, 0, context, callback)` | Transactions, limit 50 / offset 0 |
| `getFinance("2026-11", context, callback)` | Monthly totals and budget |
| `listCategories(context, callback)` | Category names and IDs |
| `listGoals(context, callback)` | Goals and their server-calculated progress |
| `logout()` | Signs out locally and requests server logout |

Callback: `(const QJsonValue& result, const QString& error)`.
Clear old account data on `sessionChanged`; refresh views on `dataChanged`.

[All API operations](https://ttinker.net/budgy-debug/api-docs). For errors, send Breun the error text and request ID, never passwords. If saving times out, check the list before retrying. For HTTP 429, wait a minute.

Category setup, complete budget updates and goal creation/editing have named client methods in `ApiClient.h`. See [team integration](backend/docs/team-integration.md) for which teammate modules are connected.
