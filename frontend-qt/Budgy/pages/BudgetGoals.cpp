#include "../network/ApiClient.h"
#include <QJsonArray>
#include <QJsonObject>
#include <QInputDialog>
#include <QMessageBox>
#include <QShowEvent>
#include <cmath>
#include "BudgetGoals.h"
#include "../components/QtIncludes.h"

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

    month=QDate::currentDate().toString("yyyy-MM");
    connect(ApiClient::instance(),&ApiClient::sessionChanged,this,[this] {
        categories.clear();monthlyBudget=0;loaded=false;backendMessage="Signed out";rebuild();
        if(ApiClient::instance()->authenticated()) reloadFromServer();
    });
    connect(ApiClient::instance(),&ApiClient::dataChanged,this,&BudgetGoals::reloadFromServer);
    setupUI();
}

void BudgetGoals::showEvent(QShowEvent *event) {
    QWidget::showEvent(event);if(ApiClient::instance()->authenticated()) reloadFromServer();
}
void BudgetGoals::rebuild() {
    if(auto* old=layout()) {
        while(auto* item=old->takeAt(0)) {if(item->widget()) delete item->widget();delete item;}
        delete old;
    }
    setupUI();
}
void BudgetGoals::reloadFromServer() {
    if(!ApiClient::instance()->authenticated()) return;
    const auto requestedMonth=month;
    ApiClient::instance()->getFinance(month,this,[this,requestedMonth](const QJsonValue& value,const QString& error) {
        if(month!=requestedMonth) return;
        loaded=error.isEmpty();categories.clear();monthlyBudget=0;
        if(!loaded) {backendMessage=error;rebuild();return;}
        const auto obj=value.toObject();monthlyBudget=obj["budget_cents"].toInteger()/100.0;
        backendMessage=obj["budget_configured"].toBool() ? "Live monthly budget" : "No monthly budget set. Use Edit Budget.";
        for(const auto& entry:obj["categories"].toArray()) {
            auto row=entry.toObject();categories.push_back({row["id"].toInteger(),row["name"].toString(),row["spent_cents"].toInteger()/100.0,row["limit_cents"].toInteger()/100.0,"#6b7cf6"});
        }
        categories.push_back({0,"Uncategorized",obj["uncategorized_cents"].toInteger()/100.0,0,"#999999"});
        rebuild();
    });
}
void BudgetGoals::addCategory() {
    bool ok=false;auto name=QInputDialog::getText(this,"Add Category","Category name",QLineEdit::Normal,{},&ok).trimmed();
    if(!ok) return;
    ApiClient::instance()->request("POST","api/categories",{{"name",name}},this,[this](const QJsonValue&,const QString& error) {
        if(!error.isEmpty()) QMessageBox::warning(this,"Category not saved",error);
    });
}
void BudgetGoals::editBudget() {
    QStringList choices{"Monthly total"};for(const auto& c:categories) if(c.id) choices<<"Category: "+c.name;
    bool ok=false;auto choice=QInputDialog::getItem(this,"Edit Budget","Budget for "+month,choices,0,false,&ok);if(!ok) return;
    qint64 id=0;double current=monthlyBudget;
    for(const auto& c:categories) if(choice=="Category: "+c.name) {id=c.id;current=c.limit;}
    double amount=QInputDialog::getDouble(this,"Edit Budget","Limit ($)",current,0,1000000000,2,&ok);if(!ok) return;
    ApiClient::instance()->request("PUT","api/finance",{{"month",month},{"limit_cents",qint64(std::llround(amount*100))},{"category_id",id ? QJsonValue(id) : QJsonValue(QJsonValue::Null)}},this,
        [this](const QJsonValue&,const QString& error) {if(!error.isEmpty()) QMessageBox::warning(this,"Budget not saved",error);});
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
    auto* status=new QLabel(backendMessage,this);status->setObjectName("budgetBackendStatus");status->setWordWrap(true);mainLayout->addWidget(status);

    // Limit content width like React's max-width: 760px
    QWidget *content = new QWidget(this);
    content->setObjectName("bgContent");


    QVBoxLayout *contentLayout = new QVBoxLayout(content);
    contentLayout->setContentsMargins(0, 0, 0, 0);
    contentLayout->setSpacing(20);

    // Current month and action buttons
    QHBoxLayout *topRow = new QHBoxLayout();
    topRow->setSpacing(12);

    QDate today = QDate::fromString(month+"-01",Qt::ISODate);

    QLabel *monthLabel = new QLabel(
        QLocale(QLocale::English, QLocale::UnitedStates)
            .monthName(today.month()),
        content
    );

    monthLabel->setText(month);
    monthLabel->setObjectName("bgMonth");
    topRow->addWidget(monthLabel);
    topRow->addStretch();

    QPushButton *pastMonths = new QPushButton("Past Months", content);
    pastMonths->setObjectName("bgLightButton");
    connect(pastMonths,&QPushButton::clicked,this,[this] {
        bool ok=false;auto selected=QInputDialog::getText(this,"Select month","YYYY-MM",QLineEdit::Normal,month,&ok);
        if(ok && QDate::fromString(selected+"-01",Qt::ISODate).isValid()) {month=selected;reloadFromServer();}
    });

    QPushButton *addCategory = new QPushButton("Add Category", content);
    addCategory->setObjectName("bgButton");
    addCategory->setEnabled(loaded);
    connect(addCategory,&QPushButton::clicked,this,&BudgetGoals::addCategory);

    QPushButton *editBudget = new QPushButton("Edit Budget", content);
    editBudget->setObjectName("bgButton");
    editBudget->setEnabled(loaded);
    connect(editBudget,&QPushButton::clicked,this,&BudgetGoals::editBudget);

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
        QString("Month (%1 %2)")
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
