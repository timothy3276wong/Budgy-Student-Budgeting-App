
#ifndef STUDENTHUB_H
#define STUDENTHUB_H

#include "../components/QtIncludes.h"
#include <QJsonArray>

class StudentHub : public QWidget{
    Q_OBJECT

public:
    explicit StudentHub(QWidget *parent = nullptr);
    void publishFinances();
private slots:
    void reloadFromServer();
    void saveToServer();

signals:
    void financesChanged(
        double totalCredits,
        double tuitionAndFees,
        double totalFunding,
        double remainingGap
    );

private:
    struct Course {
        QString code;
        QString name;
        QString credits;
        QString tuition;
    };

    struct Entry {
        QString name;
        QString amount;
    };

    struct Semester {
        QString name;
        QVector<Course> courses;
        QVector<Entry> fees;
        QVector<Entry> funding;
        QString flatTuition;
        QString universityBalance;
    };

    struct AcademicYear {
        int startYear;
        QVector<Semester> semesters;
    };

    QJsonArray encodeYears() const;
    void decodeYears(const QJsonArray& years);
    QLabel* backendStatus = nullptr;
    QPushButton* saveButton = nullptr;
    QPushButton* reloadButton = nullptr;
    QWidget* editor = nullptr;
    qint64 revision = 0;
    unsigned epoch = 0;
    bool loaded = false;
    bool busy = false;
    QJsonArray savedYears;
    QVector<AcademicYear> academicYears;

    int selectedYear = -1;
    int selectedSemester = -1;

    QVBoxLayout *contentLayout = nullptr;

    void render();
    void clearContent();

    void addYear();
    void removeYear();

    void addSemester();
    void removeSemester();

    AcademicYear *currentYear();
    Semester *currentSemester();

    QWidget *createTableSection(
        const QString &title,
        const QString &description,
        const QStringList &headers,
        const QString &type
    );

    QWidget *createSummaryCard(
        const QString &title,
        const QString &value
    );

    void updateSummary();

    QLabel *creditsValue = nullptr;
    QLabel *expensesValue = nullptr;
    QLabel *fundingValue = nullptr;
    QLabel *remainingValue = nullptr;

    static QString formatMoney(double amount);
    static bool parseAmount(
        const QString &text,
        double &amount
    );
};

#endif
