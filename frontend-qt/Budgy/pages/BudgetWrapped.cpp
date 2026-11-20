#include "BudgetWrapped.h"
#include "../network/ApiClient.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QStackedWidget>
#include <QLabel>
#include <QPushButton>
#include <QFrame>
#include <QStyle>
#include <QLocale>
#include <QMap>
#include <QPair>
#include <QList>
#include <QJsonArray>
#include <QJsonValue>
#include <QShowEvent>
#include <algorithm>


// JSON -> WrappedData (used when connecting to the backend)

WrappedData WrappedData::fromJson(const QJsonObject &json)
{
    WrappedData result;
    // The backend sends money as integer cents (GET /api/wrapped)
    result.year = json["year"].toInt();
    result.month = json["month"].toInt();
    result.monthlyBudget = json["monthly_budget_cents"].toInteger() / 100.0;

    // The backend stores no colours, so categories get one from this palette
    static const QStringList palette = {
        "#6b7cf6", "#ff6fae", "#fdab5c", "#e46ef5", "#34c38f", "#4fc3f7", "#f4d35e"
    };

    const QJsonArray categories = json["categories"].toArray();
    for (const QJsonValue &value : categories) {
        const QJsonObject c = value.toObject();
        result.categories.append({
            c["name"].toString(),
            c["limit_cents"].toInteger() / 100.0,
            palette[result.categories.size() % palette.size()]
        });
    }

    const QJsonArray transactions = json["transactions"].toArray();
    for (const QJsonValue &value : transactions) {
        const QJsonObject t = value.toObject();
        result.transactions.append({
            t["merchant"].toString(),
            t["category"].toString(),
            t["amount_cents"].toInteger() / 100.0,
            QDate::fromString(t["date"].toString(), Qt::ISODate)
        });
    }

    return result;
}


// Month rule: last month's Wrapped, until the last day of this month
QDate BudgetWrapped::wrappedMonth(const QDate &today)
{
    QDate firstOfThisMonth(today.year(), today.month(), 1);

    if (today.day() == today.daysInMonth())
        return firstOfThisMonth;              // last day: this month unlocks

    return firstOfThisMonth.addMonths(-1);    // otherwise: last month
}

// Page setup
BudgetWrapped::BudgetWrapped(QWidget *parent)
    : QWidget(parent)
{
    setObjectName("budgetWrappedPage");

    const QDate month = wrappedMonth();
    data.year = month.year();
    data.month = month.month();

    stats = computeStats();
    setupUI();

    connect(this, &BudgetWrapped::refreshRequested, this, &BudgetWrapped::load);
    connect(ApiClient::instance(), &ApiClient::sessionChanged, this, [this] {
        ++pendingRequest;
        clearData(wrappedMonth());
        if (ApiClient::instance()->authenticated() && isVisible())
            load(data.year, data.month);
    });
    connect(ApiClient::instance(), &ApiClient::dataChanged, this, [this] {
        if (ApiClient::instance()->authenticated() && isVisible())
            load(data.year, data.month);
    });
}

// Reload every time the page is opened, so new transactions show up
void BudgetWrapped::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    const QDate month = wrappedMonth();
    load(month.year(), month.month());
}

void BudgetWrapped::load(int year, int month)
{
    const int request = ++pendingRequest;
    clearData(QDate(year, month, 1));
    if (!ApiClient::instance()->authenticated())
        return;
    const QString key = QString("%1-%2").arg(year, 4, 10, QChar('0'))
                                        .arg(month, 2, 10, QChar('0'));

    ApiClient::instance()->getWrapped(key, this,
        [this, request](const QJsonValue &value, const QString &error) {
            if (request != pendingRequest)
                return;                        // a newer request is in flight

            if (!error.isEmpty()) {
                loadError = error;
                currentSlide = 0;
                refreshUI();
                return;
            }

            setWrappedData(WrappedData::fromJson(value.toObject()));
        });
}

void BudgetWrapped::clearData(const QDate& month)
{
    data = WrappedData{};
    data.year = month.year();
    data.month = month.month();
    stats = WrappedStats{};
    loaded = false;
    loadError.clear();
    currentSlide = 0;
    refreshUI();
}

void BudgetWrapped::setWrappedData(const WrappedData &newData)
{
    if (!ApiClient::instance()->authenticated()) return;
    data = newData;
    loaded = true;
    loadError.clear();
    stats = computeStats();
    currentSlide = 0;
    refreshUI();
}

// stat from the raw transactions
BudgetWrapped::WrappedStats BudgetWrapped::computeStats() const
{
    WrappedStats s;
    s.transactionCount = data.transactions.size();
    s.hasTransactions = !data.transactions.isEmpty();

    QMap<QString, double> spentByCategory;
    QMap<QString, MerchantTotal> byMerchant;

    for (int i = 0; i < data.transactions.size(); ++i) {
        const WrappedTransaction &t = data.transactions[i];

        s.totalSpent += t.amount;
        spentByCategory[t.category] += t.amount;

        MerchantTotal &m = byMerchant[t.merchant];
        m.name = t.merchant;
        m.spent += t.amount;
        m.visits += 1;

        if (i == 0 || t.amount > s.mostExpensive.amount)
            s.mostExpensive = t;
        if (i == 0 || t.amount < s.leastExpensive.amount)
            s.leastExpensive = t;
    }

    // Category totals, matched with their Budget & Goals limits
    for (auto it = spentByCategory.cbegin(); it != spentByCategory.cend(); ++it) {
        CategoryTotal c;
        c.name = it.key();
        c.spent = it.value();
        c.color = "#9aa0ff";   // fallback colour

        for (const WrappedCategoryBudget &budget : data.categories) {
            if (budget.name == c.name) {
                c.limit = budget.limit;
                c.color = budget.color;
                break;
            }
        }

        s.topCategories.append(c);
        if (c.limit > 0.0 && c.spent > c.limit)
            s.overLimit.append(c);
    }

    std::sort(s.topCategories.begin(), s.topCategories.end(),
              [](const CategoryTotal &a, const CategoryTotal &b) { return a.spent > b.spent; });

    for (const MerchantTotal &m : byMerchant) {
        if (m.spent > s.topMerchant.spent)
            s.topMerchant = m;
        if (m.visits > s.mostVisited.visits)
            s.mostVisited = m;
    }

    s.overMonthlyBudget = data.monthlyBudget > 0.0 && s.totalSpent > data.monthlyBudget;
    return s;
}

QString BudgetWrapped::formatCurrency(double amount) const
{
    QLocale locale(QLocale::English, QLocale::UnitedStates);
    return "$" + locale.toString(amount, 'f', 2);
}

QString BudgetWrapped::monthName() const
{
    if (data.month < 1 || data.month > 12)
        return QString("This month");
    return QLocale(QLocale::English, QLocale::UnitedStates).monthName(data.month);
}


// Layout

void BudgetWrapped::setupUI()
{
    mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(20, 20, 20, 20);
    mainLayout->setSpacing(20);

    refreshUI();
}

void BudgetWrapped::refreshUI()
{
    // Remove the old version of the page, if there is one
    if (content) {
        mainLayout->removeWidget(content);
        content->hide(); // Clear visible account data before deferred deletion.
        content->deleteLater();
    }

    content = new QWidget(this);
    content->setObjectName("bwContent");
    QVBoxLayout *contentLayout = new QVBoxLayout(content);
    contentLayout->setContentsMargins(0, 0, 0, 0);
    contentLayout->setSpacing(16);

    // ---------- Month + Refresh ----------
    QHBoxLayout *topRow = new QHBoxLayout();

    QLabel *monthLabel = new QLabel(QString("%1 %2").arg(monthName()).arg(data.year), content);
    monthLabel->setObjectName("bwMonth");
    topRow->addWidget(monthLabel);
    topRow->addStretch();

    QPushButton *refreshButton = new QPushButton("Refresh", content);
    refreshButton->setObjectName("bwRefreshButton");
    refreshButton->setCursor(Qt::PointingHandCursor);
    refreshButton->setToolTip("Get the latest data for this month");
    connect(refreshButton, &QPushButton::clicked, this, [this]() {
        // BACKEND: connect to refreshRequested(), fetch the data,
        // then call setWrappedData(WrappedData::fromJson(...)).
        emit refreshRequested(data.year, data.month);
    });
    topRow->addWidget(refreshButton);

    contentLayout->addLayout(topRow);

    // ---------- Slides ----------
    slides = new QStackedWidget(content);
    slides->setMinimumHeight(440);
    buildSlides();
    contentLayout->addWidget(slides, 1);

    // ---------- Back / dots / Next ----------
    QHBoxLayout *navRow = new QHBoxLayout();

    backButton = new QPushButton("Back", content);
    backButton->setObjectName("bwNavButton");
    backButton->setCursor(Qt::PointingHandCursor);
    connect(backButton, &QPushButton::clicked, this, [this]() {
        goToSlide(currentSlide - 1);
    });

    nextButton = new QPushButton("Next", content);
    nextButton->setObjectName("bwNavButtonPrimary");
    nextButton->setCursor(Qt::PointingHandCursor);
    connect(nextButton, &QPushButton::clicked, this, [this]() {
        if (currentSlide >= slides->count() - 1)
            goToSlide(0);                   // "Start Over"
        else
            goToSlide(currentSlide + 1);
    });

    QHBoxLayout *dotsRow = new QHBoxLayout();
    dotsRow->setSpacing(6);
    dots.clear();
    for (int i = 0; i < slides->count(); ++i) {
        QLabel *dot = new QLabel(content);
        dot->setFixedSize(10, 10);
        dot->setObjectName("bwDot");
        dots.append(dot);
        dotsRow->addWidget(dot);
    }

    navRow->addWidget(backButton);
    navRow->addStretch();
    navRow->addLayout(dotsRow);
    navRow->addStretch();
    navRow->addWidget(nextButton);
    contentLayout->addLayout(navRow);

    mainLayout->addWidget(content);
    goToSlide(currentSlide);
}

void BudgetWrapped::goToSlide(int index)
{
    if (!slides || slides->count() == 0)
        return;

    index = qBound(0, index, slides->count() - 1);
    currentSlide = index;
    slides->setCurrentIndex(index);

    const bool multipleSlides = slides->count() > 1;
    const bool lastSlide = index == slides->count() - 1;

    backButton->setVisible(multipleSlides);
    nextButton->setVisible(multipleSlides);
    backButton->setEnabled(index > 0);
    nextButton->setText(lastSlide ? "Start Over" : "Next");

    for (int i = 0; i < dots.size(); ++i) {
        dots[i]->setVisible(multipleSlides);
        dots[i]->setObjectName(i == index ? "bwDotActive" : "bwDot");
        dots[i]->style()->unpolish(dots[i]);   // re-apply the stylesheet
        dots[i]->style()->polish(dots[i]);
    }
}


// The slides

void BudgetWrapped::buildSlides()
{
    const QString month = monthName();
    QLocale english(QLocale::English, QLocale::UnitedStates);

    auto plural = [](int n, const QString &one, const QString &many) {
        return n == 1 ? one : many;
    };

    if (!ApiClient::instance()->authenticated()) {
        slides->addWidget(createSlide("1", "Budgy Wrapped", "Sign in to see your Wrapped", "Your summary is private to your account."));
        return;
    }

    if (!loadError.isEmpty()) {
        slides->addWidget(createSlide(
            "over", "Budgy Wrapped",
            "Couldn't load your Wrapped",
            loadError + " Hit Refresh to try again."));
        return;
    }

    if (!loaded) {
        slides->addWidget(createSlide(
            "1", "Budgy Wrapped",
            QString("Loading your %1 Wrapped...").arg(month),
            "Hang tight while we add up your month."));
        return;
    }

    // Nothing to show yet
    if (!stats.hasTransactions) {
        slides->addWidget(createSlide(
            "1", "Budgy Wrapped",
            QString("No spending recorded for %1 yet").arg(month),
            "Once your transactions come in, your Wrapped will show up here."));
        return;
    }

    const int days = qMax(1, QDate(data.year, data.month, 1).daysInMonth());

    // 1. Intro
    slides->addWidget(createSlide(
        "1", "Budgy Wrapped",
        QString("Your %1 Wrapped is here").arg(month),
        "Let's look back at where your money went this month. Hit Next to start."));

    // 2. Total spent
    QString totalDetail = QString("That's about %1 a day.")
                              .arg(formatCurrency(stats.totalSpent / days));
    if (data.monthlyBudget > 0.0) {
        if (stats.overMonthlyBudget)
            totalDetail += QString(" A little over your %1 budget.")
                               .arg(formatCurrency(data.monthlyBudget));
        else
            totalDetail += QString(" And you still had %1 left in your budget. Nice.")
                               .arg(formatCurrency(data.monthlyBudget - stats.totalSpent));
    }
    slides->addWidget(createSlide(
        "2", "Total spent",
        QString("You spent %1 in %2").arg(formatCurrency(stats.totalSpent), month),
        totalDetail));

    // 3. Number of transactions
    const double perDay = double(stats.transactionCount) / days;
    QString countDetail;
    if (perDay >= 1.0)
        countDetail = QString("That's about %1 purchases a day. Your card got a workout.")
                          .arg(perDay, 0, 'f', 1);
    else
        countDetail = QString("That's one every %1 days. Pretty chill.")
                          .arg(days / double(stats.transactionCount), 0, 'f', 1);

    slides->addWidget(createSlide(
        "3", "Transactions",
        QString("You made %1 %2")
            .arg(stats.transactionCount)
            .arg(plural(stats.transactionCount, QString("purchase"), QString("purchases"))),
        countDetail));

    // 4. Top categories
    QStringList categoryLines;
    for (int i = 0; i < qMin(3, int(stats.topCategories.size())); ++i) {
        const CategoryTotal &c = stats.topCategories[i];
        const double percent = stats.totalSpent > 0.0 ? c.spent / stats.totalSpent * 100.0 : 0.0;
        categoryLines << QString("<span style='color:%1;'>&#9679;</span>&nbsp; <b>#%2 %3</b>"
                                 "&nbsp;&nbsp;%4 &middot; %5%")
                             .arg(c.color)
                             .arg(i + 1)
                             .arg(c.name.toHtmlEscaped(), formatCurrency(c.spent))
                             .arg(percent, 0, 'f', 0);
    }
    slides->addWidget(createSlide(
        "4", "Top categories",
        QString("%1 took the crown").arg(stats.topCategories.first().name),
        "Here's where most of your money went.",
        createList(categoryLines)));

    // 5. Top spot (where you spent the most)
    const MerchantTotal &top = stats.topMerchant;
    const MerchantTotal &fave = stats.mostVisited;
    QString spotDetail;
    if (fave.name == top.name) {
        spotDetail = QString("You went there %1 %2 and spent %3. They probably know your order by now.")
        .arg(top.visits)
            .arg(plural(top.visits, QString("time"), QString("times")))
            .arg(formatCurrency(top.spent));
    } else {
        spotDetail = QString("You spent %1 there. But your real favourite? %2, with %3 %4. "
                             "They probably know your order by now.")
                         .arg(formatCurrency(top.spent), fave.name)
                         .arg(fave.visits)
                         .arg(plural(fave.visits, QString("visit"), QString("visits")));
    }
    slides->addWidget(createSlide(
        "5", "Top spot",
        QString("Your #1 spot was %1").arg(top.name),
        spotDetail));

    // 6. Biggest & smallest purchase
    const WrappedTransaction &big = stats.mostExpensive;
    const WrappedTransaction &small = stats.leastExpensive;
    slides->addWidget(createSlide(
        "6", "Biggest & smallest",
        QString("Biggest splurge: %1 at %2").arg(formatCurrency(big.amount), big.merchant),
        QString("That was on %1. Your smallest purchase was %2 at %3 on %4. Every little bit counts.")
            .arg(english.toString(big.date, "MMM d"),
                 formatCurrency(small.amount),
                 small.merchant,
                 english.toString(small.date, "MMM d"))));

    // 7. Budget check (limits from Budget & Goals)
    const bool allGood = stats.overLimit.isEmpty() && !stats.overMonthlyBudget;
    const bool hasLimits = data.monthlyBudget > 0.0 || std::any_of(data.categories.cbegin(), data.categories.cend(), [](const WrappedCategoryBudget& category) { return category.limit > 0.0; });
    if (!hasLimits) {
        slides->addWidget(createSlide("good", "Budget check", "No budget limits set", "Set monthly or category limits in Budget & Goals to compare your spending."));
    } else if (allGood) {
        slides->addWidget(createSlide(
            "good", "Budget check",
            "You stayed within every limit",
            "Every limit you set in Budget & Goals held strong all month. That's a win."));
    } else {
        QStringList overLines;
        for (const CategoryTotal &c : stats.overLimit) {
            overLines << QString("<b>%1</b>&nbsp;&nbsp;%2 of %3 (+%4)")
            .arg(c.name.toHtmlEscaped(),
                 formatCurrency(c.spent),
                 formatCurrency(c.limit),
                 formatCurrency(c.spent - c.limit));
        }

        const int overCount = stats.overLimit.size();
        QString headline = overCount == 0
                               ? QString("You went over your monthly budget")
                               : QString("You went over in %1 %2")
                                     .arg(overCount)
                                     .arg(plural(overCount, QString("category"), QString("categories")));

        QString detail = stats.overMonthlyBudget
                             ? QString("Your total ended up %1 over your %2 monthly budget.")
                                   .arg(formatCurrency(stats.totalSpent - data.monthlyBudget),
                                        formatCurrency(data.monthlyBudget))
                             : QString("But overall, you stayed under your %1 monthly budget.")
                                   .arg(formatCurrency(data.monthlyBudget));
        detail += " Next month's a fresh start.";

        slides->addWidget(createSlide(
            "over", "Budget check", headline, detail,
            overLines.isEmpty() ? nullptr : createList(overLines)));
    }

    // 8. The recap
    slides->addWidget(createSlide(
        "summary", QString("Your %1 Wrapped").arg(month),
        "The recap", QString(),
        createSummaryGrid()));
}

// One gradient card: small label on top, big headline, optional extra, then detail text
QWidget *BudgetWrapped::createSlide(const QString &theme,
                                    const QString &kicker,
                                    const QString &headline,
                                    const QString &detail,
                                    QWidget *extra)
{
    QFrame *slide = new QFrame();
    slide->setObjectName("bwSlide");
    slide->setProperty("theme", theme);   // picks the gradient in the .qss

    QVBoxLayout *layout = new QVBoxLayout(slide);
    layout->setContentsMargins(40, 36, 40, 36);
    layout->setSpacing(14);
    layout->addStretch();

    QLabel *kickerLabel = new QLabel(kicker.toUpper(), slide);
    kickerLabel->setTextFormat(Qt::PlainText);
    kickerLabel->setObjectName("bwKicker");
    layout->addWidget(kickerLabel);

    QLabel *headlineLabel = new QLabel(headline, slide);
    headlineLabel->setTextFormat(Qt::PlainText);
    headlineLabel->setObjectName("bwHeadline");
    headlineLabel->setWordWrap(true);
    layout->addWidget(headlineLabel);

    if (extra)
        layout->addWidget(extra);

    if (!detail.isEmpty()) {
        QLabel *detailLabel = new QLabel(detail, slide);
        detailLabel->setTextFormat(Qt::PlainText);
    detailLabel->setObjectName("bwDetail");
        detailLabel->setWordWrap(true);
        layout->addWidget(detailLabel);
    }

    layout->addStretch();
    return slide;
}

// A simple list of rich-text lines (used for top categories / over-limit list)
QWidget *BudgetWrapped::createList(const QStringList &lines)
{
    QWidget *list = new QWidget();
    list->setObjectName("bwList");

    QVBoxLayout *layout = new QVBoxLayout(list);
    layout->setContentsMargins(0, 6, 0, 6);
    layout->setSpacing(10);

    for (const QString &line : lines) {
        QLabel *label = new QLabel(line, list);
        label->setObjectName("bwListItem");
        label->setTextFormat(Qt::RichText);
        layout->addWidget(label);
    }

    return list;
}

// The final recap grid, like Spotify's summary card
QWidget *BudgetWrapped::createSummaryGrid()
{
    QWidget *grid = new QWidget();
    grid->setObjectName("bwGrid");

    QGridLayout *layout = new QGridLayout(grid);
    layout->setContentsMargins(0, 8, 0, 0);
    layout->setSpacing(12);

    QString budgetValue;
    const bool hasLimits = data.monthlyBudget > 0.0 || std::any_of(data.categories.cbegin(), data.categories.cend(), [](const WrappedCategoryBudget& category) { return category.limit > 0.0; });
    if (!hasLimits)
        budgetValue = "No limits set";
    else if (stats.overLimit.isEmpty() && !stats.overMonthlyBudget)
        budgetValue = "All limits met";
    else if (!stats.overLimit.isEmpty())
        budgetValue = QString("Over in %1 %2")
                          .arg(stats.overLimit.size())
                          .arg(stats.overLimit.size() == 1 ? QString("category") : QString("categories"));
    else
        budgetValue = "Over monthly budget";

    const QList<QPair<QString, QString>> tiles = {
        {"Total spent",       formatCurrency(stats.totalSpent)},
        {"Transactions",      QString::number(stats.transactionCount)},
        {"Top category",      stats.topCategories.isEmpty() ? QString("-") : stats.topCategories.first().name},
        {"Top spot",          stats.topMerchant.name},
        {"Biggest purchase",  formatCurrency(stats.mostExpensive.amount) + " at " + stats.mostExpensive.merchant},
        {"Smallest purchase", formatCurrency(stats.leastExpensive.amount) + " at " + stats.leastExpensive.merchant},
        {"Most visited",      QString("%1 (%2 visits)").arg(stats.mostVisited.name).arg(stats.mostVisited.visits)},
        {"Budget check",      budgetValue}
    };

    for (int i = 0; i < tiles.size(); ++i) {
        QFrame *tile = new QFrame(grid);
        tile->setObjectName("bwTile");

        QVBoxLayout *tileLayout = new QVBoxLayout(tile);
        tileLayout->setContentsMargins(14, 12, 14, 12);
        tileLayout->setSpacing(4);

        QLabel *label = new QLabel(tiles[i].first.toUpper(), tile);
        label->setObjectName("bwTileLabel");

        QLabel *value = new QLabel(tiles[i].second, tile);
        value->setObjectName("bwTileValue");
        value->setTextFormat(Qt::PlainText);
        value->setWordWrap(true);

        tileLayout->addWidget(label);
        tileLayout->addWidget(value);
        layout->addWidget(tile, i / 2, i % 2);   // 2 columns
    }

    return grid;
}