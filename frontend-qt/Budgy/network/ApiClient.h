#pragma once
#include <QObject>
#include <QJsonObject>
#include <QJsonArray>
#include <QJsonValue>
#include <QNetworkAccessManager>
#include <QUrl>
#include <functional>
#include <QDate>
#include <optional>
#include <QVector>

// Public SDK input: dollars are converted to signed integer cents by the UI once.
struct TransactionDraft {
    QString name;
    QDate date;
    qint64 amountCents;
    std::optional<qint64> categoryId;
};

struct AvatarDraft { int width,height; QByteArray rgba; };

struct DebtDraft { QString friendName,note; QDate date; qint64 amountCents; };

struct GoalDraft { int type; qint64 targetCents; QDate targetDate; std::optional<qint64> categoryId; };
struct CategoryDraft { QString name,month; qint64 limitCents,spentCents; QDate date; };
struct BudgetLimit { qint64 categoryId,limitCents; };

enum class ApiErrorKind { None, InvalidRequest, Network, Http, InvalidResponse };

struct ApiError {
    ApiErrorKind kind = ApiErrorKind::None;
    int httpStatus = 0;
    QString message;
    QString requestId;
    // A write may have reached the server even when its response was lost/invalid.
    bool outcomeUnknown = false;
    bool failed() const { return kind != ApiErrorKind::None; }
    QString displayMessage() const {
        return requestId.isEmpty() ? message : message + " [request " + requestId + "]";
    }
};

// Shared by all Qt pages. Tokens stay in process memory, never in files or logs.
class ApiClient : public QObject {
    Q_OBJECT
public:
    using DetailedCallback=std::function<void(const QJsonValue&,const ApiError&)>;
    using Callback=std::function<void(const QJsonValue&,const QString&)>;
    static ApiClient* instance();
    explicit ApiClient(QObject* parent=nullptr);
    void request(const QByteArray& method,const QString& path,const QJsonObject& body,QObject* context,Callback callback);
    // Same transport, with machine-readable errors for pages that need recovery actions.
    // Only relative api/... paths on the configured backend are accepted.
    void requestDetailed(const QByteArray& method,const QString& path,const QJsonObject& body,QObject* context,DetailedCallback callback);
    void login(const QString& username,const QString& password,QObject* context,Callback callback);
    void logout();
    // Named remote operations. Pages do not need HTTP paths or JSON field names.
    void createTransaction(const TransactionDraft& draft,QObject* context,Callback callback);
    // Replaces every field of an existing transaction (name, date, amount, category).
    void updateTransaction(qint64 id,const TransactionDraft& draft,QObject* context,Callback callback);
    // Permanently deletes one of the signed-in user's transactions.
    void deleteTransaction(qint64 id,QObject* context,Callback callback);
    void listTransactions(int limit,int offset,QObject* context,Callback callback);
    void getFinance(const QString& month,QObject* context,Callback callback);
    // Budget Wrapped for one YYYY-MM month (expenses in positive cents).
    void getWrapped(const QString& month,QObject* context,Callback callback);
    // Signed ledger rows for the updated Wrapped page; legacy getWrapped remains available.
    void getWrappedDetails(const QString& month,QObject* context,Callback callback);
    void listCategories(QObject* context,Callback callback);

    void registerAccount(const QString& username,const QString& password,const QString& email,QObject* context,Callback callback);
    void verifySession(QObject* context,Callback callback);
    void createCategory(const CategoryDraft& draft,QObject* context,Callback callback);
    void setBudgets(const QString& month,qint64 totalCents,const QVector<BudgetLimit>& limits,QObject* context,Callback callback);
    void changeTransactionCategory(qint64 id,std::optional<qint64> categoryId,QObject* context,Callback callback);
    void listGoals(QObject* context,Callback callback);
    void createGoal(const GoalDraft& draft,QObject* context,Callback callback);
    void updateGoal(qint64 id,qint64 targetCents,const QDate& targetDate,std::optional<qint64> savedCents,QObject* context,Callback callback);
    void getStudentHub(QObject* context,Callback callback);
    void saveStudentHub(const QJsonArray& years,qint64 revision,QObject* context,Callback callback);
    void saveStudentHubDetailed(const QJsonArray& years,qint64 revision,QObject* context,DetailedCallback callback);
    void listDebts(int limit,int offset,QObject* context,Callback callback);
    void createDebt(const DebtDraft& draft,QObject* context,Callback callback);
    void deleteDebt(qint64 id,QObject* context,Callback callback);
    void getAvatar(QObject* context,Callback callback);
    void setAvatar(const AvatarDraft& draft,QObject* context,Callback callback);
    void deleteAvatar(QObject* context,Callback callback);
    QString email() const {return email_;}
    bool authenticated() const {return !token_.isEmpty();}
    QString username() const {return username_;}
    QString role() const {return role_;}
    QString baseUrl() const {return base_.toString();}
signals:
    void sessionChanged();
    void dataChanged();
    void debtsChanged();
private:
    QNetworkAccessManager network_;
    QUrl base_;
    QByteArray token_;
    QString username_,role_,email_;
    unsigned generation_=0;
};
