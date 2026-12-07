#include "../network/ApiClient.h"
#include <QJsonArray>
#include <QJsonObject>
#include <QDate>
#include <QShowEvent>

#include "Dashboard.h"

#include "../components/QtIncludes.h"

namespace {

QLabel *makeLabel(const QString &text, const char *name){
    auto *label = new QLabel(text);
    label->setObjectName(name);
    return label;
}

QFrame *makeCard(){
    auto *card = new QFrame;
    card->setObjectName("dashCard");
    card->setSizePolicy(
        QSizePolicy::Expanding,
        QSizePolicy::Preferred
    );
    return card;
}

void clearLayout(QLayout *layout){
    while (QLayoutItem *item = layout->takeAt(0)) {
        if (item->widget())
            delete item->widget();

        if (item->layout())
            clearLayout(item->layout());

        delete item;
    }
}

// Custom donut chart using Qt Painter.
// No additional charting library required.
class BudgetDonut : public QWidget{
public:
    explicit BudgetDonut(QWidget *parent = nullptr): QWidget(parent){
        setMinimumSize(230, 230);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    }

    void setCategories(
        const QVector<Dashboard::CategorySpending> &items)

    {
        categories = items;
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override{
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);

        const qreal diameter = qMin(width(), height()) - 16.0;

        const QRectF bounds(
            (width() - diameter) / 2.0,
            (height() - diameter) / 2.0,
            diameter,
            diameter
        );

        double total = 0;

        for (const auto &category : categories) {
            total += qMax(0.0, category.amount);
        }

        painter.setPen(Qt::NoPen);

        if (total <= 0) {
            painter.setBrush(QColor("#E5E7EB"));
            painter.drawEllipse(bounds);
        } else {
            int start = 90 * 16;
            int consumed = 0;

            for (int i = 0; i < categories.size(); ++i) {
                const auto &category = categories[i];

                int span = (i == categories.size() - 1) ? (360 * 16 - consumed)
                    : qRound( qMax(0.0, category.amount)/ total * 360.0 * 16.0);

                span = qMax(0, span);

                painter.setBrush(QColor(category.color));
                painter.drawPie(bounds, start, -span);

                start -= span;
                consumed += span;
            }
        }

        painter.setBrush(Qt::white);

        const qreal inner = diameter * 0.78;

        painter.drawEllipse(QRectF((width() - inner) / 2.0, (height() - inner) / 2.0, inner, inner));
    }

private:
    QVector<Dashboard::CategorySpending> categories;
};

} // namespace

Dashboard::Dashboard(QWidget *parent): QWidget(parent),currentData(){
    setObjectName("dashboardPage");

    setupUI();

    QFile styleFile(":/styles/Dashboard.qss");

    if (styleFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        setStyleSheet(QString::fromUtf8(styleFile.readAll()));
        qDebug() << "Dashboard stylesheet loaded successfully";
    } else {
        qWarning() << "Dashboard stylesheet NOT FOUND:"
                   << styleFile.errorString();
    }

    connect(ApiClient::instance(),&ApiClient::sessionChanged,this,[this] {
        studentFinances.clear();
        serverDebts.clear();

        studentTuition = 0.0;
        studentGap = 0.0;

        setDashboardData({});
        backendStatus->setText("Signed out");
        if(ApiClient::instance()->authenticated()) reloadFromServer();
    });
    connect(ApiClient::instance(),&ApiClient::dataChanged,this,&Dashboard::reloadFromServer);
    connect(ApiClient::instance(),&ApiClient::debtsChanged,this,&Dashboard::reloadDebtSummary);
    refreshUI();
}

QString Dashboard::money(double value, bool showSign){
    const QString magnitude = QString::number(qAbs(value), 'f', 2);

    const QString prefix = value < 0 ? "-" : (showSign && value > 0 ? "+" : "");

    return prefix + "$" + magnitude;
}

void Dashboard::showEvent(QShowEvent *event) {
    QWidget::showEvent(event);
    if(ApiClient::instance()->authenticated()) reloadFromServer();
}
void Dashboard::reloadFromServer() {

    if(!ApiClient::instance()->authenticated())
        return;
    reloadDebtSummary();

    backendStatus->setText("Loading monthly summary...");

    ApiClient::instance()->getFinance(QDate::currentDate().toString("yyyy-MM"),this,
        [this](const QJsonValue& value,const QString& error) {

            if(!error.isEmpty()) {
                setDashboardData({});
                backendStatus->setText(error);
                return;
            }
            const auto obj=value.toObject();
            DashboardData data;
            data.metrics.bankBalance=obj["recorded_balance_cents"].toInteger()/100.0;
            data.metrics.income=obj["income_cents"].toInteger()/100.0;
            data.metrics.monthlyExpenses=obj["spent_cents"].toInteger()/100.0;

            // Colour palette for budget categories
            const QStringList categoryColors = {
                "#6D83FF",  // Blue
                "#36B5A0",  // Teal
                "#F4AD55",  // Orange
                "#B48BE0",  // Purple
                "#EF789A",  // Pink
                "#55A6D9",  // Light blue
                "#82B96B",  // Green
                "#E6C34E"   // Yellow
            };

            int colorIndex = 0;

            // Assign a different colour to each category
            for (const auto &entry : obj["categories"].toArray()) {
                auto row = entry.toObject();

                QString color = categoryColors[
                    colorIndex % categoryColors.size()
                ];

                data.categories.push_back({
                    row["name"].toString(),
                    row["spent_cents"].toInteger() / 100.0,
                    color
                });

                colorIndex++;
            }
            if(obj["uncategorized_cents"].toInteger()>0)
                data.categories.push_back({"Uncategorized",obj["uncategorized_cents"].toInteger()/100.0,"#999999"});

            for(const auto& entry:obj["recent_transactions"].toArray()) {
                auto row=entry.toObject();data.transactions.push_back({row["name"].toString(),row["category"].toString(),row["date"].toString(),row["amount_cents"].toInteger()/100.0,"#6D83FF"});
            }

            setDashboardData(data);
            backendStatus->setText("Live backend · "+obj["month"].toString()+" · Balance is the sum of recorded transactions.");
        });
}

void Dashboard::setDashboardData(const DashboardData &data)
{
    currentData = data;
    currentData.debts=serverDebts;
    currentData.finances=studentFinances;currentData.metrics.tuitionCosts=studentTuition;
    refreshUI();
}

QWidget *Dashboard::makeSectionHeading(const QString &title, const QString &pageId){
    QWidget *heading = new QWidget;

    QHBoxLayout *row = new QHBoxLayout(heading);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(0);

    QPushButton *button = new QPushButton(title + "  ›");

    button->setObjectName("dashSectionLink");
    button->setCursor(Qt::PointingHandCursor);
    button->setFlat(true);

    QFont font = button->font();
    font.setPointSize(12);
    font.setBold(true);
    button->setFont(font);

    button->setToolTip("Go to " + title);

    connect(button, &QPushButton::clicked,
            this, [this, pageId]() {
        emit pageRequested(pageId);
    });

    row->addWidget(button);
    row->addStretch();

    return heading;
}

QWidget *Dashboard::makeSummaryCard(
    const QString &title,
    QLabel **valueLabel)
{
    QFrame *card = makeCard();
    card->setObjectName("dashSummaryCard");
    card->setMinimumHeight(90);

    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(30, 12, 20, 12);
    layout->setSpacing(3);

    layout->addWidget(
        makeLabel(title, "dashSummaryTitle")
    );

    *valueLabel = makeLabel(
        "$0.00", "dashSummaryValue"
    );

    layout->addWidget(*valueLabel);

    return card;
}

QWidget *Dashboard::makeBudgetSection()
{
    QFrame *card = makeCard();

    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(18, 16, 18, 20);
    layout->setSpacing(12);

    layout->addWidget(
        makeSectionHeading(
            "Monthly Expense Summary",
            "budget-goals"
        )
    );

    auto *row = new QHBoxLayout;
    row->setSpacing(14);

    auto *chart = new BudgetDonut;
    chart->setFixedSize(290, 290);

    budgetChart = chart;

    row->addStretch(1);
    row->addWidget(chart, 0, Qt::AlignCenter);

    auto *legend = new QWidget;

    legendLayout = new QVBoxLayout(legend);
    legendLayout->setContentsMargins(0, 0, 0, 0);
    legendLayout->setSpacing(10);

    legend->setMinimumWidth(145);

    row->addWidget(legend, 0, Qt::AlignVCenter);
    row->addStretch(1);

    layout->addLayout(row);

    return card;
}

QWidget *Dashboard::makeFinancesSection()
{
    QFrame *card = makeCard();

    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(16, 15, 16, 12);
    layout->setSpacing(14);

    layout->addWidget(
        makeSectionHeading(
            "Student Finances Summary",
            "student-hub"
        )
    );

    // Clarify that the dashboard includes all academic years
    layout->addWidget(
        makeLabel(
            "Across all academic years",
            "dashLegendText"
        )
    );

    auto *container = new QWidget;

    financesLayout = new QVBoxLayout(container);
    financesLayout->setContentsMargins(0, 0, 0, 0);
    financesLayout->setSpacing(0);

    layout->addWidget(container);

    return card;
}

QWidget *Dashboard::makeDebtsSection()
{
    QFrame *card = makeCard();

    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(16, 15, 16, 20);
    layout->setSpacing(18);

    layout->addWidget(
        makeSectionHeading(
            "Money Owed",
            "friends-debt"
        )
    );

    auto *container = new QWidget;

    debtsLayout = new QVBoxLayout(container);
    debtsLayout->setContentsMargins(0, 0, 0, 0);
    debtsLayout->setSpacing(16);

    layout->addWidget(container);

    return card;
}

QWidget *Dashboard::makeTransactionsSection()
{
    QFrame *card = makeCard();

    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(14, 15, 14, 12);
    layout->setSpacing(12);

    layout->addWidget(
        makeSectionHeading(
            "Recent Transactions",
            "transactions"
        )
    );

    transactionsTable = new QTableWidget(0, 4);
    transactionsTable->setObjectName(
        "dashTransactionsTable"
    );

    transactionsTable->setHorizontalHeaderLabels({
        "Transaction",
        "Category",
        "Date",
        "Amount"
    });

    transactionsTable->horizontalHeader()
        ->setSectionResizeMode(
            0, QHeaderView::Stretch
        );

    transactionsTable->horizontalHeader()
        ->setSectionResizeMode(
            1, QHeaderView::ResizeToContents
        );

    transactionsTable->horizontalHeader()
        ->setSectionResizeMode(
            2, QHeaderView::ResizeToContents
        );

    transactionsTable->horizontalHeader()
        ->setSectionResizeMode(
            3, QHeaderView::ResizeToContents
        );

    transactionsTable->verticalHeader()->hide();

    transactionsTable->setEditTriggers(
        QAbstractItemView::NoEditTriggers
    );

    transactionsTable->setSelectionMode(
        QAbstractItemView::NoSelection
    );

    transactionsTable->setFocusPolicy(Qt::NoFocus);
    transactionsTable->setShowGrid(false);
    transactionsTable->setWordWrap(false);

    transactionsTable->setHorizontalScrollBarPolicy(
        Qt::ScrollBarAsNeeded
    );

    transactionsTable->setVerticalScrollBarPolicy(
        Qt::ScrollBarAlwaysOff
    );

    layout->addWidget(transactionsTable);

    return card;
}

void Dashboard::setupUI()
{
    auto *outer = new QVBoxLayout(this);
    backendStatus=new QLabel(this);backendStatus->setObjectName("dashboardBackendStatus");backendStatus->setWordWrap(true);outer->addWidget(backendStatus);
    outer->setContentsMargins(0, 0, 0, 0);

    auto *scroll = new QScrollArea;
    scroll->setObjectName("dashScroll");
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidgetResizable(true);

    outer->addWidget(scroll);

    auto *content = new QWidget;
    content->setObjectName("dashContent");

    auto *main = new QVBoxLayout(content);
    main->setContentsMargins(0, 0, 0, 24);
    main->setSpacing(24);

    // Keep content close to the Figma proportions.
    content->setMaximumWidth(780);
    content->setMinimumWidth(480);

    auto *grid = new QGridLayout;
    grid->setHorizontalSpacing(26);
    grid->setVerticalSpacing(24);

    grid->addWidget(
        makeSummaryCard(
            "Recorded Balance", &balanceValue
        ), 0, 0
    );

    grid->addWidget(
        makeSummaryCard(
            "Monthly Income", &incomeValue
        ), 0, 1
    );

    grid->addWidget(
        makeSummaryCard(
            "Monthly Expenses", &expensesValue
        ), 1, 0
    );

    // Student finances summary card
    QWidget *studentCard = makeSummaryCard(
        "Overall Tuition & Fees", &tuitionValue
    );

    tuitionValue->setStyleSheet(
        "color: #111111;"
        "font-family: Consolas;"
        "font-size: 23px;"
        "background-color: transparent;"
    );

    tuitionValue->setMinimumHeight(30);

    // Display remaining funding gap below tuition
    gapValue = makeLabel(
        "Remaining gap: $0.00",
        "dashSummaryTitle"
    );

    gapValue->setStyleSheet(
        "color: #333333;"
        "font-size: 12px;"
        "background-color: transparent;"
    );

    gapValue->setMinimumHeight(18);

    studentCard->layout()->addWidget(gapValue);
    studentCard->setMinimumHeight(110);

    grid->addWidget(studentCard, 1, 1);

    grid->setColumnStretch(0, 1);
    grid->setColumnStretch(1, 1);

    main->addLayout(grid);

    main->addWidget(makeBudgetSection());
    main->addWidget(makeFinancesSection());
    main->addWidget(makeDebtsSection());
    main->addWidget(makeTransactionsSection());

    main->addStretch();

    scroll->setAlignment(
        Qt::AlignHCenter | Qt::AlignTop
    );

    scroll->setWidget(content);
}

void Dashboard::refreshUI()
{
    balanceValue->setText(
        money(currentData.metrics.bankBalance)
    );

    incomeValue->setText(
        money(currentData.metrics.income)
    );

    expensesValue->setText(
        money(currentData.metrics.monthlyExpenses)
    );

    tuitionValue->setText(money(studentTuition));
    gapValue->setText("Remaining gap: " + money(studentGap));
    balanceValue->setProperty("financeMetric","balance");
    expensesValue->setProperty("financeMetric","expenses");

    // Update donut chart.
    static_cast<BudgetDonut *>(budgetChart)
        ->setCategories(currentData.categories);

    // Update chart legend.
    clearLayout(legendLayout);

    for (const auto &item : currentData.categories) {
        auto *row = new QHBoxLayout;
        row->setSpacing(7);

        auto *dot = new QLabel(
            QString::fromUtf8("●")
        );

        dot->setStyleSheet(
            QString("color: %1; font-size: 13px;")
                .arg(item.color)
        );

        row->addWidget(dot);
        row->addWidget(
            makeLabel(item.name, "dashLegendText")
        );
        row->addStretch();

        legendLayout->addLayout(row);
    }

    legendLayout->addStretch();

    // Update student finances.
    clearLayout(financesLayout);

    for (const auto &item : currentData.finances) {
        auto *row = new QHBoxLayout;
        row->setContentsMargins(0, 7, 0, 7);

        row->addWidget(
            makeLabel(item.label, "dashFinanceText")
        );

        row->addStretch();

        row->addWidget(
            makeLabel(
                money(item.amount),
                "dashFinanceAmount"
            )
        );

        financesLayout->addLayout(row);

        auto *line = new QFrame;
        line->setObjectName("dashDivider");
        line->setFrameShape(QFrame::HLine);

        financesLayout->addWidget(line);
    }

    // Update money owed.
    clearLayout(debtsLayout);

    for (const auto &item : currentData.debts) {
        auto *row = new QHBoxLayout;
        row->setSpacing(14);

        auto *avatar = makeLabel(
            QString::fromUtf8("♙"),
            item.amount >= 0
                ? "dashAvatarPurple"
                : "dashAvatarPink"
        );

        avatar->setFixedSize(38, 38);
        avatar->setAlignment(Qt::AlignCenter);

        row->addWidget(avatar);

        auto *details = new QVBoxLayout;
        details->setSpacing(2);

        details->addWidget(
            makeLabel(item.name, "dashDebtName")
        );

        details->addWidget(
            makeLabel(
                item.description,
                "dashDebtDescription"
            )
        );

        row->addLayout(details);
        row->addStretch();

        row->addWidget(
            makeLabel(
                money(item.amount, true),
                item.amount >= 0
                    ? "dashPositive"
                    : "dashNegative"
            )
        );

        debtsLayout->addLayout(row);
    }

    // Update recent transactions.
    transactionsTable->setRowCount(
        currentData.transactions.size()
    );

    for (int i = 0;
         i < currentData.transactions.size();
         ++i) {

        const auto &tx = currentData.transactions[i];

        auto *name = new QTableWidgetItem(tx.name);

        auto *category = new QTableWidgetItem(
            tx.category
        );

        category->setForeground(
            QColor(tx.categoryColor)
        );

        auto *date = new QTableWidgetItem(tx.date);

        auto *amount = new QTableWidgetItem(
            money(tx.amount, true)
        );

        amount->setForeground(
            QColor(
                tx.amount >= 0
                    ? "#39C84A"
                    : "#E84242"
            )
        );

        amount->setTextAlignment(
            Qt::AlignRight | Qt::AlignVCenter
        );

        transactionsTable->setItem(i, 0, name);
        transactionsTable->setItem(i, 1, category);
        transactionsTable->setItem(i, 2, date);
        transactionsTable->setItem(i, 3, amount);

        transactionsTable->setRowHeight(i, 40);
    }

    transactionsTable->setFixedHeight(
        transactionsTable->horizontalHeader()->height()
        + currentData.transactions.size() * 40
        + 4
    );
}

void Dashboard::setStudentFinances(double credits, double tuition, double funding,double gap){
    (void)credits;

    studentTuition = tuition;
    studentGap = gap;

    studentFinances = {
        {"Tuition & fees", tuition},
        {"Funding", funding},
        {"Remaining gap", gap}
    };

    currentData.debts = serverDebts;
    currentData.finances = studentFinances;
    currentData.metrics.tuitionCosts = studentTuition;

    refreshUI();
}

void Dashboard::reloadDebtSummary(){
    if(!ApiClient::instance()->authenticated())return;
    ApiClient::instance()->listDebts(5,0,this,[this](const QJsonValue& value,const QString& error){
        serverDebts.clear();
        if(error.isEmpty()){
            for(const auto& value:value.toArray()){
                const auto row=value.toObject();
                serverDebts.push_back({
                    row["friend"].toString(),row["note"].toString(),row["amount_cents"].toInteger()/100.0
                }
            );}
        }
        currentData.debts=serverDebts;refreshUI();
    });
}
