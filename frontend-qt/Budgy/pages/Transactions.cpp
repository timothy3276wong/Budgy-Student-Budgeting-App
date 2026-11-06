#include "../network/ApiClient.h"
#include <QJsonArray>
#include <QJsonObject>
#include <cmath>

#include "Transactions.h"
#include "../components/QtIncludes.h"

// Transaction categories and filters
static const QStringList CATEGORIES = {
    "Uncategorized", "Income", "Expenses", "Student Fees", "Groceries", "Housing"
};

static const QStringList FILTERS = {
    "All", "Income", "Expenses", "Student Fees",
    "Groceries", "Housing"
};

// Creates the Transactions page
Transactions::Transactions(QWidget *parent)
    : QWidget(parent)
{
    setObjectName("transactionsPage");

    setupUI();
    connect(ApiClient::instance(),&ApiClient::sessionChanged,this,[this] {
        categoryOptions={};transactions.clear();currentPage=1;currentFilter="All";currentSearch.clear();
        searchInput->clear();updateFilterButtons();refreshTransactions();
        if(ApiClient::instance()->authenticated()) {loadCategories();reloadFromServer();}
        else backendStatus->setText("Signed out");
    });
    connect(ApiClient::instance(),&ApiClient::dataChanged,this,[this] {loadCategories();reloadFromServer();});
    refreshTransactions();
}

void Transactions::loadCategories() {
    if(!ApiClient::instance()->authenticated()) {categoryOptions={};return;}
    ApiClient::instance()->listCategories(this,[this](const QJsonValue& value,const QString& error) {
        if(!error.isEmpty()) {backendStatus->setText(error);return;}
        categoryOptions=value.toArray();refreshTransactions();
    });
}

// Fetch actual owner-scoped rows. The existing UI keeps its local search/paging.
void Transactions::reloadFromServer() {
    backendStatus->setText("Loading from " + ApiClient::instance()->baseUrl());
    ApiClient::instance()->listTransactions(100,0,this,
        [this](const QJsonValue& value,const QString& error) {
            if(!error.isEmpty()) {backendStatus->setText(error);return;}
            transactions.clear();
            for(const auto& entry:value.toArray()) {
                auto row=entry.toObject();
                transactions.append({row["id"].toInteger(),row["name"].toString(),
                    row["category"].toString("Uncategorized"),QDate::fromString(row["date"].toString(),Qt::ISODate),
                    row["amount_cents"].toInteger()/100.0});
            }
            backendStatus->setText(QString("Live backend · %1 · %2 · latest %3 records (limit 100)")
                .arg(ApiClient::instance()->username(),ApiClient::instance()->role()).arg(transactions.size()));
            refreshTransactions();
        });
}

// Builds the Transactions interface
void Transactions::setupUI()
{
    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(24, 24, 24, 24);
    mainLayout->setSpacing(28);

    // Search and Add Transaction toolbar
    QHBoxLayout *toolbar = new QHBoxLayout();
    toolbar->setSpacing(28);
    toolbar->addStretch();

    searchInput = new QLineEdit(this);
    searchInput->setObjectName("txSearch");
    searchInput->setPlaceholderText("Search Transactions");
    searchInput->setFixedSize(285, 50);
    toolbar->addWidget(searchInput);

    QPushButton *addButton = new QPushButton("+ Add Transaction", this);
    addButton->setObjectName("txAddButton");
    addButton->setFixedHeight(50);
    addButton->setCursor(Qt::PointingHandCursor);
    toolbar->addWidget(addButton);

    QPushButton *reloadButton=new QPushButton("Refresh from server",this);
    toolbar->addWidget(reloadButton);
    connect(reloadButton,&QPushButton::clicked,this,&Transactions::reloadFromServer);
    mainLayout->addLayout(toolbar);
    backendStatus=new QLabel("Sign in to load your transactions",this);
    backendStatus->setObjectName("backendStatus");backendStatus->setWordWrap(true);
    mainLayout->addWidget(backendStatus);

    // Category filter buttons
    QHBoxLayout *filtersLayout = new QHBoxLayout();
    filtersLayout->setSpacing(14);

    for (const QString &category : FILTERS) {
        QPushButton *button = new QPushButton(category, this);
        button->setObjectName("txFilter");
        button->setProperty("active", category == currentFilter);
        button->setCursor(Qt::PointingHandCursor);

        filterButtons.append(button);
        filtersLayout->addWidget(button);

        connect(button, &QPushButton::clicked,
                this, [this, category]() {
                    updateFilter(category);
                });
    }

    filtersLayout->addStretch();
    mainLayout->addLayout(filtersLayout);

    // Recent Transactions card
    QFrame *card = new QFrame(this);
    card->setObjectName("txCard");

    QVBoxLayout *cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(0, 0, 0, 0);
    cardLayout->setSpacing(0);

    QLabel *cardTitle = new QLabel("Recent Transactions", card);
    cardTitle->setObjectName("txCardTitle");
    cardLayout->addWidget(cardTitle);

    // Transactions table
    transactionTable = new QTableWidget(card);
    transactionTable->setObjectName("txTable");
    transactionTable->setColumnCount(4);
    transactionTable->setHorizontalHeaderLabels({
        "Transaction", "Category", "Date", "Amount"
    });

    transactionTable->setRowCount(0);
    transactionTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    transactionTable->setSelectionMode(QAbstractItemView::NoSelection);
    transactionTable->setFocusPolicy(Qt::NoFocus);
    transactionTable->setShowGrid(false);
    transactionTable->verticalHeader()->hide();

    transactionTable->horizontalHeader()->setSectionResizeMode(
        0, QHeaderView::Stretch
    );
    transactionTable->horizontalHeader()->setSectionResizeMode(
        1, QHeaderView::Stretch
    );
    transactionTable->horizontalHeader()->setSectionResizeMode(
        2, QHeaderView::Stretch
    );
    transactionTable->horizontalHeader()->setSectionResizeMode(
        3, QHeaderView::Stretch
    );

    transactionTable->horizontalHeader()->setFixedHeight(44);
    transactionTable->verticalHeader()->setDefaultSectionSize(54);

    cardLayout->addWidget(transactionTable);

    // Pagination footer
    QWidget *footer = new QWidget(card);
    footer->setObjectName("txFooter");

    QHBoxLayout *footerLayout = new QHBoxLayout(footer);
    footerLayout->setContentsMargins(24, 14, 24, 14);

    paginationLabel = new QLabel(footer);
    paginationLabel->setObjectName("txPagination");
    footerLayout->addWidget(paginationLabel);

    footerLayout->addStretch();

    backButton = new QPushButton("Back", footer);
    backButton->setObjectName("txPagerButton");

    nextButton = new QPushButton("Next", footer);
    nextButton->setObjectName("txPagerButton");

    footerLayout->addWidget(backButton);
    footerLayout->addSpacing(12);
    footerLayout->addWidget(nextButton);

    cardLayout->addWidget(footer);
    mainLayout->addWidget(card);

    mainLayout->addStretch();

    // Button and search connections
    connect(searchInput, &QLineEdit::textChanged,
            this, &Transactions::updateSearch);

    connect(addButton, &QPushButton::clicked,
            this, &Transactions::openAddTransaction);

    connect(backButton, &QPushButton::clicked,
            this, &Transactions::previousPage);

    connect(nextButton, &QPushButton::clicked,
            this, &Transactions::nextPage);
}

// Live transaction search
void Transactions::updateSearch(const QString &text)
{
    currentSearch = text.trimmed();
    currentPage = 1;
    refreshTransactions();
}

// Updates the selected category filter
void Transactions::updateFilter(const QString &category)
{
    currentFilter = category;
    currentPage = 1;

    updateFilterButtons();
    refreshTransactions();
}

// Updates the selected filter's appearance
void Transactions::updateFilterButtons()
{
    for (QPushButton *button : filterButtons) {
        bool active = button->text() == currentFilter;
        button->setProperty("active", active);

        // Reapply styling after the property changes
        button->style()->unpolish(button);
        button->style()->polish(button);
        button->update();
    }
}

// Displays filtered and paginated transactions
void Transactions::refreshTransactions()
{
    QVector<Transaction> filtered;

    // Apply category and search filters
    for (const Transaction &transaction : transactions) {
        bool matchesCategory =
            currentFilter == "All" ||
            (currentFilter=="Income" && transaction.amount>0) ||
            (currentFilter=="Expenses" && transaction.amount<0) ||
            transaction.category == currentFilter;

        bool matchesSearch =
            currentSearch.isEmpty() ||
            transaction.name.contains(currentSearch, Qt::CaseInsensitive) ||
            transaction.category.contains(currentSearch, Qt::CaseInsensitive);

        if (matchesCategory && matchesSearch) {
            filtered.append(transaction);
        }
    }

    // Sort newest transactions first
    std::sort(filtered.begin(), filtered.end(),
              [](const Transaction &a, const Transaction &b) {
                  return a.date > b.date;
              });

    int totalItems = filtered.size();
    int totalPages = qMax(1, (totalItems + PAGE_SIZE - 1) / PAGE_SIZE);

    currentPage = qBound(1, currentPage, totalPages);

    int start = (currentPage - 1) * PAGE_SIZE;
    int count = qMin(PAGE_SIZE, totalItems - start);

    // Remove the merged empty-state cell before rebuilding the table.
    transactionTable->clearSpans();
    transactionTable->setRowCount(count);

    // Populate the visible transaction rows
    for (int row = 0; row < count; ++row) {
        const Transaction &transaction = filtered[start + row];

        // Transaction name
        QTableWidgetItem *nameItem =
            new QTableWidgetItem(transaction.name);
        transactionTable->setItem(row, 0, nameItem);

        // Editable category dropdown
        QComboBox *categoryBox = new QComboBox(transactionTable);
        categoryBox->setObjectName("txCategory");
        categoryBox->addItem("Uncategorized");
        for(const auto& c:categoryOptions) categoryBox->addItem(c.toObject()["name"].toString());
        categoryBox->setCurrentText(transaction.category);

        categoryBox->setEnabled(ApiClient::instance()->authenticated());
        qint64 transactionId = transaction.id;

        connect(categoryBox, &QComboBox::currentTextChanged,
                this, [this, transactionId](const QString &category) {
                    changeCategory(transactionId, category);
                });

        transactionTable->setCellWidget(row, 1, categoryBox);

        // Transaction date
        QTableWidgetItem *dateItem =
            new QTableWidgetItem(formatDate(transaction.date));
        transactionTable->setItem(row, 2, dateItem);

        // Transaction amount
        QTableWidgetItem *amountItem =
            new QTableWidgetItem(formatAmount(transaction.amount));

        amountItem->setTextAlignment(
            Qt::AlignRight | Qt::AlignVCenter
        );

        if (transaction.amount < 0) {
            amountItem->setForeground(QColor("#e5484d"));
        } else {
            amountItem->setForeground(QColor("#3ccf4e"));
        }

        transactionTable->setItem(row, 3, amountItem);
    }

    // Show empty-state message when nothing matches
    if (totalItems == 0) {
        transactionTable->setRowCount(1);
        transactionTable->setSpan(0, 0, 1, 4);

        QTableWidgetItem *emptyItem =
            new QTableWidgetItem("No transactions found.");

        emptyItem->setTextAlignment(Qt::AlignCenter);
        emptyItem->setForeground(QColor("#8a8a8a"));

        transactionTable->setItem(0, 0, emptyItem);
    }

    // Fit the table to the header and visible rows, avoiding blank space.
    int displayedRows = transactionTable->rowCount();
    int tableHeight =
        transactionTable->horizontalHeader()->height()
        + displayedRows * transactionTable->verticalHeader()->defaultSectionSize()
        + 2 * transactionTable->frameWidth();
    transactionTable->setFixedHeight(tableHeight);

    // Update pagination information
    int firstItem = totalItems == 0 ? 0 : start + 1;
    int lastItem = start + count;

    paginationLabel->setText(
        QString("Showing %1 to %2 of %3 items")
            .arg(firstItem)
            .arg(lastItem)
            .arg(totalItems)
    );

    backButton->setEnabled(currentPage > 1);
    nextButton->setEnabled(currentPage < totalPages);
}

// Previous page
void Transactions::previousPage()
{
    if (currentPage > 1) {
        --currentPage;
        refreshTransactions();
    }
}

// Next page
void Transactions::nextPage()
{
    ++currentPage;
    refreshTransactions();
}

// Updates a transaction's category
void Transactions::changeCategory(qint64 transactionId,
                                  const QString &category)
{
    QJsonValue categoryId=QJsonValue::Null;
    for(const auto& c:categoryOptions) if(c.toObject()["name"].toString()==category) categoryId=c.toObject()["id"];
    for(const auto& transaction:transactions) if(transaction.id==transactionId) {
        ApiClient::instance()->request("PUT",QString("api/transactions/%1").arg(transactionId),
            {{"name",transaction.name},{"date",transaction.date.toString(Qt::ISODate)},
             {"amount_cents",qint64(std::llround(transaction.amount*100))},{"category_id",categoryId}},this,
            [this](const QJsonValue&,const QString& error) {if(!error.isEmpty()) {backendStatus->setText(error);refreshTransactions();}});
        return;
    }
}

// Formats a date for display
QString Transactions::formatDate(const QDate &date) const
{
    return QLocale(QLocale::English, QLocale::UnitedStates)
        .toString(date, "MMM d, yyyy");
}

// Formats amounts as +$125.00 or -$65.00
QString Transactions::formatAmount(double amount) const
{
    QString sign = amount < 0 ? "-" : "+";

    QString value = QLocale(QLocale::English, QLocale::UnitedStates)
                        .toString(qAbs(amount), 'f', 2);

    return sign + "$" + value;
}

// Opens the Add Transaction popup
void Transactions::openAddTransaction()
{
    QDialog dialog(this);
    dialog.setWindowTitle("Add Transaction");
    dialog.setObjectName("txModal");
    dialog.setMinimumWidth(440);

    QVBoxLayout *dialogLayout = new QVBoxLayout(&dialog);
    dialogLayout->setContentsMargins(24, 24, 24, 24);
    dialogLayout->setSpacing(14);

    QLabel *heading = new QLabel("Add Transaction", &dialog);
    heading->setObjectName("txModalHeading");
    dialogLayout->addWidget(heading);

    // Transaction name
    QLineEdit *nameInput = new QLineEdit(&dialog);
    nameInput->setPlaceholderText("e.g. Metro");
    nameInput->setObjectName("newTransactionName");

    // Transaction type
    QComboBox *typeInput = new QComboBox(&dialog);
    typeInput->addItems({"Purchase", "Income"});

    // Amount
    QDoubleSpinBox *amountInput = new QDoubleSpinBox(&dialog);
    amountInput->setRange(0.00, 1000000000.00);
    amountInput->setDecimals(2);
    amountInput->setObjectName("newTransactionAmount");
    amountInput->setPrefix("$");

    // Category
    QComboBox *categoryInput = new QComboBox(&dialog);
    categoryInput->setObjectName("newTransactionCategory");
    categoryInput->addItem("Uncategorized",QVariant());
    for(const auto& c:categoryOptions) categoryInput->addItem(c.toObject()["name"].toString(),c.toObject()["id"].toInteger());
    categoryInput->setCurrentText("Uncategorized");


    // Date
    QDateEdit *dateInput = new QDateEdit(QDate::currentDate(), &dialog);
    dateInput->setCalendarPopup(true);
    dateInput->setDisplayFormat("MMM d, yyyy");

    // Form layout
    QFormLayout *formLayout = new QFormLayout();
    formLayout->setSpacing(12);
    formLayout->addRow("Name", nameInput);
    formLayout->addRow("Type", typeInput);
    formLayout->addRow("Amount ($)", amountInput);
    formLayout->addRow("Category", categoryInput);
    formLayout->addRow("Date", dateInput);

    dialogLayout->addLayout(formLayout);

    // Validation error
    QLabel *errorLabel = new QLabel(&dialog);
    errorLabel->setObjectName("txModalError");
    errorLabel->setWordWrap(true);
    errorLabel->hide();
    dialogLayout->addWidget(errorLabel);

    // Cancel and Add buttons
    QHBoxLayout *actions = new QHBoxLayout();
    actions->addStretch();

    QPushButton *cancelButton = new QPushButton("Cancel", &dialog);
    cancelButton->setObjectName("txCancelButton");

    QPushButton *submitButton = new QPushButton("Add", &dialog);
    submitButton->setObjectName("txAddButton");

    actions->addWidget(cancelButton);
    actions->addWidget(submitButton);

    dialogLayout->addLayout(actions);

    connect(cancelButton, &QPushButton::clicked,
            &dialog, &QDialog::reject);

    connect(submitButton, &QPushButton::clicked,
            &dialog, [&, this]() {

                QString name = nameInput->text().trimmed();
                double amount = amountInput->value();

                if (name.isEmpty()) {
                    errorLabel->setText("Please enter a name.");
                    errorLabel->show();
                    return;
                }

                if (amount <= 0) {
                    errorLabel->setText(
                        "Please enter an amount greater than 0."
                    );
                    errorLabel->show();
                    return;
                }

                if(typeInput->currentText()=="Purchase") amount=-amount;
                const qint64 cents=std::llround(amount*100.0);
                submitButton->setEnabled(false);
                TransactionDraft draft{name,dateInput->date(),cents,std::nullopt};
                if(categoryInput->currentData().isValid()) draft.categoryId=categoryInput->currentData().toLongLong();
                ApiClient::instance()->createTransaction(draft,&dialog,
                    [this,&dialog,errorLabel,submitButton](const QJsonValue&,const QString& error) {
                        submitButton->setEnabled(true);
                        if(!error.isEmpty()) {errorLabel->setText(error);errorLabel->show();return;}
                        currentFilter="All";currentPage=1;updateFilterButtons();
                        reloadFromServer();dialog.accept();
                    });
            });

    dialog.exec();
}
