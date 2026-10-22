
#include "BudgetGoals.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QFrame>
#include <QPainter>
#include <QPaintEvent>
#include <QDate>
#include <QLocale>
#include <QtGlobal>

// Draws the coloured monthly budget bar
class MonthlyBudgetBar : public QWidget
{
public:
    explicit MonthlyBudgetBar(
        const QVector<BudgetCategory> &categories,
        double monthlyBudget,
        QWidget *parent = nullptr
    )
        : QWidget(parent),
          categories(categories),
          monthlyBudget(monthlyBudget)
    {
        setFixedHeight(24);
        setMinimumWidth(200);
    }

protected:
    void paintEvent(QPaintEvent *event) override
    {
        Q_UNUSED(event);

        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);

        double total = 0.0;

        for (const BudgetCategory &category : categories) {
            total += category.budget;
        }

        double barTotal = qMax(monthlyBudget, total);

        if (barTotal <= 0.0) {
            return;
        }

        // Background represents unused budget
        painter.fillRect(rect(), QColor("#ece6f0"));

        double x = 0.0;

        for (const BudgetCategory &category : categories) {
            double segmentWidth =
                (category.budget / barTotal) * width();

            QRectF segment(x, 0, segmentWidth, height());

            painter.fillRect(segment, QColor(category.color));

            x += segmentWidth;
        }
    }

private:
    QVector<BudgetCategory> categories;
    double monthlyBudget;
};

// Budget & Goals page
BudgetGoals::BudgetGoals(QWidget *parent)
    : QWidget(parent)
{
    setObjectName("budgetGoalsPage");

    loadSampleCategories();
    setupUI();
}

// Original React sample data
void BudgetGoals::loadSampleCategories()
{
    categories = {
        {1, "Housing/Rent", 800.0, "blue"},
        {2, "Groceries", 300.0, "green"},
        {3, "Utilities", 150.0, "orange"},
        {4, "Personal", 200.0, "purple"}
    };
}

// Matches the calculation in BudgetGoals.jsx
double BudgetGoals::calculateTotalSpent() const
{
    double total = 0.0;

    for (const BudgetCategory &category : categories) {
        total += category.budget;
    }

    return total;
}

// Format money with two decimal places
QString BudgetGoals::formatCurrency(double amount) const
{
    QLocale locale(QLocale::English, QLocale::UnitedStates);

    return "$" + locale.toString(amount, 'f', 2);
}

// Build the page interface
void BudgetGoals::setupUI()
{
    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(20, 20, 20, 20);
    mainLayout->setSpacing(20);

    // Limit content width like React's max-width: 760px
    QWidget *content = new QWidget(this);
    content->setObjectName("bgContent");
    content->setMaximumWidth(760);

    QVBoxLayout *contentLayout = new QVBoxLayout(content);
    contentLayout->setContentsMargins(0, 0, 0, 0);
    contentLayout->setSpacing(20);

    // Current month and action buttons
    QHBoxLayout *topRow = new QHBoxLayout();
    topRow->setSpacing(12);

    QDate today = QDate::currentDate();

    QLabel *monthLabel = new QLabel(
        QLocale(QLocale::English, QLocale::UnitedStates)
            .monthName(today.month()),
        content
    );

    monthLabel->setObjectName("bgMonth");
    topRow->addWidget(monthLabel);
    topRow->addStretch();

    QPushButton *pastMonths = new QPushButton("Past Months", content);
    pastMonths->setObjectName("bgLightButton");
    pastMonths->setEnabled(false);
    pastMonths->setToolTip("Coming soon");

    QPushButton *addCategory = new QPushButton("Add Category", content);
    addCategory->setObjectName("bgButton");
    addCategory->setEnabled(false);
    addCategory->setToolTip("Coming soon");

    QPushButton *editBudget = new QPushButton("Edit Budget", content);
    editBudget->setObjectName("bgButton");
    editBudget->setEnabled(false);
    editBudget->setToolTip("Coming soon");

    topRow->addWidget(pastMonths);
    topRow->addWidget(addCategory);
    topRow->addWidget(editBudget);

    contentLayout->addLayout(topRow);

    // Monthly Budget Overview card
    QFrame *chartCard = new QFrame(content);
    chartCard->setObjectName("bgChart");

    QVBoxLayout *chartLayout = new QVBoxLayout(chartCard);
    chartLayout->setContentsMargins(20, 20, 20, 20);
    chartLayout->setSpacing(16);

    QLabel *cardTitle = new QLabel(
        "Monthly Budget Overview", chartCard
    );
    cardTitle->setObjectName("bgCardTitle");
    chartLayout->addWidget(cardTitle);

    // Spending summary
    QHBoxLayout *overviewRow = new QHBoxLayout();

    QLabel *spendingLabel = new QLabel(
        "Total Spending", chartCard
    );
    spendingLabel->setObjectName("bgLabel");

    QLabel *totalLabel = new QLabel(
        formatCurrency(calculateTotalSpent())
        + " / "
        + formatCurrency(monthlyBudget),
        chartCard
    );
    totalLabel->setObjectName("bgTotal");

    overviewRow->addWidget(spendingLabel);
    overviewRow->addStretch();
    overviewRow->addWidget(totalLabel);

    chartLayout->addLayout(overviewRow);

    // Stacked coloured budget bar
    MonthlyBudgetBar *budgetBar = new MonthlyBudgetBar(
        categories,
        monthlyBudget,
        chartCard
    );

    chartLayout->addWidget(budgetBar);

    // Month date labels
    QHBoxLayout *datesLayout = new QHBoxLayout();

    QString shortMonth =
        QLocale(QLocale::English, QLocale::UnitedStates)
            .monthName(today.month(), QLocale::ShortFormat);

    QDate lastDay(today.year(), today.month(), 1);
    lastDay = lastDay.addMonths(1).addDays(-1);

    QLabel *startLabel = new QLabel(
        shortMonth + " 1", chartCard
    );

    QLabel *todayLabel = new QLabel(
        QString("Today (%1 %2)")
            .arg(shortMonth)
            .arg(today.day()),
        chartCard
    );

    QLabel *endLabel = new QLabel(
        QString("%1 %2")
            .arg(shortMonth)
            .arg(lastDay.day()),
        chartCard
    );

    for (QLabel *label : {startLabel, todayLabel, endLabel}) {
        label->setObjectName("bgDate");
    }

    datesLayout->addWidget(startLabel);
    datesLayout->addStretch();
    datesLayout->addWidget(todayLabel);
    datesLayout->addStretch();
    datesLayout->addWidget(endLabel);

    chartLayout->addLayout(datesLayout);

    contentLayout->addWidget(chartCard);

    mainLayout->addWidget(content, 0, Qt::AlignLeft | Qt::AlignTop);
    mainLayout->addStretch();
}
