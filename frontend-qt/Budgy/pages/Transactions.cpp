#include "Transactions.h"
#include "../network/ApiClient.h"
#include "../components/QtIncludes.h"

#include <QDateTime>
#include <QLocale>
#include <QFrame>
#include <QStyle>
#include <QListView>
#include <QMessageBox>
#include <algorithm>
#include <cmath>

AddTransactionModal::AddTransactionModal(const QJsonArray& categories, QWidget *parent, const Transaction *existing) : QDialog(parent) {
    const bool isEdit = (existing != nullptr);
    setWindowTitle(isEdit ? "Edit Transaction" : "Add Transaction");
    setModal(true);
    setFixedWidth(440);
    setObjectName("txModal");

    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(24, 24, 24, 24);
    mainLayout->setSpacing(14);

    QLabel *title = new QLabel(isEdit ? "Edit Transaction" : "Add Transaction");
    title->setObjectName("modalTitle");
    mainLayout->addWidget(title);

    // Name Field
    QVBoxLayout *nameBox = new QVBoxLayout();
    nameBox->setSpacing(6);
    QLabel *nameLbl = new QLabel("Name");
    nameLbl->setObjectName("modalLabel");
    nameInput = new QLineEdit();
    nameInput->setPlaceholderText("e.g. Metro");
    nameInput->setObjectName("modalInput");nameInput->setProperty("transactionInput","name");nameInput->setMaxLength(200);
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
    amountInput->setObjectName("modalInput");amountInput->setProperty("transactionInput","amount");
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
    categorySelect->addItem("Uncategorized",QVariant());
    for(const auto& value:categories){auto row=value.toObject();categorySelect->addItem(row["name"].toString(),row["id"].toInteger());}
    categorySelect->setProperty("transactionInput","category");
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

    QPushButton *addBtn = new QPushButton(isEdit ? "Save" : "Add");
    addBtn->setObjectName("modalAddBtn");
    addBtn->setCursor(Qt::PointingHandCursor);

    actions->addWidget(cancelBtn);
    actions->addWidget(addBtn);
    mainLayout->addLayout(actions);

    connect(cancelBtn, &QPushButton::clicked, this, &QDialog::reject);
    connect(addBtn, &QPushButton::clicked, this, &AddTransactionModal::handleSubmit);

    // Edit mode: pre-fill the form with the existing transaction's values
    if (isEdit) {
        editingId = existing->id;
        nameInput->setText(existing->name);
        typeSelect->setCurrentIndex(typeSelect->findData(existing->amount < 0 ? "expense" : "income"));
        amountInput->setText(QString::number(std::abs(existing->amount), 'f', 2));
        const int catIndex = categorySelect->findText(existing->category);
        categorySelect->setCurrentIndex(catIndex >= 0 ? catIndex : 0);
        dateInput->setDate(existing->date);
    }
}

// Validates the form and builds the new transaction
void AddTransactionModal::handleSubmit() {
    QString trimmedName = nameInput->text().trimmed();
    if (trimmedName.isEmpty()) {
        errorLabel->setText("Please enter a name.");
        errorLabel->show();
        return;
    }

    bool ok = false;
    double val = amountInput->text().toDouble(&ok);
    if (!ok || !std::isfinite(val) || val <= 0.0 || val>9999999999.99 || qRound64(val*100)==0) {
        errorLabel->setText("Enter an amount between $0.01 and $9,999,999,999.99.");
        errorLabel->show();
        return;
    }

    // Income is positive; purchases are negative
    bool isIncome = (typeSelect->currentData().toString() == "income");
    createdTx.id = editingId;  // keeps the same id when editing
    createdTx.name = trimmedName;
    createdTx.category = categorySelect->currentText();
    createdTx.date = dateInput->date();
    createdTx.amount = isIncome ? val : -val;

    accept();
}

Transaction AddTransactionModal::getNewTransaction() const {
    return createdTx;
}




// Create Transactions page
Transactions::Transactions(QWidget *parent) : QWidget(parent) {
    setObjectName("txPage");
    setupUi();
    applyStyles();
    refreshUI();
    setBusy(true);
    connect(ApiClient::instance(),&ApiClient::sessionChanged,this,[this]{
        ++epoch;++rowsRequest;++categoriesRequest;transactions.clear();categoryOptions={};currentPage=1;currentFilter="All";currentSearch.clear();searchInput->clear();
        rebuildFilters();refreshUI();setBusy(true);backendStatus->setText("Signed out");
        if(ApiClient::instance()->authenticated()){loadCategories();reloadFromServer();}
    });
    connect(ApiClient::instance(),&ApiClient::dataChanged,this,[this]{if(ApiClient::instance()->authenticated()){loadCategories();reloadFromServer();}});
}

// transactio interface
void Transactions::setupUi() {
    QVBoxLayout *pageLayout = new QVBoxLayout(this);
    pageLayout->setContentsMargins(24, 24, 24, 24);
    pageLayout->setSpacing(28);
    auto* serverRow=new QHBoxLayout;
    backendStatus=new QLabel("Sign in to load transactions",this);backendStatus->setObjectName("backendStatus");backendStatus->setTextFormat(Qt::PlainText);backendStatus->setWordWrap(true);
    auto* reload=new QPushButton("Reload",this);reload->setObjectName("txReloadButton");
    serverRow->addWidget(backendStatus,1);serverRow->addWidget(reload);pageLayout->addLayout(serverRow);
    connect(reload,&QPushButton::clicked,this,[this]{loadCategories();reloadFromServer();});

    // tolobar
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

    // filter
    filterLayout = new QHBoxLayout();
    filterLayout->setSpacing(22);
    rebuildFilters();
    pageLayout->addLayout(filterLayout);

    //Transactions card and table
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
    QLabel *hEdit = new QLabel("");
    headLayout->addWidget(hTx, 24);
    headLayout->addWidget(hCat, 10);
    headLayout->addWidget(hDate, 11);
    headLayout->addWidget(hAmt, 10);
    headLayout->addWidget(hEdit, 8);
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

    // Button and search connections
    connect(searchInput, &QLineEdit::textChanged, this, &Transactions::onSearchChanged);
    connect(addBtn, &QPushButton::clicked, this, &Transactions::onOpenAddModal);
    connect(backBtn, &QPushButton::clicked, this, &Transactions::onPrevPage);
    connect(nextBtn, &QPushButton::clicked, this, &Transactions::onNextPage);
}

// Applies the category filter and search, newest first
QVector<Transaction> Transactions::getFilteredTransactions() const {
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

    std::sort(result.begin(), result.end(), [](const Transaction &a, const Transaction &b) {
        return a.date > b.date;
    });

    return result;
}

// Displays filtered and paginated transactions
void Transactions::refreshUI() {
    // Update the selected filter's appearance
    for (QPushButton *btn : filterButtons) {
        btn->setProperty("active", btn->text() == currentFilter);
        btn->style()->unpolish(btn);
        btn->style()->polish(btn);
    }

    // Clear the existing rows
    QLayoutItem *child;
    while ((child = rowsContainerLayout->takeAt(0)) != nullptr) {
        if (child->widget()) {
            child->widget()->hide();child->widget()->deleteLater();
        }
        delete child;
    }

    QVector<Transaction> filtered = getFilteredTransactions();
    int totalPages = std::max(1, static_cast<int>(std::ceil(static_cast<double>(filtered.size()) / PAGE_SIZE)));
    currentPage = std::min(currentPage, totalPages);
    int start = (currentPage - 1) * PAGE_SIZE;
    int end = std::min(start + PAGE_SIZE, static_cast<int>(filtered.size()));

    if (filtered.isEmpty()) {
        // Empty-state message when nothing matches
        QLabel *emptyLbl = new QLabel("No transactions found.");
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

            // Transaction name
            QLabel *nameLbl = new QLabel(t.name);
            nameLbl->setObjectName("txName");nameLbl->setTextFormat(Qt::PlainText);nameLbl->setProperty("transactionId",t.id);

            // Editable category dropdown
            QWidget *catHolder = new QWidget();
            QHBoxLayout *catLayout = new QHBoxLayout(catHolder);
            catLayout->setContentsMargins(0, 0, 0, 0);

            QComboBox *catCombo = new QComboBox();
            catCombo->addItem("Uncategorized",QVariant());
            for(const auto& value:categoryOptions){auto row=value.toObject();catCombo->addItem(row["name"].toString(),row["id"].toInteger());}
            catCombo->setCurrentText(t.category.isEmpty()?"Uncategorized":t.category);
            catCombo->setProperty("transactionId",t.id);catCombo->setEnabled(!busy);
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
            connect(catCombo,&QComboBox::activated,this,[this,txId,catCombo](int index){
                if(busy || !ApiClient::instance()->authenticated())return;
                const auto selected=catCombo->itemData(index);
                setBusy(true);backendStatus->setText("Saving category...");
                ApiClient::instance()->changeTransactionCategory(txId,selected.isValid()?std::optional<qint64>(selected.toLongLong()):std::nullopt,this,
                    [this](const QJsonValue&,const QString& error){
                        if(!error.isEmpty()){backendStatus->setText(error+" Reload before retrying.");return;}
                        reloadFromServer();
                    });
            });
            catLayout->addWidget(catCombo);
            catLayout->addStretch();

            // Transaction date
            QLabel *dateLbl = new QLabel(locale.toString(t.date, "MMM d, yyyy"));
            dateLbl->setObjectName("txDate");

            // Transaction amount
            QLabel *amtLbl = new QLabel(formatAmount(t.amount));
            amtLbl->setObjectName(t.amount < 0 ? "txAmountNeg" : "txAmountPos");

            rowLayout->addWidget(nameLbl, 24);
            rowLayout->addWidget(catHolder, 10);
            rowLayout->addWidget(dateLbl, 11);
            rowLayout->addWidget(amtLbl, 10);

            // Edit button: opens the popup pre-filled with this transaction
            QPushButton *editBtn = new QPushButton("Edit");
            editBtn->setObjectName("txEditBtn");
            editBtn->setCursor(Qt::PointingHandCursor);
            editBtn->setProperty("transactionId", t.id);
            editBtn->setEnabled(!busy);
            connect(editBtn, &QPushButton::clicked, this, [this, txId]() {
                onEditTransaction(txId);
            });
            rowLayout->addWidget(editBtn, 4);

            // Delete button: asks for confirmation, then removes it on the server
            QPushButton *deleteBtn = new QPushButton("Delete");
            deleteBtn->setObjectName("txDeleteBtn");
            deleteBtn->setCursor(Qt::PointingHandCursor);
            deleteBtn->setProperty("transactionId", t.id);
            deleteBtn->setEnabled(!busy);
            connect(deleteBtn, &QPushButton::clicked, this, [this, txId]() {
                onDeleteTransaction(txId);
            });
            rowLayout->addWidget(deleteBtn, 4);

            rowsContainerLayout->addWidget(rowFrame);
        }
    }

    // Update pagination information
    int firstShown = filtered.isEmpty() ? 0 : start + 1;
    footerInfoLabel->setText(QString("Showing %1 to %2 of %3 items")
                                 .arg(firstShown)
                                 .arg(end)
                                 .arg(filtered.size()));

    backBtn->setEnabled(currentPage > 1);
    nextBtn->setEnabled(currentPage < totalPages);
}

// Color used for each category's label
QString Transactions::getCategoryColor(const QString &category) const {
    if (category == "Groceries")    return "#4ccd7a";
    if (category == "Housing")      return "#5b7cff";
    if (category == "Expenses")     return "#ff9f2e";
    if (category == "Income")       return "#9b6cff";
    if (category == "Student Fees") return "#e0559a";
    return "#1d1b20";
}

// Formats amounts as +$125.00 or -$65.00
QString Transactions::formatAmount(double amount) const {
    QString sign = amount < 0 ? "-" : "+";
    QLocale locale(QLocale::English, QLocale::UnitedStates);
    return QString("%1$%2").arg(sign, locale.toString(std::abs(amount), 'f', 2));
}

// Live transaction search
void Transactions::onSearchChanged(const QString &text) {
    currentSearch = text;
    currentPage = 1;
    refreshUI();
}

// Updates the selected category filter
void Transactions::onFilterClicked(const QString &category) {
    currentFilter = category;
    currentPage = 1;
    refreshUI();
}

// Opens the Add Transaction popup
void Transactions::onOpenAddModal() {
    if(busy || !ApiClient::instance()->authenticated())return;
    const auto actionEpoch=epoch;
    AddTransactionModal modal(categoryOptions,this);modal.setStyleSheet(styleSheet());
    if(modal.exec()!=QDialog::Accepted || actionEpoch!=epoch)return;
    const auto row=modal.getNewTransaction();
    setBusy(true);backendStatus->setText("Saving transaction...");
    ApiClient::instance()->createTransaction({row.name,row.date,qRound64(row.amount*100),modal.selectedCategory()},this,
        [this](const QJsonValue&,const QString& error){
            if(!error.isEmpty()){backendStatus->setText(error+" Reload before retrying.");return;}
            currentFilter="All";currentPage=1;reloadFromServer();
        });
}

// Opens the popup in edit mode and saves the changes to the server
void Transactions::onEditTransaction(qint64 txId) {
    if (busy || !ApiClient::instance()->authenticated()) return;
    auto it = std::find_if(transactions.begin(), transactions.end(),
                           [txId](const Transaction &t) { return t.id == txId; });
    if (it == transactions.end()) return;

    const auto actionEpoch = epoch;
    const Transaction existing = *it;  // copy: the list can reload while the popup is open
    AddTransactionModal modal(categoryOptions, this, &existing);
    modal.setStyleSheet(styleSheet());
    if (modal.exec() != QDialog::Accepted || actionEpoch != epoch) return;

    const auto row = modal.getNewTransaction();
    setBusy(true);
    backendStatus->setText("Saving changes...");
    ApiClient::instance()->updateTransaction(txId, {row.name, row.date, qRound64(row.amount * 100), modal.selectedCategory()}, this,
        [this](const QJsonValue&, const QString& error) {
            if (!error.isEmpty()) { backendStatus->setText(error + " Reload before retrying."); return; }
            reloadFromServer();
        });
}

// Confirms, then deletes the transaction on the server and reloads the list
void Transactions::onDeleteTransaction(qint64 txId) {
    if (busy || !ApiClient::instance()->authenticated()) return;
    auto it = std::find_if(transactions.begin(), transactions.end(),
                           [txId](const Transaction &t) { return t.id == txId; });
    if (it == transactions.end()) return;

    const auto actionEpoch = epoch;
    const QString name = it->name;  // copy: the list can reload while the popup is open
    const auto answer = QMessageBox::question(this, "Delete Transaction",
        QString("Delete \"%1\"? This cannot be undone.").arg(name),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (answer != QMessageBox::Yes || actionEpoch != epoch) return;

    setBusy(true);
    backendStatus->setText("Deleting transaction...");
    ApiClient::instance()->deleteTransaction(txId, this,
        [this](const QJsonValue&, const QString& error) {
            if (!error.isEmpty()) { backendStatus->setText(error + " Reload before retrying."); return; }
            reloadFromServer();
        });
}

// Previous page
void Transactions::onPrevPage() {
    if (currentPage > 1) {
        currentPage--;
        refreshUI();
    }
}

// Next page
void Transactions::onNextPage() {
    currentPage++;
    refreshUI();
}


void Transactions::applyStyles() {
    setStyleSheet(R"(
        QWidget#txPage {
            background-color: #f8f7fa;
            font-family: "Poppins", "Inter", "Segoe UI", sans-serif;
            color: #1d1b20;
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
        QPushButton#txEditBtn {
            background-color: #ece6f0;
            color: #2b35d9;
            border: none;
            border-radius: 8px;
            padding: 6px 14px;
            font-size: 14px;
            font-weight: 500;
        }
        QPushButton#txEditBtn:hover {
            background-color: #ddd4e6;
        }
        QPushButton#txEditBtn:disabled {
            color: #bdbdbd;
        }
        QPushButton#txDeleteBtn {
            background-color: #fdecec;
            color: #c62828;
            border: none;
            border-radius: 8px;
            padding: 6px 14px;
            font-size: 14px;
            font-weight: 500;
        }
        QPushButton#txDeleteBtn:hover {
            background-color: #f8d7d7;
        }
        QPushButton#txDeleteBtn:disabled {
            color: #bdbdbd;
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
        QComboBox#modalInput QAbstractItemView {
            background-color: #ffffff;
            color: #000000;
            border: 1px solid #d6d6de;
            selection-background-color: #ece6f0;
            selection-color: #000000;
            outline: 0;
        }
        QComboBox#modalInput QAbstractItemView::item {
            min-height: 28px;
            padding: 4px 8px;
            color: #000000;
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
std::optional<qint64> AddTransactionModal::selectedCategory() const {
    const auto id=categorySelect->currentData();return id.isValid()?std::optional<qint64>(id.toLongLong()):std::nullopt;
}
void Transactions::setBusy(bool value){
    busy=value;if(auto* add=findChild<QPushButton*>("txAddBtn"))add->setEnabled(!value && ApiClient::instance()->authenticated());
    for(auto* combo:findChildren<QComboBox*>())if(combo->property("transactionId").isValid())combo->setEnabled(!value);
    for(auto* btn:findChildren<QPushButton*>("txEditBtn"))btn->setEnabled(!value);
    for(auto* btn:findChildren<QPushButton*>("txDeleteBtn"))btn->setEnabled(!value);
}
void Transactions::rebuildFilters(){
    filterButtons.clear();
    while(auto* item=filterLayout->takeAt(0)){if(auto* widget=item->widget()){widget->hide();widget->deleteLater();}delete item;}
    QStringList names{"All","Uncategorized"};for(const auto& value:categoryOptions)names.append(value.toObject()["name"].toString());
    for(const auto& name:names){auto* button=new QPushButton(name);button->setObjectName("txChip");button->setProperty("active",name==currentFilter);
        connect(button,&QPushButton::clicked,this,[this,name]{onFilterClicked(name);});filterButtons.append(button);filterLayout->addWidget(button);}
    filterLayout->addStretch();
}
void Transactions::loadCategories(){
    if(!ApiClient::instance()->authenticated())return;
    const auto request=++categoriesRequest;
    ApiClient::instance()->listCategories(this,[this,request](const QJsonValue& value,const QString& error){
        if(request!=categoriesRequest)return;
        if(!error.isEmpty()){backendStatus->setText(error);return;}
        categoryOptions=value.toArray();rebuildFilters();refreshUI();
    });
}
void Transactions::reloadFromServer(){
    if(!ApiClient::instance()->authenticated())return;
    const auto request=++rowsRequest;setBusy(true);backendStatus->setText("Loading transactions...");
    ApiClient::instance()->listTransactions(100,0,this,[this,request](const QJsonValue& value,const QString& error){
        if(request!=rowsRequest)return;
        if(!error.isEmpty()){transactions.clear();refreshUI();backendStatus->setText(error);return;}
        transactions.clear();for(const auto& value:value.toArray()){
            auto row=value.toObject();QString category=row["category"].toString();if(category.isEmpty())category="Uncategorized";
            transactions.append({row["id"].toInteger(),row["name"].toString(),category,QDate::fromString(row["date"].toString(),Qt::ISODate),row["amount_cents"].toInteger()/100.0});
        }
        setBusy(false);refreshUI();backendStatus->setText(QString("Live backend · %1 · latest %2 records (limit 100)").arg(ApiClient::instance()->username()).arg(transactions.size()));
    });
}
