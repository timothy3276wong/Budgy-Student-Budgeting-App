#include "../network/ApiClient.h"
#include <QJsonArray>
#include <QJsonObject>
#include <QShowEvent>
#include <QScrollArea>
#include <QInputDialog>
#include <QDateEdit>
#include <QDateTime>
#include <QComboBox>
#include <QVariant>
#include <cmath>
#include <cstring>
#include "BudgetGoals.h"

#include <QPainterPath>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QLabel>
#include <QPushButton>
#include <QFrame>
#include <QPainter>
#include <QPaintEvent>
#include <QDate>
#include <QLocale>
#include <QtGlobal>
#include <QDialog>
#include <QDialogButtonBox>
#include <QLineEdit>
#include <QDoubleSpinBox>
#include <QMessageBox>
#include <QStringList>

// Colours handed out to new categories, in order
static const QStringList kCategoryColors = {
    "#6b7cf6", "#ff6fae", "#fdab5c", "#e46ef5", "#34c38f", "#38bdf8"
};

// A "$0.00" number box used in the pop-up forms
static QDoubleSpinBox *createMoneyInput(double value, QWidget *parent)
{
    auto *input = new QDoubleSpinBox(parent);
    input->setRange(0.0, 1000000000.0);   // no negative amounts
    input->setDecimals(2);
    input->setPrefix("$");
    input->setValue(value);
    return input;
}

// ---------------------------------------------------------------
// Draws the coloured monthly budget bar
// ---------------------------------------------------------------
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

// ---------------------------------------------------------------
// Draws one category's progress bar (spent vs. limit)
// ---------------------------------------------------------------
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

// ---------------------------------------------------------------
// Budget & Goals page
// ---------------------------------------------------------------
BudgetGoals::BudgetGoals(QWidget *parent)
    : QWidget(parent)
{
    setObjectName("budgetGoalsPage");
    setAttribute(Qt::WA_StyledBackground, true);
    month=QDate::currentDate().toString("yyyy-MM");
    connect(ApiClient::instance(),&ApiClient::sessionChanged,this,[this]{
        categories.clear();goals.clear();monthlyBudget=0;loaded=false;backendMessage="Signed out";refreshUI();
        if(ApiClient::instance()->authenticated()){reloadFromServer();reloadGoals();}
    });
    connect(ApiClient::instance(),&ApiClient::dataChanged,this,[this]{reloadFromServer();reloadGoals();});
    setupUI();
}

void BudgetGoals::showEvent(QShowEvent* event){QWidget::showEvent(event);if(ApiClient::instance()->authenticated()){reloadFromServer();reloadGoals();}}
void BudgetGoals::reloadFromServer(){
    if(!ApiClient::instance()->authenticated())return;
    const auto requested=month;
    ApiClient::instance()->getFinance(month,this,[this,requested](const QJsonValue& value,const QString& error){
        if(requested!=month)return;
        loaded=error.isEmpty();categories.clear();monthlyBudget=0;
        if(!loaded){backendMessage=error;refreshUI();return;}
        const auto obj=value.toObject();monthlyBudget=obj["budget_cents"].toInteger()/100.0;
        backendMessage=obj["budget_configured"].toBool() ? "Live monthly budget" : "No monthly budget set. Use Edit Budget.";
        for(const auto& item:obj["categories"].toArray()){
            auto row=item.toObject();categories.push_back({row["id"].toInteger(),row["name"].toString(),row["spent_cents"].toInteger()/100.0,row["limit_cents"].toInteger()/100.0,kCategoryColors[categories.size()%kCategoryColors.size()]});
        }
        categories.push_back({0,"Uncategorized",obj["uncategorized_cents"].toInteger()/100.0,0,"#999999"});refreshUI();
    });
}
void BudgetGoals::reloadGoals(){
    if(!ApiClient::instance()->authenticated())return;
    ApiClient::instance()->listGoals(this,[this](const QJsonValue& value,const QString& error){
        if(!error.isEmpty()){backendMessage=error;refreshUI();return;}
        goals.clear();for(const auto& entry:value.toArray()){
            const auto row=entry.toObject();Goal goal{};goal.id=row["id"].toInteger();goal.Goal_Type=row["type"].toInt();
            goal.targ_amount=row["target_cents"].toInteger()/100.0;goal.curr_amount=row["current_cents"].toInteger()/100.0;
            goal.cat_id=row["category_id"].isNull() ? -1 : row["category_id"].toInteger();goal.Goal_Stat=row["status"].toInt();
            const auto start=row["start_date"].toString().toLatin1(),end=row["target_date"].toString().toLatin1();
            if(start.size()!=10 || end.size()!=10)continue;
            std::memcpy(goal.start_date,start.constData(),10);std::memcpy(goal.targ_date,end.constData(),10);goals.push_back(goal);
        }refreshUI();
    });
}

double BudgetGoals::calculateTotalSpent() const
{
    double total = 0.0;
    for (const BudgetCategory &category : categories)
        total += category.budget;
    return total;
}

// 1450 -> "$1,450.00"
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

// Creates the outer layout once, then draws the page
void BudgetGoals::setupUI()
{
    mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(20, 20, 20, 20);
    mainLayout->setSpacing(20);
    scrollArea=new QScrollArea(this);scrollArea->setWidgetResizable(true);mainLayout->addWidget(scrollArea);


    refreshUI();
}

// Draws (or redraws) everything on the page from the current data
void BudgetGoals::refreshUI()
{
    // Remove the old version of the page, if there is one
    if (content) {
        scrollArea->takeWidget();content->hide();
        content->deleteLater();
    }

    content = new QWidget(this);
    content->setObjectName("bgContent");

    QVBoxLayout *contentLayout = new QVBoxLayout(content);
    contentLayout->setContentsMargins(0, 0, 0, 0);
    contentLayout->setSpacing(20);
    auto* status=new QLabel(backendMessage,content);status->setObjectName("budgetBackendStatus");status->setWordWrap(true);contentLayout->addWidget(status);

    // ---------- Month + buttons ----------
    QHBoxLayout *topRow = new QHBoxLayout();
    topRow->setSpacing(12);

    QDate today = QDate::fromString(month+"-01",Qt::ISODate);


    QLabel *monthLabel = new QLabel(month, content);
    monthLabel->setObjectName("bgMonth");
    topRow->addWidget(monthLabel);
    topRow->addStretch();

    QPushButton *pastMonths = new QPushButton("Past Months", content);
    pastMonths->setObjectName("bgButton");
    connect(pastMonths,&QPushButton::clicked,this,[this]{bool ok=false;auto chosen=QInputDialog::getText(this,"Month","YYYY-MM",QLineEdit::Normal,month,&ok);if(ok && QDate::fromString(chosen+"-01",Qt::ISODate).isValid()){month=chosen;reloadFromServer();}});

    QPushButton *addCategory = new QPushButton("Add Category", content);
    addCategory->setObjectName("bgButton");
    addCategory->setCursor(Qt::PointingHandCursor);
    addCategory->setEnabled(loaded);
    connect(addCategory, &QPushButton::clicked, this, &BudgetGoals::openAddCategoryDialog);

    QPushButton *editBudget = new QPushButton("Edit Budget", content);
    editBudget->setObjectName("bgButton");
    editBudget->setCursor(Qt::PointingHandCursor);
    editBudget->setEnabled(loaded);
    connect(editBudget, &QPushButton::clicked, this, &BudgetGoals::openEditBudgetDialog);

    auto* addGoal=new QPushButton("Add Goal",content);addGoal->setObjectName("bgButton");addGoal->setEnabled(loaded);
    connect(addGoal,&QPushButton::clicked,this,&BudgetGoals::addGoal);
    topRow->addWidget(addGoal);
    topRow->addWidget(pastMonths);
    topRow->addWidget(addCategory);
    topRow->addWidget(editBudget);
    contentLayout->addLayout(topRow);

    // ---------- Monthly Overview card ----------
    QFrame *chartCard = new QFrame(content);
    chartCard->setObjectName("bgChart");

    QVBoxLayout *chartLayout = new QVBoxLayout(chartCard);
    chartLayout->setContentsMargins(20, 20, 20, 20);
    chartLayout->setSpacing(16);

    QLabel *cardTitle = new QLabel("Monthly Overview", chartCard);
    cardTitle->setObjectName("bgCardTitle");
    chartLayout->addWidget(cardTitle);

    // Totals on the left, badge on the right
    QHBoxLayout *overviewRow = new QHBoxLayout();

    QVBoxLayout *totalsColumn = new QVBoxLayout();
    totalsColumn->setSpacing(4);

    QLabel *spendingLabel = new QLabel("Total Spent", chartCard);
    spendingLabel->setObjectName("bgLabel");

    double totalSpent = calculateTotalSpent();

    QLabel *totalLabel = new QLabel(
        formatCurrency(totalSpent) + " / " + formatCurrency(monthlyBudget), chartCard);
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

    // Stacked coloured bar
    chartLayout->addWidget(new MonthlyBudgetBar(categories, monthlyBudget, chartCard));

    // Dates under the bar
    QHBoxLayout *datesLayout = new QHBoxLayout();
    QLocale english(QLocale::English,QLocale::UnitedStates);
    QString shortMonth = english.monthName(today.month(), QLocale::ShortFormat);

    QLabel *startLabel = new QLabel(shortMonth + " 1", chartCard);
    QLabel *todayLabel = new QLabel(
        QString("Today (%1 %2)").arg(shortMonth).arg(today.day()), chartCard);
    QLabel *endLabel = new QLabel(
        QString("%1 %2").arg(shortMonth).arg(today.daysInMonth()), chartCard);

    for (QLabel *label : {startLabel, todayLabel, endLabel})
        label->setObjectName("bgDate");

    datesLayout->addWidget(startLabel);
    datesLayout->addStretch();
    datesLayout->addWidget(todayLabel);
    datesLayout->addStretch();
    datesLayout->addWidget(endLabel);
    chartLayout->addLayout(datesLayout);

    contentLayout->addWidget(chartCard);

    // ---------- Spending Categories card ----------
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
    auto* goalsCard=new QFrame(content);goalsCard->setObjectName("bgChart");
    auto* goalSection=new QVBoxLayout(goalsCard);goalSection->addWidget(new QLabel("Financial Goals",goalsCard));
    auto* goalRows=new QWidget(goalsCard);goalsListLayout=new QVBoxLayout(goalRows);goalSection->addWidget(goalRows);
    displayGoals(goalsListLayout);contentLayout->addWidget(goalsCard);

    // Put the new page above the stretch
    scrollArea->setWidget(content);content->setAutoFillBackground(false);scrollArea->viewport()->setAutoFillBackground(false);
}

// ---------------------------------------------------------------
// "Add Category" pop-up
// ---------------------------------------------------------------
void BudgetGoals::openAddCategoryDialog()
{
    QDialog dialog(this);
    dialog.setWindowTitle("Add Category");
    dialog.setMinimumWidth(320);

    QFormLayout *form = new QFormLayout(&dialog);

    QLineEdit *nameInput = new QLineEdit(&dialog);
    nameInput->setPlaceholderText("e.g. Transportation");

    QDoubleSpinBox *limitInput = createMoneyInput(100.0, &dialog);
    QDoubleSpinBox *spentInput = createMoneyInput(0.0, &dialog);

    form->addRow("Category name", nameInput);
    form->addRow("Monthly limit", limitInput);
    form->addRow("Existing spending (adds a transaction)", spentInput);
    nameInput->setObjectName("newCategoryName");limitInput->setObjectName("newCategoryLimit");spentInput->setObjectName("newCategorySpent");

    QDialogButtonBox *buttons = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    buttons->button(QDialogButtonBox::Ok)->setText("Add");
    form->addRow(buttons);

    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&]() {
        // Friendly checks before closing (usability user story)
        if (nameInput->text().trimmed().isEmpty()) {
            QMessageBox::warning(&dialog, "Missing name",
                                 "Give your category a name, like \"Transportation\".");
            return;
        }
        if (limitInput->value() <= 0.0) {
            QMessageBox::warning(&dialog, "Invalid limit",
                                 "The monthly limit should be more than $0.");
            return;
        }
        dialog.accept();
    });

    if (dialog.exec() != QDialog::Accepted)
        return;

    const auto date=month==QDate::currentDate().toString("yyyy-MM") ? QDate::currentDate() : QDate::fromString(month+"-01",Qt::ISODate);
    ApiClient::instance()->createCategory({nameInput->text().trimmed(),month,qint64(std::llround(limitInput->value()*100)),qint64(std::llround(spentInput->value()*100)),date},this,
        [this](const QJsonValue&,const QString& error){if(!error.isEmpty())QMessageBox::warning(this,"Category not saved",error);});
}

// ---------------------------------------------------------------
// "Edit Budget" pop-up: monthly budget + each category's limit
// ---------------------------------------------------------------
void BudgetGoals::openEditBudgetDialog()
{
    QDialog dialog(this);
    dialog.setWindowTitle("Edit Budget");
    dialog.setMinimumWidth(320);

    QFormLayout *form = new QFormLayout(&dialog);

    QDoubleSpinBox *budgetInput = createMoneyInput(monthlyBudget, &dialog);
    budgetInput->setObjectName("monthlyBudgetInput");
    form->addRow("Monthly budget", budgetInput);

    QVector<QDoubleSpinBox *> limitInputs;
    for (const BudgetCategory &c : categories) {
        if(!c.id)continue;
        QDoubleSpinBox *input = createMoneyInput(c.limit, &dialog);
        form->addRow(c.name + " limit", input);
        limitInputs.append(input);
    }

    QDialogButtonBox *buttons = new QDialogButtonBox(
        QDialogButtonBox::Save | QDialogButtonBox::Cancel, &dialog);
    form->addRow(buttons);

    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&]() {
        if (budgetInput->value() <= 0.0) {
            QMessageBox::warning(&dialog, "Invalid budget",
                                 "Your monthly budget should be more than $0.");
            return;
        }
        dialog.accept();
    });

    if (dialog.exec() != QDialog::Accepted)
        return;

    QVector<BudgetLimit> limits;int index=0;
    for(const auto& category:categories)if(category.id)limits.append({category.id,qint64(std::llround(limitInputs[index++]->value()*100))});
    ApiClient::instance()->setBudgets(month,qint64(std::llround(budgetInput->value()*100)),limits,this,
        [this](const QJsonValue&,const QString& error){if(!error.isEmpty())QMessageBox::warning(this,"Budget not saved",error);});
}

void BudgetGoals::addGoal()
{
    QDialog dialog(this);
    dialog.setWindowTitle("Create Financial Goal");
    dialog.setMinimumWidth(350);

    QFormLayout *form = new QFormLayout(&dialog);

    // Goal type
    QComboBox *typeBox = new QComboBox(&dialog);

    typeBox->addItem("Save", SAVE_AMOUNT);
    typeBox->addItem("Limit Spending for a Category", CAT_LIM);
    typeBox->addItem("Limit Total Spending", GEN_LIM);

    // Target amount
    QDoubleSpinBox *amountBox = new QDoubleSpinBox(&dialog);
    amountBox->setRange(0.01, 9999999999.99);
    amountBox->setDecimals(2);
    amountBox->setPrefix("$");
    amountBox->setValue(500.0);

    // Category selection
    QComboBox *categoryBox = new QComboBox(&dialog);

    for (const BudgetCategory &category : categories) {
        if(!category.id)continue;
        categoryBox->addItem(
            category.name,
            category.id
        );
    }

    // Deadline
    QDateEdit *dateBox = new QDateEdit(&dialog);
    dateBox->setCalendarPopup(true);
    dateBox->setMinimumDate(QDateTime::currentDateTimeUtc().date().addDays(1));
    dateBox->setDate(QDate::currentDate().addMonths(1));

    typeBox->setObjectName("newGoalType");amountBox->setObjectName("newGoalAmount");dateBox->setObjectName("newGoalDate");categoryBox->setObjectName("newGoalCategory");
    form->addRow("Goal type:", typeBox);
    form->addRow("Target amount:", amountBox);
    form->addRow("Category:", categoryBox);
    form->addRow("Deadline:", dateBox);

    // Only show category selection for CAT_LIM
    categoryBox->setEnabled(typeBox->currentData().toInt() == CAT_LIM);

    connect(
        typeBox,
        QOverload<int>::of(&QComboBox::currentIndexChanged),
        &dialog,
        [typeBox, categoryBox](int) {
            categoryBox->setEnabled(
                typeBox->currentData().toInt() == CAT_LIM
            );
        }
    );

    // Dialog buttons
    QDialogButtonBox *buttons = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel,
        &dialog
    );

    buttons->button(QDialogButtonBox::Ok)->setText("Create Goal");

    form->addRow(buttons);

    connect(
        buttons,
        &QDialogButtonBox::accepted,
        &dialog,
        &QDialog::accept
    );

    connect(
        buttons,
        &QDialogButtonBox::rejected,
        &dialog,
        &QDialog::reject
    );

    if (dialog.exec() != QDialog::Accepted)
        return;

    // Read the selected information
    Goal_Type type = static_cast<Goal_Type>(
        typeBox->currentData().toInt()
    );

    double amount = amountBox->value();

    qint64 categoryId = (type == CAT_LIM)
        ? categoryBox->currentData().toLongLong()
        : -1;


    ApiClient::instance()->createGoal({static_cast<int>(type),qint64(std::llround(amount*100)),dateBox->date(),type==CAT_LIM ? std::optional<qint64>(categoryId) : std::nullopt},this,
        [this](const QJsonValue&,const QString& error){if(!error.isEmpty())QMessageBox::warning(this,"Goal not saved",error);});
}

QString BudgetGoals::goalTitle(const Goal &goal) const
{
    if (goal.Goal_Type == SAVE_AMOUNT)
        return "Savings Goal";

    if (goal.Goal_Type == CAT_LIM) {
        QString categoryName = "Category";
        for (const BudgetCategory &category : categories) {
            if (category.id == goal.cat_id) {
                categoryName = category.name;
                break;
            }
        }
        return categoryName + " Spending Limit";
    }

    return "Total Spending Limit";
}

// Redraws every goal card inside `layout` (the layout inside the scroll area)
void BudgetGoals::displayGoals(QVBoxLayout *layout)
{
    if (layout == nullptr)
        return;

    QWidget *container = layout->parentWidget();

    // 1. Remove the old cards (and the old stretch at the bottom).
    //    hide() makes them vanish immediately; deleteLater() frees them safely
    //    once the current button click has finished.
    while (QLayoutItem *item = layout->takeAt(0)) {
        if (QWidget *widget = item->widget()) {
            widget->hide();
            widget->deleteLater();
        }
        delete item;
    }

    // 2. Nothing to show yet
    if (goals.isEmpty()) {
        QLabel *empty = new QLabel("No goals yet. Press \"Add Goal\" to create one.", container);
        empty->setWordWrap(true);
        layout->addWidget(empty);
    }

    // 3. One card per goal. We loop with an index (i) so the Edit button knows
    //    WHICH goal in the list it belongs to.
    for (int i = 0; i < goals.size(); ++i) {
        const Goal &goal = goals[i];
        const bool saving = (goal.Goal_Type == SAVE_AMOUNT);

        // --- Work out the status words and colours ---
        Goal_Stat status = static_cast<Goal_Stat>(goal.Goal_Stat);
        const bool overLimit = (!saving && goal.curr_amount > goal.targ_amount);
        if (overLimit)
            status = Lacking;               // over a spending limit is always red

        QString statusText, pillBackground, pillTextColor, barColor;
        switch (status) {
        case Exceeding:
            statusText = "Ahead of schedule";
            pillBackground = "#d9f7de"; pillTextColor = "#14612a"; barColor = "#3fbf5f";   // green
            break;
        case Meeting:
            statusText = "On track";
            pillBackground = "#e6ebff"; pillTextColor = "#2a3a9c"; barColor = "#5b6cff";   // blue
            break;
        case Lacking:
            statusText = overLimit ? "Over limit" : "Needs attention";
            pillBackground = "#ffe1e1"; pillTextColor = "#8f1f1f"; barColor = "#e5484d";   // red
            break;
        }

        // --- The card itself ---
        QFrame *goalCard = new QFrame(container);
        goalCard->setObjectName("goalItem");
        // "QFrame#goalItem" targets ONLY this frame, so the border doesn't leak onto the labels inside.
        goalCard->setStyleSheet(
            "QFrame#goalItem { background: white; border: 1px solid #e3e3e8; border-radius: 8px; }");
        goalCard->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);

        QVBoxLayout *cardLayout = new QVBoxLayout(goalCard);
        cardLayout->setContentsMargins(16, 14, 16, 14);
        cardLayout->setSpacing(10);

        // Row 1: title (left) and status pill (right)
        QHBoxLayout *headRow = new QHBoxLayout();

        QLabel *titleLabel = new QLabel(goalTitle(goal), goalCard);
        titleLabel->setObjectName("bgCardTitle");
        titleLabel->setWordWrap(true);

        QLabel *statusLabel = new QLabel(statusText, goalCard);
        statusLabel->setStyleSheet(
            QString("background-color: %1; color: %2; border-radius: 10px;"
                    " padding: 3px 10px; font-size: 12px;")
                .arg(pillBackground, pillTextColor));

        headRow->addWidget(titleLabel, 1);
        headRow->addWidget(statusLabel, 0, Qt::AlignTop);
        cardLayout->addLayout(headRow);

        // Row 2: progress bar (the same bar widget the category rows use)
        cardLayout->addWidget(new CategoryProgressBar(
            goal.curr_amount, goal.targ_amount, QColor(barColor), goalCard));

        // Row 3: "Saved $120.00 of $500.00" or "Spent $250.00 of $300.00"
        QString amountText = QString(saving ? "Saved " : "Spent ")
            + formatCurrency(goal.curr_amount)
            + " of "
            + formatCurrency(goal.targ_amount);
        cardLayout->addWidget(new QLabel(amountText, goalCard));

        // Row 4: target date (left) and Edit button (right)
        QString targetDate = QString::fromLatin1(goal.targ_date);
        QDate parsedDate = QDate::fromString(targetDate, "yyyy-MM-dd");
        if (parsedDate.isValid())
            targetDate = parsedDate.toString("MMM d, yyyy");

        QHBoxLayout *footRow = new QHBoxLayout();
        footRow->addWidget(new QLabel("Target date: " + targetDate, goalCard));
        footRow->addStretch();

        QPushButton *editButton = new QPushButton("Edit", goalCard);
        editButton->setObjectName("goalEditButton");editButton->setProperty("goalId",QVariant::fromValue<qlonglong>(goal.id));
        // The [this, i] part copies the number i into the click handler, so each
        // card's button remembers its own goal.
        connect(editButton, &QPushButton::clicked, this, [this, i]() {
            editGoal(i);
        });
        footRow->addWidget(editButton);
        cardLayout->addLayout(footRow);

        layout->addWidget(goalCard);
    }

    // 4. A stretch at the very bottom pushes the cards to the TOP. Without it, with
    //    only one or two goals, Qt spreads them out to fill the whole scroll area.
    layout->addStretch();

    // (No adjustSize() or activate() calls here: the scroll area handles sizing.)
}




// "Edit" was clicked on the goal at goals[index]
void BudgetGoals::editGoal(int index)
{
    if (index < 0 || index >= goals.size())
        return;

    // A reference (&): anything we change on `goal` changes the goal in the list.
    const Goal goal = goals[index];
    const bool saving = (goal.Goal_Type == SAVE_AMOUNT);

    QDialog dialog(this);
    dialog.setWindowTitle("Edit Goal");
    dialog.setMinimumWidth(350);

    QFormLayout *form = new QFormLayout(&dialog);

    // What kind of goal it is. Shown but not editable (to change the type, make a new goal).
    form->addRow("Goal:", new QLabel(goalTitle(goal), &dialog));

    // Target amount (savings target, or spending limit)
    QDoubleSpinBox *targetBox = new QDoubleSpinBox(&dialog);
    targetBox->setRange(0.01, 9999999999.99);          // can't be 0 or negative
    targetBox->setDecimals(2);
    targetBox->setPrefix("$");
    targetBox->setValue(goal.targ_amount);
    targetBox->setObjectName("editGoalTarget");
    form->addRow(saving ? "Savings target:" : "Spending limit:", targetBox);

    // "Saved so far": only for savings goals. (For spending goals the amount spent
    // comes from your transactions, so it isn't edited here.)
    QDoubleSpinBox *savedBox = nullptr;
    if (saving) {
        savedBox = new QDoubleSpinBox(&dialog);
        savedBox->setRange(0.0, 9999999999.99);
        savedBox->setDecimals(2);
        savedBox->setPrefix("$");
        savedBox->setValue(goal.curr_amount);
        savedBox->setObjectName("editGoalSaved");
        form->addRow("Saved so far:", savedBox);
    }

    // Deadline, with a pop-up calendar. Earliest choice: tomorrow.
    QDateEdit *dateBox = new QDateEdit(&dialog);
    dateBox->setCalendarPopup(true);
    dateBox->setMinimumDate(QDateTime::currentDateTimeUtc().date().addDays(1));
    QDate currentTarget = QDate::fromString(QString::fromLatin1(goal.targ_date), "yyyy-MM-dd");
    dateBox->setDate(currentTarget.isValid() ? currentTarget : QDate::currentDate().addMonths(1));
    form->addRow("Deadline:", dateBox);

    // Save / Cancel
    QDialogButtonBox *buttons = new QDialogButtonBox(
        QDialogButtonBox::Save | QDialogButtonBox::Cancel, &dialog);
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

    if (dialog.exec() != QDialog::Accepted)
        return;                                      // Cancel: change nothing

    std::optional<qint64> saved;
    if(savedBox)saved=qint64(std::llround(savedBox->value()*100));
    ApiClient::instance()->updateGoal(goal.id,qint64(std::llround(targetBox->value()*100)),dateBox->date(),saved,this,
        [this](const QJsonValue&,const QString& error){if(!error.isEmpty())QMessageBox::warning(this,"Goal not saved",error);});
}
