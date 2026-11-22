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


// Same palette Budget & Goals hands out to categories
static const QStringList kCategoryColors = {
    "#6b7cf6", "#ff6fae", "#fdab5c", "#e46ef5", "#34c38f", "#38bdf8"
};
static const QString kUncategorizedColor = "#999999";


// JSON from GET api/wrapped/details -> WrappedData
WrappedData WrappedData::fromJson(const QJsonObject &json)
{
    WrappedData result;
    const QDate month = QDate::fromString(json["month"].toString() + "-01", Qt::ISODate);
    result.year = month.year();
    result.month = month.month();
    result.budgetConfigured = json["budget_configured"].toBool();
    result.monthlyBudgetCents = json["budget_cents"].toInteger();
    result.truncated = json["truncated"].toBool();

    const QJsonArray categories = json["categories"].toArray();
    for (const QJsonValue &value : categories) {
        const QJsonObject c = value.toObject();
        result.categories.append({
            c["name"].toString(),
            c["limit_cents"].toInteger(),
            kCategoryColors[result.categories.size() % kCategoryColors.size()]
        });
    }

    const QJsonArray transactions = json["transactions"].toArray();
    for (const QJsonValue &value : transactions) {
        const QJsonObject t = value.toObject();
        result.transactions.append({
            t["id"].toInteger(),
            t["name"].toString(),
            t["category"].toString(),
            t["amount_cents"].toInteger(),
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

    resetToMonth(wrappedMonth(), LoadState::SignedOut);
    setupUI();

    // New account (or signed out): drop the old data, load again when shown
    connect(ApiClient::instance(), &ApiClient::sessionChanged, this, [this]() {
        ++requestSerial;
        needsReload = true;
        resetToMonth(wrappedMonth(), ApiClient::instance()->authenticated()
                                         ? LoadState::Loading : LoadState::SignedOut);
        refreshUI();
        if (isVisible() && ApiClient::instance()->authenticated())
            reloadFromServer();
    });

    // A transaction, category or budget changed somewhere in the app
    connect(ApiClient::instance(), &ApiClient::dataChanged, this, [this]() {
        needsReload = true;
        if (isVisible())
            reloadFromServer();
    });
}

void BudgetWrapped::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);

    // Also reload when the Wrapped month has rolled over since the last load
    const QDate month = wrappedMonth();
    const bool monthChanged = month.year() != data.year || month.month() != data.month;

    if (ApiClient::instance()->authenticated()
        && (needsReload || monthChanged || state == LoadState::Error))
        reloadFromServer();
}

void BudgetWrapped::reloadFromServer()
{
    const auto month=wrappedMonth();
    load(month.year(),month.month());
}

void BudgetWrapped::load(int year,int monthNumber)
{
    if (!ApiClient::instance()->authenticated()) {
        resetToMonth(wrappedMonth(), LoadState::SignedOut);
        refreshUI();
        return;
    }

    const QDate month(year,monthNumber,1);
    const int serial = ++requestSerial;
    needsReload = false;

    resetToMonth(month, LoadState::Loading);
    refreshUI();

    ApiClient::instance()->getWrappedDetails(month.toString("yyyy-MM"), this,
        [this, serial](const QJsonValue &value, const QString &error) {
            if (serial != requestSerial)
                return;                         // a newer request is on its way

            if (!error.isEmpty()) {
                errorMessage = error;
                state = LoadState::Error;
                refreshUI();
                return;
            }

            setWrappedData(WrappedData::fromJson(value.toObject()));
        });
}

void BudgetWrapped::setWrappedData(const WrappedData &newData)
{
    if(!ApiClient::instance()->authenticated())return;
    data = newData;
    stats = computeStats();
    state = LoadState::Ready;
    errorMessage.clear();
    currentSlide = 0;
    refreshUI();
}

// Empty data for a month, shown while loading, on error, or signed out
void BudgetWrapped::resetToMonth(const QDate &month, LoadState newState)
{
    data = WrappedData();
    data.year = month.year();
    data.month = month.month();
    stats = computeStats();
    state = newState;
    errorMessage.clear();
    currentSlide = 0;
}

bool BudgetWrapped::hasMonthlyBudget() const
{
    return data.budgetConfigured && data.monthlyBudgetCents > 0;
}


// stat from the raw transactions
BudgetWrapped::WrappedStats BudgetWrapped::computeStats() const
{
    WrappedStats s;

    QMap<QString, qint64> spentByCategory;
    QMap<QString, MerchantTotal> byMerchant;

    for (const WrappedTransaction &t : data.transactions) {
        const qint64 spent = t.spentCents();
        if (spent <= 0)
            continue;                            // income and refunds aren't spending

        const bool first = s.transactionCount == 0;
        s.transactionCount += 1;
        s.totalSpentCents += spent;
        spentByCategory[t.category] += spent;

        MerchantTotal &m = byMerchant[t.merchant];
        m.name = t.merchant;
        m.spentCents += spent;
        m.visits += 1;

        if (first || spent > s.mostExpensive.spentCents())
            s.mostExpensive = t;
        if (first || spent < s.leastExpensive.spentCents())
            s.leastExpensive = t;
    }
    s.hasTransactions = s.transactionCount > 0;

    // Category totals, matched with their Budget & Goals limits
    for (auto it = spentByCategory.cbegin(); it != spentByCategory.cend(); ++it) {
        CategoryTotal c;
        c.name = it.key();
        c.spentCents = it.value();
        c.color = kUncategorizedColor;

        for (const WrappedCategoryBudget &budget : data.categories) {
            if (budget.name == c.name) {
                c.limitCents = budget.limitCents;
                c.color = budget.color;
                break;
            }
        }

        s.topCategories.append(c);
        if (c.limitCents > 0 && c.spentCents > c.limitCents)
            s.overLimit.append(c);
    }

    std::sort(s.topCategories.begin(), s.topCategories.end(),
              [](const CategoryTotal &a, const CategoryTotal &b) { return a.spentCents > b.spentCents; });

    for (const MerchantTotal &m : byMerchant) {
        if (m.spentCents > s.topMerchant.spentCents)
            s.topMerchant = m;
        if (m.visits > s.mostVisited.visits)
            s.mostVisited = m;
    }

    s.overMonthlyBudget = hasMonthlyBudget() && s.totalSpentCents > data.monthlyBudgetCents;
    return s;
}

// Integer cents -> "$1,234.56" without going through floating point
QString BudgetWrapped::formatCurrency(qint64 cents) const
{
    QLocale locale(QLocale::English, QLocale::UnitedStates);
    const QString sign = cents < 0 ? "-" : "";
    const qint64 absolute = cents < 0 ? -cents : cents;
    return QString("%1$%2.%3")
        .arg(sign, locale.toString(absolute / 100))
        .arg(absolute % 100, 2, 10, QChar('0'));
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
        content->hide();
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
    refreshButton->setEnabled(state != LoadState::Loading && state != LoadState::SignedOut);
    if (state == LoadState::Loading)
        refreshButton->setText("Loading...");
    connect(refreshButton, &QPushButton::clicked, this, &BudgetWrapped::reloadFromServer);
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

    // Not loaded yet
    if (state == LoadState::SignedOut) {
        slides->addWidget(createSlide(
            "1", "Budgy Wrapped",
            "Sign in to see your Wrapped",
            "Your monthly recap is built from your own transactions."));
        return;
    }
    if (state == LoadState::Loading) {
        slides->addWidget(createSlide(
            "1", "Budgy Wrapped",
            QString("Wrapping up your %1...").arg(month),
            "Getting this month's transactions and budgets."));
        return;
    }
    if (state == LoadState::Error) {
        slides->addWidget(createSlide(
            "over", "Budgy Wrapped",
            QString("Couldn't load your %1 Wrapped").arg(month),
            errorMessage + " Hit Refresh to try again."));
        return;
    }

    if(data.truncated){
        slides->addWidget(createSlide("over","Budgy Wrapped","Month too large to summarize","This month exceeds 10,000 transactions. Complete totals and budget checks are unavailable."));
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
    QString introDetail = "Let's look back at where your money went this month. Hit Next to start.";
    if (data.truncated)
        introDetail += QString(" (Only your first %1 purchases are included.)")
                           .arg(english.toString(stats.transactionCount));
    slides->addWidget(createSlide(
        "1", "Budgy Wrapped",
        QString("Your %1 Wrapped is here").arg(month),
        introDetail));

    // 2. Total spent
    QString totalDetail = QString("That's about %1 a day.")
                              .arg(formatCurrency(qRound64(double(stats.totalSpentCents) / days)));
    if (hasMonthlyBudget()) {
        if (stats.overMonthlyBudget)
            totalDetail += QString(" A little over your %1 budget.")
                               .arg(formatCurrency(data.monthlyBudgetCents));
        else
            totalDetail += QString(" And you still had %1 left in your budget. Nice.")
                               .arg(formatCurrency(data.monthlyBudgetCents - stats.totalSpentCents));
    }
    slides->addWidget(createSlide(
        "2", "Total spent",
        QString("You spent %1 in %2").arg(formatCurrency(stats.totalSpentCents), month),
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
        const double percent = double(c.spentCents) / stats.totalSpentCents * 100.0;
        categoryLines << QString("<span style='color:%1;'>&#9679;</span>&nbsp; <b>#%2 %3</b>"
                                 "&nbsp;&nbsp;%4 &middot; %5%")
                             .arg(c.color)
                             .arg(i + 1)
                             .arg(c.name.toHtmlEscaped(), formatCurrency(c.spentCents))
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
            .arg(formatCurrency(top.spentCents));
    } else {
        spotDetail = QString("You spent %1 there. But your real favourite? %2, with %3 %4. "
                             "They probably know your order by now.")
                         .arg(formatCurrency(top.spentCents), fave.name)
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
        QString("Biggest splurge: %1 at %2").arg(formatCurrency(big.spentCents()), big.merchant),
        QString("That was on %1. Your smallest purchase was %2 at %3 on %4. Every little bit counts.")
            .arg(english.toString(big.date, "MMM d"),
                 formatCurrency(small.spentCents()),
                 small.merchant,
                 english.toString(small.date, "MMM d"))));

    // 7. Budget check (limits from Budget & Goals)
    const bool allGood = stats.overLimit.isEmpty() && !stats.overMonthlyBudget;
    const bool hasLimits = hasMonthlyBudget() || std::any_of(data.categories.cbegin(),data.categories.cend(),[](const WrappedCategoryBudget& c){return c.limitCents>0;});
    if(!hasLimits){
        slides->addWidget(createSlide("good","Budget check","No budget limits set","Set monthly or category limits in Budget & Goals to compare your spending."));
    } else if (allGood) {
        slides->addWidget(createSlide(
            "good", "Budget check",
            "You stayed within every limit",
            hasMonthlyBudget() || !data.categories.isEmpty()
                ? "Every limit you set in Budget & Goals held strong all month. That's a win."
                : "Set limits in Budget & Goals and next month's Wrapped will check them."));
    } else {
        QStringList overLines;
        for (const CategoryTotal &c : stats.overLimit) {
            overLines << QString("<b>%1</b>&nbsp;&nbsp;%2 of %3 (+%4)")
            .arg(c.name.toHtmlEscaped(),
                 formatCurrency(c.spentCents),
                 formatCurrency(c.limitCents),
                 formatCurrency(c.spentCents - c.limitCents));
        }

        const int overCount = stats.overLimit.size();
        QString headline = overCount == 0
                               ? QString("You went over your monthly budget")
                               : QString("You went over in %1 %2")
                                     .arg(overCount)
                                     .arg(plural(overCount, QString("category"), QString("categories")));

        QString detail;
        if (stats.overMonthlyBudget)
            detail = QString("Your total ended up %1 over your %2 monthly budget. ")
                         .arg(formatCurrency(stats.totalSpentCents - data.monthlyBudgetCents),
                              formatCurrency(data.monthlyBudgetCents));
        else if (hasMonthlyBudget())
            detail = QString("But overall, you stayed under your %1 monthly budget. ")
                         .arg(formatCurrency(data.monthlyBudgetCents));
        detail += "Next month's a fresh start.";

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
    const bool hasLimits = hasMonthlyBudget() || std::any_of(data.categories.cbegin(),data.categories.cend(),[](const WrappedCategoryBudget& c){return c.limitCents>0;});
    if(!hasLimits)budgetValue="No limits set";
    else if (stats.overLimit.isEmpty() && !stats.overMonthlyBudget)
        budgetValue = "All limits met";
    else if (!stats.overLimit.isEmpty())
        budgetValue = QString("Over in %1 %2")
                          .arg(stats.overLimit.size())
                          .arg(stats.overLimit.size() == 1 ? QString("category") : QString("categories"));
    else
        budgetValue = "Over monthly budget";

    const QList<QPair<QString, QString>> tiles = {
        {"Total spent",       formatCurrency(stats.totalSpentCents)},
        {"Transactions",      QString::number(stats.transactionCount)},
        {"Top category",      stats.topCategories.isEmpty() ? QString("-") : stats.topCategories.first().name},
        {"Top spot",          stats.topMerchant.name},
        {"Biggest purchase",  formatCurrency(stats.mostExpensive.spentCents()) + " at " + stats.mostExpensive.merchant},
        {"Smallest purchase", formatCurrency(stats.leastExpensive.spentCents()) + " at " + stats.leastExpensive.merchant},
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