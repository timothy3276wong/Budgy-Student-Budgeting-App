#include "transactionspage.h"
#include <QDateTime>
#include <QLocale>
#include <QFrame>
#include <QStyle>
#include <algorithm>
#include <cmath>

static const QStringList CATEGORIES = {
    "Income", "Expenses", "Student Fees", "Groceries", "Housing"
};

static const QStringList FILTERS = {
    "All", "Income", "Expenses", "Student Fees", "Groceries", "Housing"
};


AddTransactionModal::AddTransactionModal(QWidget *parent) : QDialog(parent) {
    setWindowTitle("Add Transaction");
    setModal(true);
    setFixedWidth(440);
    setObjectName("txModal");

    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(24, 24, 24, 24);
    mainLayout->setSpacing(14);

    QLabel *title = new QLabel("Add Transaction");
    title->setObjectName("modalTitle");
    mainLayout->addWidget(title);

    // Name Field
    QVBoxLayout *nameBox = new QVBoxLayout();
    nameBox->setSpacing(6);
    QLabel *nameLbl = new QLabel("Name");
    nameLbl->setObjectName("modalLabel");
    nameInput = new QLineEdit();
    nameInput->setPlaceholderText("e.g. Metro");
    nameInput->setObjectName("modalInput");
    nameBox->addWidget(nameLbl);
    nameBox->addWidget(nameInput);
    mainLayout->addLayout(nameBox);

    // Row 1: Type & Amount
    QHBoxLayout *row1 = new QHBoxLayout();
    row1->setSpacing(12);

    QVBoxLayout *typeBox = new QVBoxLayout();
    typeBox->setSpacing(6);
    QLabel *typeLbl = new QLabel("Type");
    typeLbl->setObjectName("modalLabel");
    typeSelect = new QComboBox();
    typeSelect->addItem("Purchase", "expense");
    typeSelect->addItem("Income", "income");
    typeSelect->setObjectName("modalInput");
    typeBox->addWidget(typeLbl);
    typeBox->addWidget(typeSelect);

    QVBoxLayout *amountBox = new QVBoxLayout();
    amountBox->setSpacing(6);
    QLabel *amountLbl = new QLabel("Amount ($)");
    amountLbl->setObjectName("modalLabel");
    amountInput = new QLineEdit();
    amountInput->setPlaceholderText("0.00");
    amountInput->setObjectName("modalInput");
    amountBox->addWidget(amountLbl);
    amountBox->addWidget(amountInput);

    row1->addLayout(typeBox, 1);
    row1->addLayout(amountBox, 1);
    mainLayout->addLayout(row1);

    // Row 2: Category & Date
    QHBoxLayout *row2 = new QHBoxLayout();
    row2->setSpacing(12);

    QVBoxLayout *catBox = new QVBoxLayout();
    catBox->setSpacing(6);
    QLabel *catLbl = new QLabel("Category");
    catLbl->setObjectName("modalLabel");
    categorySelect = new QComboBox();
    categorySelect->addItems(CATEGORIES);
    categorySelect->setCurrentText("Groceries");
    categorySelect->setObjectName("modalInput");
    catBox->addWidget(catLbl);
    catBox->addWidget(categorySelect);

    QVBoxLayout *dateBox = new QVBoxLayout();
    dateBox->setSpacing(6);
    QLabel *dateLbl = new QLabel("Date");
    dateLbl->setObjectName("modalLabel");
    dateInput = new QDateEdit(QDate::currentDate());
    dateInput->setCalendarPopup(true);
    dateInput->setDisplayFormat("yyyy-MM-dd");
    dateInput->setObjectName("modalInput");
    dateBox->addWidget(dateLbl);
    dateBox->addWidget(dateInput);

    row2->addLayout(catBox, 1);
    row2->addLayout(dateBox, 1);
    mainLayout->addLayout(row2);

    // Error Message Label
    errorLabel = new QLabel();
    errorLabel->setObjectName("modalError");
    errorLabel->hide();
    mainLayout->addWidget(errorLabel);

    // Cancel & Add Buttons
    QHBoxLayout *actions = new QHBoxLayout();
    actions->addStretch();
    actions->setSpacing(10);

    QPushButton *cancelBtn = new QPushButton("Cancel");
    cancelBtn->setObjectName("txBtnSecondary");
    cancelBtn->setCursor(Qt::PointingHandCursor);

    QPushButton *addBtn = new QPushButton("Add");
    addBtn->setObjectName("modalAddBtn");
    addBtn->setCursor(Qt::PointingHandCursor);

    actions->addWidget(cancelBtn);
    actions->addWidget(addBtn);
    mainLayout->addLayout(actions);

    connect(cancelBtn, &QPushButton::clicked, this, &QDialog::reject);
    connect(addBtn, &QPushButton::clicked, this, &AddTransactionModal::handleSubmit);
}

void AddTransactionModal::handleSubmit() {
    QString trimmedName = nameInput->text().trimmed();
    if (trimmedName.isEmpty()) {
        errorLabel->setText("Please enter a name.");
        errorLabel->show();
        return;
    }

    bool ok = false;
    double val = amountInput->text().toDouble(&ok);
    if (!ok || val <= 0.0) {
        errorLabel->setText("Please enter an amount greater than 0.");
        errorLabel->show();
        return;
    }

    // Store money as whole cents. Round instead of truncating:
    // 19.99 * 100 is 1998.9999999999998 in binary floating point.
    qint64 cents = qRound64(val * 100.0);
    if (cents <= 0) {
        errorLabel->setText("Please enter an amount of at least $0.01.");
        errorLabel->show();
        return;
    }

    bool isIncome = (typeSelect->currentData().toString() == "income");
    createdTx.id = 0;   // assigned by the backend
    createdTx.name = trimmedName;
    createdTx.category = categorySelect->currentText();
    createdTx.date = dateInput->date();
    createdTx.amountCents = isIncome ? cents : -cents;

    accept();
}

Transaction AddTransactionModal::getNewTransaction() const {
    return createdTx;
}


TransactionsPage::TransactionsPage(QWidget *parent) : QWidget(parent) {
    setObjectName("txPage");

    api = new BudgyApi(QUrl("http://localhost:18080"), this);
    connect(api, &BudgyApi::categoriesLoaded,   this, &TransactionsPage::onCategoriesLoaded);
    connect(api, &BudgyApi::transactionsLoaded, this, &TransactionsPage::onTransactionsLoaded);
    connect(api, &BudgyApi::transactionAdded,   this, &TransactionsPage::onTransactionAdded);
    connect(api, &BudgyApi::requestFailed,      this, &TransactionsPage::onRequestFailed);
    // A category change was shown immediately; if saving it failed, reload to undo it
    connect(api, &BudgyApi::transactionUpdateFailed, api, &BudgyApi::fetchTransactions);

    setupUi();
    applyStyles();
    refreshUI();   // shows "Loading..." until the backend answers

    api->fetchCategories();
    api->fetchTransactions();
}

// ---------- Backend responses ----------

void TransactionsPage::onCategoriesLoaded(const QVector<Category> &categories) {
    categoryIds.clear();
    for (const Category &c : categories)
        categoryIds.insert(c.name, c.id);
}

void TransactionsPage::onTransactionsLoaded(const QVector<Transaction> &list) {
    loading = false;
    transactions = list;
    refreshUI();
}

void TransactionsPage::onTransactionAdded(qint64) {
    statusLabel->hide();
    currentFilter = "All";
    currentPage = 1;
    api->fetchTransactions();   // reload so the list matches the database
}

void TransactionsPage::onRequestFailed(const QString &message) {
    loading = false;
    statusLabel->setText(message);
    statusLabel->show();
    refreshUI();
}

void TransactionsPage::onCategoryChanged(qint64 txId, const QString &newCategory) {
    if (!categoryIds.contains(newCategory)) {
        onRequestFailed(QString("Category \"%1\" isn't known to the backend.").arg(newCategory));
        return;
    }
    int newId = categoryIds.value(newCategory);

    // Update locally right away so the UI feels instant, then save it.
    for (Transaction &item : transactions) {
        if (item.id == txId) {
            item.category = newCategory;
            item.categoryId = newId;
            break;
        }
    }
    refreshUI();
    api->setTransactionCategory(txId, newId);
}

void TransactionsPage::setupUi() {
    QVBoxLayout *pageLayout = new QVBoxLayout(this);
    pageLayout->setContentsMargins(24, 24, 24, 24);
    pageLayout->setSpacing(28);

    // 0. STATUS BANNER (backend errors)
    statusLabel = new QLabel();
    statusLabel->setObjectName("txStatus");
    statusLabel->setWordWrap(true);
    statusLabel->hide();
    pageLayout->addWidget(statusLabel);

    // 1. TOOLBAR (Search Bar + Add Button)
    QHBoxLayout *toolbarLayout = new QHBoxLayout();
    toolbarLayout->addStretch();
    toolbarLayout->setSpacing(28);

    QFrame *searchContainer = new QFrame();
    searchContainer->setObjectName("txSearch");
    searchContainer->setFixedSize(285, 50);
    QHBoxLayout *searchLayout = new QHBoxLayout(searchContainer);
    searchLayout->setContentsMargins(18, 0, 18, 0);

    searchInput = new QLineEdit();
    searchInput->setPlaceholderText("Search Transactions");
    searchInput->setObjectName("txSearchInput");
    searchLayout->addWidget(searchInput);

    QPushButton *addBtn = new QPushButton("+ Add Transaction");
    addBtn->setObjectName("txAddBtn");
    addBtn->setFixedHeight(50);
    addBtn->setCursor(Qt::PointingHandCursor);

    toolbarLayout->addWidget(searchContainer);
    toolbarLayout->addWidget(addBtn);
    pageLayout->addLayout(toolbarLayout);

    // 2. FILTER CHIPS
    filterLayout = new QHBoxLayout();
    filterLayout->setSpacing(22);
    for (const QString &f : FILTERS) {
        QPushButton *chip = new QPushButton(f);
        chip->setObjectName("txChip");
        chip->setProperty("active", f == currentFilter);
        chip->setCursor(Qt::PointingHandCursor);
        connect(chip, &QPushButton::clicked, this, [this, f]() {
            onFilterClicked(f);
        });
        filterButtons.append(chip);
        filterLayout->addWidget(chip);
    }
    filterLayout->addStretch();
    pageLayout->addLayout(filterLayout);

    // 3. TRANSACTIONS CARD & TABLE
    QFrame *card = new QFrame();
    card->setObjectName("txCard");
    QVBoxLayout *cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(0, 0, 0, 0);
    cardLayout->setSpacing(0);

    QLabel *cardTitle = new QLabel("Recent Transactions");
    cardTitle->setObjectName("txCardTitle");
    cardLayout->addWidget(cardTitle);

    // Table Header
    QFrame *headerRow = new QFrame();
    headerRow->setObjectName("txRowHead");
    headerRow->setMinimumHeight(44);
    QHBoxLayout *headLayout = new QHBoxLayout(headerRow);
    headLayout->setContentsMargins(34, 0, 30, 0);

    QLabel *hTx = new QLabel("Transaction");
    QLabel *hCat = new QLabel("Category");
    QLabel *hDate = new QLabel("Date");
    QLabel *hAmt = new QLabel("Amount");
    headLayout->addWidget(hTx, 24);
    headLayout->addWidget(hCat, 10);
    headLayout->addWidget(hDate, 11);
    headLayout->addWidget(hAmt, 10);
    cardLayout->addWidget(headerRow);

    // Table Rows Container
    QWidget *rowsWidget = new QWidget();
    rowsContainerLayout = new QVBoxLayout(rowsWidget);
    rowsContainerLayout->setContentsMargins(18, 0, 18, 0);
    rowsContainerLayout->setSpacing(0);
    cardLayout->addWidget(rowsWidget);

    // Pagination Footer
    QFrame *footer = new QFrame();
    footer->setObjectName("txFooter");
    QHBoxLayout *footerLayout = new QHBoxLayout(footer);
    footerLayout->setContentsMargins(24, 14, 24, 14);

    footerInfoLabel = new QLabel();
    footerInfoLabel->setObjectName("txFooterLabel");

    QHBoxLayout *pagerLayout = new QHBoxLayout();
    pagerLayout->setSpacing(22);
    backBtn = new QPushButton("Back");
    backBtn->setObjectName("txPagerBtn");
    backBtn->setCursor(Qt::PointingHandCursor);

    nextBtn = new QPushButton("Next");
    nextBtn->setObjectName("txPagerBtn");
    nextBtn->setCursor(Qt::PointingHandCursor);

    pagerLayout->addWidget(backBtn);
    pagerLayout->addWidget(nextBtn);

    footerLayout->addWidget(footerInfoLabel);
    footerLayout->addStretch();
    footerLayout->addLayout(pagerLayout);
    cardLayout->addWidget(footer);

    pageLayout->addWidget(card);
    pageLayout->addStretch();

    // Connect signals and slots
    connect(searchInput, &QLineEdit::textChanged, this, &TransactionsPage::onSearchChanged);
    connect(addBtn, &QPushButton::clicked, this, &TransactionsPage::onOpenAddModal);
    connect(backBtn, &QPushButton::clicked, this, &TransactionsPage::onPrevPage);
    connect(nextBtn, &QPushButton::clicked, this, &TransactionsPage::onNextPage);
}

QVector<Transaction> TransactionsPage::getFilteredTransactions() const {
    QString q = currentSearch.trimmed().toLower();
    QVector<Transaction> result;

    for (const Transaction &t : transactions) {
        if (currentFilter != "All" && t.category != currentFilter) {
            continue;
        }
        if (!q.isEmpty() &&
            !t.name.toLower().contains(q) &&
            !t.category.toLower().contains(q)) {
            continue;
        }
        result.append(t);
    }

    // Newest first; same-day transactions newest-added first (matches the backend)
    std::sort(result.begin(), result.end(), [](const Transaction &a, const Transaction &b) {
        if (a.date != b.date) return a.date > b.date;
        return a.id > b.id;
    });

    return result;
}

void TransactionsPage::refreshUI() {
    for (QPushButton *btn : filterButtons) {
        btn->setProperty("active", btn->text() == currentFilter);
        btn->style()->unpolish(btn);
        btn->style()->polish(btn);
    }

    QLayoutItem *child;
    while ((child = rowsContainerLayout->takeAt(0)) != nullptr) {
        if (child->widget()) {
            child->widget()->deleteLater();
        }
        delete child;
    }

    QVector<Transaction> filtered = getFilteredTransactions();
    int totalPages = std::max(1, static_cast<int>(std::ceil(static_cast<double>(filtered.size()) / PAGE_SIZE)));
    currentPage = std::min(currentPage, totalPages);
    int start = (currentPage - 1) * PAGE_SIZE;
    int end = std::min(start + PAGE_SIZE, static_cast<int>(filtered.size()));

    if (filtered.isEmpty()) {
        QLabel *emptyLbl = new QLabel(loading ? "Loading transactions..." : "No transactions found.");
        emptyLbl->setObjectName("txEmpty");
        emptyLbl->setAlignment(Qt::AlignCenter);
        rowsContainerLayout->addWidget(emptyLbl);
    } else {
        QLocale locale(QLocale::English, QLocale::UnitedStates);

        for (int i = start; i < end; ++i) {
            const Transaction &t = filtered[i];

            QFrame *rowFrame = new QFrame();
            rowFrame->setObjectName("txRow");
            rowFrame->setMinimumHeight(54);
            QHBoxLayout *rowLayout = new QHBoxLayout(rowFrame);
            rowLayout->setContentsMargins(6, 0, 6, 0);

            QLabel *nameLbl = new QLabel(t.name);
            nameLbl->setObjectName("txName");

            QWidget *catHolder = new QWidget();
            QHBoxLayout *catLayout = new QHBoxLayout(catHolder);
            catLayout->setContentsMargins(0, 0, 0, 0);

            QComboBox *catCombo = new QComboBox();
            catCombo->addItems(CATEGORIES);
            if (!CATEGORIES.contains(t.category))
                catCombo->insertItem(0, t.category);   // e.g. "Uncategorized"
            catCombo->setCurrentText(t.category);
            catCombo->setCursor(Qt::PointingHandCursor);
            QString catColor = getCategoryColor(t.category);
            catCombo->setStyleSheet(QString(
                                        "QComboBox {"
                                        "  color: %1; font-weight: 600; font-size: 14px;"
                                        "  background: transparent; border: 1px solid transparent;"
                                        "  border-radius: 12px; padding: 4px 8px;"
                                        "}"
                                        "QComboBox:hover { background: rgba(0, 0, 0, 0.05); }"
                                        ).arg(catColor));

            qint64 txId = t.id;
            connect(catCombo, &QComboBox::currentTextChanged, this, [this, txId](const QString &newCat) {
                onCategoryChanged(txId, newCat);
            });
            catLayout->addWidget(catCombo);
            catLayout->addStretch();

            QLabel *dateLbl = new QLabel(locale.toString(t.date, "MMM d, yyyy"));
            dateLbl->setObjectName("txDate");

            QLabel *amtLbl = new QLabel(formatAmount(t.amountCents));
            amtLbl->setObjectName(t.amountCents < 0 ? "txAmountNeg" : "txAmountPos");

            rowLayout->addWidget(nameLbl, 24);
            rowLayout->addWidget(catHolder, 10);
            rowLayout->addWidget(dateLbl, 11);
            rowLayout->addWidget(amtLbl, 10);

            rowsContainerLayout->addWidget(rowFrame);
        }
    }

    int firstShown = filtered.isEmpty() ? 0 : start + 1;
    footerInfoLabel->setText(QString("Showing %1 to %2 of %3 items")
                                 .arg(firstShown)
                                 .arg(end)
                                 .arg(filtered.size()));

    backBtn->setEnabled(currentPage > 1);
    nextBtn->setEnabled(currentPage < totalPages);
}

QString TransactionsPage::getCategoryColor(const QString &category) const {
    if (category == "Groceries")    return "#4ccd7a";
    if (category == "Housing")      return "#5b7cff";
    if (category == "Expenses")     return "#ff9f2e";
    if (category == "Income")       return "#9b6cff";
    if (category == "Student Fees") return "#e0559a";
    return "#1d1b20";
}

// -320000 -> "-$3,200.00". Integer math only, so no rounding errors.
QString TransactionsPage::formatAmount(qint64 amountCents) const {
    QString sign = amountCents < 0 ? "-" : "+";
    qint64 abs = amountCents < 0 ? -amountCents : amountCents;
    QLocale locale(QLocale::English, QLocale::UnitedStates);
    return QString("%1$%2.%3")
        .arg(sign, locale.toString(abs / 100))
        .arg(abs % 100, 2, 10, QChar('0'));
}

void TransactionsPage::onSearchChanged(const QString &text) {
    currentSearch = text;
    currentPage = 1;
    refreshUI();
}

void TransactionsPage::onFilterClicked(const QString &category) {
    currentFilter = category;
    currentPage = 1;
    refreshUI();
}

void TransactionsPage::onOpenAddModal() {
    AddTransactionModal modal(this);
    modal.setStyleSheet(this->styleSheet());
    if (modal.exec() == QDialog::Accepted) {
        Transaction tx = modal.getNewTransaction();
        tx.categoryId = categoryIds.value(tx.category, 0);
        if (tx.categoryId == 0) {
            onRequestFailed("Categories haven't loaded from the backend yet. Try again in a moment.");
            api->fetchCategories();
            return;
        }
        api->addTransaction(tx);   // list reloads in onTransactionAdded
    }
}

void TransactionsPage::onPrevPage() {
    if (currentPage > 1) {
        currentPage--;
        refreshUI();
    }
}

void TransactionsPage::onNextPage() {
    currentPage++;
    refreshUI();
}






void TransactionsPage::applyStyles() {
    setStyleSheet(R"(
        QWidget#txPage {
            background-color: #f8f7fa;
            font-family: "Poppins", "Inter", "Segoe UI", sans-serif;
            color: #1d1b20;
        }
        QLabel#txStatus {
            background-color: #fdecec;
            color: #b42318;
            border: 1px solid #f5c2c0;
            border-radius: 8px;
            padding: 10px 14px;
            font-size: 14px;
        }
        QFrame#txSearch {
            background-color: #ece6f0;
            border-radius: 14px;
        }
        QLineEdit#txSearchInput {
            border: none;
            background: transparent;
            font-size: 14px;
            color: #1d1b20;
        }
        QPushButton#txAddBtn {
            background-color: #2b35d9;
            color: #ffffff;
            border: none;
            border-radius: 10px;
            padding: 0 20px;
            font-size: 18px;
            font-weight: 500;
        }
        QPushButton#txAddBtn:hover {
            background-color: #3843ec;
        }
        QPushButton#txChip {
            background-color: #ffffff;
            border: none;
            border-radius: 20px;
            padding: 10px 24px;
            font-size: 16px;
            color: #1d1b20;
        }
        QPushButton#txChip:hover {
            background-color: #f3f3f8;
        }
        QPushButton#txChip[active="true"] {
            background-color: #8ec5f5;
            color: #ffffff;
            padding: 10px 16px;
        }
        QFrame#txCard {
            background-color: #ffffff;
            border-radius: 8px;
            border: 1px solid #e4e4e4;
        }
        QLabel#txCardTitle {
            padding: 20px 24px 14px 24px;
            font-size: 17px;
            font-weight: 600;
            color: #1d1b20;
        }
        QFrame#txRowHead {
            background-color: #f5f5f5;
        }
        QFrame#txRowHead QLabel {
            color: #8a8a8a;
            font-size: 15px;
        }
        QFrame#txRow {
            border-bottom: 1px solid #e4e4e4;
        }
        QLabel#txName {
            font-size: 15px;
            padding-left: 14px;
            color: #1d1b20;
        }
        QLabel#txDate {
            color: #8a8a8a;
            font-size: 15px;
        }
        QLabel#txAmountNeg {
            font-family: "JetBrains Mono", "Courier New", monospace;
            font-weight: 600;
            font-size: 15px;
            color: #e5484d;
        }
        QLabel#txAmountPos {
            font-family: "JetBrains Mono", "Courier New", monospace;
            font-weight: 600;
            font-size: 15px;
            color: #3ccf4e;
        }
        QLabel#txEmpty {
            color: #8a8a8a;
            padding: 32px 0;
            font-size: 15px;
        }
        QFrame#txFooter {
            background-color: #f5f5f5;
            border-bottom-left-radius: 8px;
            border-bottom-right-radius: 8px;
        }
        QLabel#txFooterLabel {
            color: #8a8a8a;
            font-size: 15px;
        }
        QPushButton#txPagerBtn {
            background-color: #ffffff;
            border: 1px solid #e4e4e4;
            border-radius: 6px;
            padding: 8px 18px;
            font-size: 14px;
            color: #1d1b20;
        }
        QPushButton#txPagerBtn:disabled {
            color: #bdbdbd;
            background-color: #fafafa;
        }
        QDialog#txModal {
            background-color: #ffffff;
        }
        QLabel#modalTitle {
            font-size: 20px;
            font-weight: 600;
            color: #1d1b20;
        }
        QLabel#modalLabel {
            font-size: 13px;
            color: #555555;
        }
        QLineEdit#modalInput, QComboBox#modalInput, QDateEdit#modalInput {
            border: 1px solid #d6d6de;
            border-radius: 8px;
            padding: 8px 10px;
            font-size: 14px;
            background: #ffffff;
            color: #1d1b20;
        }
        QLabel#modalError {
            color: #e5484d;
            font-size: 13px;
        }
        QPushButton#modalAddBtn {
            background-color: #2b35d9;
            color: #ffffff;
            border: none;
            border-radius: 10px;
            padding: 0 20px;
            height: 40px;
            font-size: 15px;
        }
        QPushButton#txBtnSecondary {
            background-color: #f1f1f6;
            color: #1d1b20;
            border: none;
            border-radius: 10px;
            padding: 0 18px;
            height: 40px;
            font-size: 15px;
        }
    )");
}