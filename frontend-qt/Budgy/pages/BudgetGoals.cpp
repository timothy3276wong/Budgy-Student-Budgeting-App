#include "BudgetGoals.h"
#include <QPainterPath>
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
        setFixedHeight(16);
        setMinimumWidth(200);
    }

protected:
    void paintEvent(QPaintEvent *event) override
    {
        Q_UNUSED(event);

        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);

        double total = 0.0;
        for (const BudgetCategory &category : categories)
            total += category.budget;

        double barTotal = qMax(monthlyBudget, total);
        if (barTotal <= 0.0)
            return;

        // Pill shape
        QPainterPath clip;
        clip.addRoundedRect(rect(), height() / 2.0, height() / 2.0);
        painter.setClipPath(clip);

        // Grey background = unused budget
        painter.fillRect(rect(), QColor("#eeeeee"));

        double x = 0.0;
        for (const BudgetCategory &category : categories) {
            double segmentWidth = (category.budget / barTotal) * width();
            painter.fillRect(QRectF(x, 0, segmentWidth, height()), QColor(category.color));
            x += segmentWidth;
        }
    }

private:
    QVector<BudgetCategory> categories;
    double monthlyBudget;
};

// Draws one category's progress bar (spent vs. limit)
class CategoryProgressBar : public QWidget
{
public:
    CategoryProgressBar(double spent, double limit, const QColor &color, QWidget *parent = nullptr)
        : QWidget(parent), spent(spent), limit(limit), color(color)
    {
        setFixedHeight(12);
        setMinimumWidth(200);
    }

protected:
    void paintEvent(QPaintEvent *event) override
    {
        Q_UNUSED(event);

        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);

        double radius = height() / 2.0;

        // Grey track
        painter.setBrush(QColor("#eeeeee"));
        painter.drawRoundedRect(rect(), radius, radius);

        if (limit <= 0.0)
            return;

        // Coloured fill, capped at 100%
        double fraction = qMin(spent / limit, 1.0);
        painter.setBrush(color);
        painter.drawRoundedRect(QRectF(0, 0, width() * fraction, height()), radius, radius);
    }

private:
    double spent;
    double limit;
    QColor color;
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
        // id, name, spent, limit, color
        {1, "Rent and Housing", 850.0, 850.0, "#6b7cf6"},
        {2, "Groceries",        250.0, 300.0, "#ff6fae"},
        {3, "Utilities",         30.0, 100.0, "#fdab5c"},
        {4, "Entertainment",    140.0, 100.0, "#e46ef5"}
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
// Builds one row in the Spending Categories card
QWidget *BudgetGoals::createCategoryRow(const BudgetCategory &category)
{
    QWidget *row = new QWidget();
    QVBoxLayout *layout = new QVBoxLayout(row);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);

    // Name (left) and amount (right)
    QHBoxLayout *header = new QHBoxLayout();

    QLabel *name = new QLabel(category.name, row);
    name->setObjectName("bgCategoryName");
    name->setStyleSheet(QString("color: %1;").arg(category.color));

    QLabel *amount = new QLabel(
        QString("%1<span style='font-size:11px; color:#999999;'> / %2</span>")
            .arg(formatCurrency(category.budget), formatCurrency(category.limit)),
        row
        );
    amount->setObjectName("bgCategoryAmount");

    header->addWidget(name);
    header->addStretch();
    header->addWidget(amount);
    layout->addLayout(header);

    // Progress bar
    layout->addWidget(new CategoryProgressBar(
        category.budget, category.limit, QColor(category.color), row));

    // "Over Budget By $X" note
    if (category.budget > category.limit) {
        QLabel *note = new QLabel(
            "Over Budget By " + formatCurrency(category.budget - category.limit), row);
        note->setObjectName("bgCategoryNote");
        note->setStyleSheet(QString("color: %1;").arg(category.color));
        note->setAlignment(Qt::AlignRight);
        layout->addWidget(note);
    }

    return row;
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

    QVBoxLayout *totalsColumn = new QVBoxLayout();
    totalsColumn->setSpacing(4);

    QLabel *spendingLabel = new QLabel("Total Spending", chartCard);
    spendingLabel->setObjectName("bgLabel");

    double totalSpent = calculateTotalSpent();

    QLabel *totalLabel = new QLabel(
        formatCurrency(totalSpent) + " / " + formatCurrency(monthlyBudget),
        chartCard
        );
    totalLabel->setObjectName("bgTotal");

    totalsColumn->addWidget(spendingLabel);
    totalsColumn->addWidget(totalLabel);

    double remainder = monthlyBudget - totalSpent;
    bool overBudget = remainder < 0;

    QLabel *badge = new QLabel(
        overBudget
            ? formatCurrency(-remainder) + " Over Budget"
            : formatCurrency(remainder) + " Remaining",
        chartCard
        );
    badge->setObjectName(overBudget ? "bgBadgeOver" : "bgBadge");

    overviewRow->addLayout(totalsColumn);
    overviewRow->addStretch();
    overviewRow->addWidget(badge, 0, Qt::AlignVCenter);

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
    // Spending Categories card
    QFrame *categoriesCard = new QFrame(content);
    categoriesCard->setObjectName("bgChart");   // same white card style

    QVBoxLayout *categoriesLayout = new QVBoxLayout(categoriesCard);
    categoriesLayout->setContentsMargins(20, 20, 20, 20);
    categoriesLayout->setSpacing(18);

    QLabel *categoriesTitle = new QLabel("Spending Categories", categoriesCard);
    categoriesTitle->setObjectName("bgCardTitle");
    categoriesLayout->addWidget(categoriesTitle);

    for (const BudgetCategory &category : categories)
        categoriesLayout->addWidget(createCategoryRow(category));

    contentLayout->addWidget(categoriesCard);

    mainLayout->addWidget(content);
    mainLayout->addStretch();
}
