
#ifndef STUDENTHUB_H
#define STUDENTHUB_H

#include "../components/QtIncludes.h"

class StudentHub : public QWidget{
    Q_OBJECT

public:
    explicit StudentHub(QWidget *parent = nullptr);
    void publishFinances();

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
