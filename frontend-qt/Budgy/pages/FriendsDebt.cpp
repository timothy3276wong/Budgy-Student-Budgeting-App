#include "FriendsDebt.h"
#include "../network/ApiClient.h"
#include <cmath>

#include "../components/QtIncludes.h"

#include <QDateTime>
#include <QFrame>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QMessageBox>
#include <QStyle>
#include <algorithm>


static const QStringList FILTERS = { "All", "Owed to me", "I owe" };


static const QLocale US(QLocale::English, QLocale::UnitedStates);




AddDebtModal::AddDebtModal(QWidget *parent) : QDialog(parent) {
    setWindowTitle("Add Entry");
    setFixedWidth(440);
    setObjectName("dbModal");   // the name that applyStyles() uses to find this window and color it

    // a vertical layout stacks everything top to bottom
    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(24, 24, 24, 24);
    mainLayout->setSpacing(14);

    QLabel *title = new QLabel("Add Entry");
    title->setObjectName("dbModalTitle");
    mainLayout->addWidget(title);


    // (this is a mini function so we don't repeat the same 6 lines for every field)
    auto field = [](const QString &labelText, QWidget *input) {
        input->setObjectName("dbModalInput");
        QLabel *label = new QLabel(labelText);
        label->setObjectName("dbModalLabel");
        QVBoxLayout *box = new QVBoxLayout();
        box->setSpacing(6);
        box->addWidget(label);
        box->addWidget(input);
        return box;
    };

    // the friend name box
    friendInput = new QLineEdit();friendInput->setProperty("debtInput","friend");friendInput->setMaxLength(120);
    friendInput->setPlaceholderText("e.g. Alex");   // grey hint text that disappears when you type

    // the dropdown that picks who owes who
    directionSelect = new QComboBox();
    directionSelect->addItems({"They owe me", "I owe them"});   // index 0 = they owe me

    // the amount box
    amountInput = new QLineEdit();amountInput->setProperty("debtInput","amount");
    amountInput->setPlaceholderText("0.00");

    // the date picker, starts on today's date
    dateInput = new QDateEdit(QDate::currentDate());
    dateInput->setCalendarPopup(true);   // clicking it shows a little calendar
    dateInput->setDisplayFormat("yyyy-MM-dd");

    // the big box for notes
    noteInput = new QPlainTextEdit();
    noteInput->setPlaceholderText("It was for:");
    noteInput->setFixedHeight(80);


    mainLayout->addLayout(field("Friend", friendInput));

    // "who owes who" and "amount" sit side by side in one row
    QHBoxLayout *directionRow = new QHBoxLayout();
    directionRow->setSpacing(12);
    directionRow->addLayout(field("Who owes who?", directionSelect), 1);   // the 1 means both get equal width
    directionRow->addLayout(field("Amount ($)", amountInput), 1);
    mainLayout->addLayout(directionRow);

    mainLayout->addLayout(field("Date", dateInput));
    mainLayout->addLayout(field("Notes (what was it for?)", noteInput));


    errorLabel = new QLabel();
    errorLabel->setObjectName("dbModalError");
    errorLabel->hide();
    mainLayout->addWidget(errorLabel);

    // the Cancel and Add buttons
    QPushButton *cancelBtn = new QPushButton("Cancel");
    cancelBtn->setObjectName("dbBtnSecondary");
    cancelBtn->setCursor(Qt::PointingHandCursor);   // hand cursor when hovering

    QPushButton *addBtn = new QPushButton("Add");
    addBtn->setObjectName("dbModalAddBtn");
    addBtn->setCursor(Qt::PointingHandCursor);

    // the stretch is an empty spring that pushes both buttons to the right side
    QHBoxLayout *actions = new QHBoxLayout();
    actions->setSpacing(10);
    actions->addStretch();
    actions->addWidget(cancelBtn);
    actions->addWidget(addBtn);
    mainLayout->addLayout(actions);

    // "when this button is clicked, run this function"
    connect(cancelBtn, &QPushButton::clicked, this, &QDialog::reject);
    connect(addBtn, &QPushButton::clicked, this, &AddDebtModal::handleSubmit);
}

// it checks the inputs, then saves them or shows an error
void AddDebtModal::handleSubmit() {

    // the name can't be empty
    QString name = friendInput->text().trimmed();
    if (name.isEmpty()) {
        errorLabel->setText("Please enter a friend's name.");
        errorLabel->show();
        return;   // stop here and leave the popup open
    }

    // turn the typed text into a number - ok if it worked
    bool ok = false;

    double amount = amountInput->text().toDouble(&ok);

    // reject letters, zero and negative numbers
    if (!ok || !std::isfinite(amount) || amount <= 0.0 || amount > 9999999999.99) {
        errorLabel->setText("Enter a finite amount between $0.01 and $9,999,999,999.99.");
        errorLabel->show();
        return;
    }

    if(qRound64(amount*100)==0){errorLabel->setText("Minimum amount is $0.01.");errorLabel->show();return;}
    if(noteInput->toPlainText().toUtf8().size()>1000){errorLabel->setText("Note is too long (maximum 1000 UTF-8 bytes).");errorLabel->show();return;}
    bool theyOweMe = (directionSelect->currentIndex() == 0);


    createdEntry = { QDateTime::currentMSecsSinceEpoch(), name, noteInput->toPlainText().trimmed(),
                    dateInput->date(), theyOweMe ? amount : -amount };
    accept();
}


DebtEntry AddDebtModal::getNewEntry() const {
    return createdEntry;
}




// runs once when the page is created: load saved data, build the screen, style it, show the rows
FriendsDebt::FriendsDebt(QWidget *parent)
    : QWidget(parent)
{
    setObjectName("friendsDebtPage");
    setupUi();
    applyStyles();
    refreshUI();
    setBusy(true);
    connect(ApiClient::instance(),&ApiClient::sessionChanged,this,[this]{
        ++epoch;entries.clear();currentPage=1;currentSearch.clear();currentFilter="All";searchInput->clear();refreshUI();
        backendStatus->setText("Signed out");setBusy(true);reloadButton->setEnabled(true);
        if(ApiClient::instance()->authenticated())reloadFromServer();
    });
}


void FriendsDebt::setBusy(bool value){
    busy=value;
    if(auto* button=findChild<QPushButton*>("dbAddBtn"))button->setEnabled(!value && ApiClient::instance()->authenticated());
    for(auto* button:findChildren<QPushButton*>("dbDelBtn"))button->setEnabled(!value);
    reloadButton->setEnabled(!value);
}
void FriendsDebt::reloadFromServer(){
    if(!ApiClient::instance()->authenticated())return;
    ++epoch;setBusy(true);entries.clear();refreshUI();backendStatus->setText("Loading debts...");loadPage(0,epoch);
}
void FriendsDebt::loadPage(int offset,unsigned requestEpoch){
    ApiClient::instance()->listDebts(100,offset,this,[this,offset,requestEpoch](const QJsonValue& value,const QString& error){
        if(requestEpoch!=epoch)return;
        if(!error.isEmpty()){entries.clear();refreshUI();setBusy(true);reloadButton->setEnabled(true);backendStatus->setText(error);return;}
        const auto rows=value.toArray();
        for(const auto& value:rows){auto row=value.toObject();entries.append({row["id"].toInteger(),row["friend"].toString(),row["note"].toString(),QDate::fromString(row["date"].toString(),Qt::ISODate),row["amount_cents"].toInteger()/100.0});}
        if(rows.size()==100){loadPage(offset+100,requestEpoch);return;}
        refreshUI();setBusy(false);backendStatus->setText("Saved on server");
    });
}

// this builds the whole screen once: search bar, filter buttons, table, and page buttons
void FriendsDebt::setupUi() {
    QVBoxLayout *pageLayout = new QVBoxLayout(this);   // the main layout: stacks everything top to bottom
    pageLayout->setContentsMargins(24, 24, 24, 24);
    pageLayout->setSpacing(24);
    auto* statusRow=new QHBoxLayout;
    backendStatus=new QLabel("Sign in to load debts",this);backendStatus->setObjectName("debtBackendStatus");backendStatus->setTextFormat(Qt::PlainText);backendStatus->setWordWrap(true);
    reloadButton=new QPushButton("Reload",this);reloadButton->setObjectName("debtReloadButton");
    statusRow->addWidget(backendStatus,1);statusRow->addWidget(reloadButton);pageLayout->addLayout(statusRow);
    connect(reloadButton,&QPushButton::clicked,this,&FriendsDebt::reloadFromServer);

    // Toolbar
    // the search bar is a rounded box with a text field inside it
    QFrame *searchContainer = new QFrame();
    searchContainer->setObjectName("dbSearch");
    searchContainer->setFixedSize(285, 50);
    QHBoxLayout *searchLayout = new QHBoxLayout(searchContainer);
    searchLayout->setContentsMargins(18, 0, 18, 0);


    searchInput = new QLineEdit();
    searchInput->setPlaceholderText("Search friend or note");
    searchInput->setObjectName("dbSearchInput");
    searchLayout->addWidget(searchInput);


    // the blue "+ Add Entry" button
    QPushButton *addBtn = new QPushButton("+ Add Entry");
    addBtn->setObjectName("dbAddBtn");
    addBtn->setFixedHeight(50);
    addBtn->setCursor(Qt::PointingHandCursor);


    // search bar and add button side by side (the stretch pushes them to the right)
    QHBoxLayout *toolbarLayout = new QHBoxLayout();
    toolbarLayout->setSpacing(28);
    toolbarLayout->addStretch();
    toolbarLayout->addWidget(searchContainer);
    toolbarLayout->addWidget(addBtn);
    pageLayout->addLayout(toolbarLayout);


    // Filter
    QHBoxLayout *filterLayout = new QHBoxLayout();
    filterLayout->setSpacing(22);
    for (const QString &f : FILTERS) {

        QPushButton *chip = new QPushButton(f);
        chip->setObjectName("dbChip");
        chip->setCursor(Qt::PointingHandCursor);
        connect(chip, &QPushButton::clicked, this, [this, f]() { onFilterClicked(f); });
        filterButtons.append(chip);
        filterLayout->addWidget(chip);
    }
    filterLayout->addStretch();
    pageLayout->addLayout(filterLayout);


    // Table
    QFrame *card = new QFrame();
    card->setObjectName("dbCard");
    QVBoxLayout *cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(0, 0, 0, 0);
    cardLayout->setSpacing(0);

    QLabel *cardTitle = new QLabel("Friends Debt");
    cardTitle->setObjectName("dbCardTitle");
    cardLayout->addWidget(cardTitle);


    QFrame *headerRow = new QFrame();
    headerRow->setObjectName("dbRowHead");
    headerRow->setMinimumHeight(44);


    // the numbers (14, 30, 12, 12) are how much width each column gets compared to the others
    QHBoxLayout *headLayout = new QHBoxLayout(headerRow);
    headLayout->setContentsMargins(34, 0, 30, 0);
    headLayout->addWidget(new QLabel("Friend"), 14);
    headLayout->addWidget(new QLabel("Notes"), 30);
    headLayout->addWidget(new QLabel("Date"), 12);
    headLayout->addWidget(new QLabel("Amount"), 12);

    // an empty space the same width as the delete buttons, so the column names line up with the rows
    QLabel *delColumn = new QLabel("");
    delColumn->setFixedWidth(28);
    headLayout->addWidget(delColumn);
    cardLayout->addWidget(headerRow);


    // an empty box where the entry rows will be placed by refreshUI()
    QWidget *rowsWidget = new QWidget();
    rowsContainerLayout = new QVBoxLayout(rowsWidget);
    rowsContainerLayout->setContentsMargins(18, 0, 18, 0);
    rowsContainerLayout->setSpacing(0);
    cardLayout->addWidget(rowsWidget);


    // the grey bar at the bottom: "Showing 1 to 3 of 3 items" on the left, Back/Next on the right
    QFrame *footer = new QFrame();
    footer->setObjectName("dbFooter");
    QHBoxLayout *footerLayout = new QHBoxLayout(footer);
    footerLayout->setContentsMargins(24, 14, 24, 14);
    footerLayout->setSpacing(22);

    footerInfoLabel = new QLabel();
    footerInfoLabel->setObjectName("dbFooterLabel");

    backBtn = new QPushButton("Back");
    backBtn->setObjectName("dbPagerBtn");
    backBtn->setCursor(Qt::PointingHandCursor);
    nextBtn = new QPushButton("Next");
    nextBtn->setObjectName("dbPagerBtn");
    nextBtn->setCursor(Qt::PointingHandCursor);

    footerLayout->addWidget(footerInfoLabel);
    footerLayout->addStretch();
    footerLayout->addWidget(backBtn);
    footerLayout->addWidget(nextBtn);
    cardLayout->addWidget(footer);

    pageLayout->addWidget(card);
    pageLayout->addStretch();   // empty space at the bottom so everything can stay on top


    connect(searchInput, &QLineEdit::textChanged, this, &FriendsDebt::onSearchChanged);
    connect(addBtn, &QPushButton::clicked, this, &FriendsDebt::onOpenAddModal);
    connect(backBtn, &QPushButton::clicked, this, &FriendsDebt::onPrevPage);
    connect(nextBtn, &QPushButton::clicked, this, &FriendsDebt::onNextPage);
}

// this makes a new list with only the entries that match the current filter and search, newest first
QVector<DebtEntry> FriendsDebt::getFilteredEntries() const {
    QVector<DebtEntry> result;

    for (const DebtEntry &e : entries) {

        if (currentFilter == "Owed to me" && e.amount <= 0) continue;
        if (currentFilter == "I owe" && e.amount >= 0) continue;


        if (!e.friendName.contains(currentSearch.trimmed(), Qt::CaseInsensitive) &&
            !e.note.contains(currentSearch.trimmed(), Qt::CaseInsensitive)) continue;
        result.append(e);
    }

    // sort by date, newest first
    std::sort(result.begin(), result.end(), [](const DebtEntry &a, const DebtEntry &b) {
        return a.date != b.date ? a.date > b.date : a.id > b.id;
    });
    return result;
}

// num to text
QString FriendsDebt::formatMoney(double amount) const {

    QString sign = amount < 0 ? "-" : "+";
    return sign + "$" + US.toString(qAbs(amount), 'f', 2);
}


// runs every time something changes (add, delete, search, filter, next/back)
void FriendsDebt::refreshUI() {
    // highlight the chip that matches the current filter (the style sheet colors the "active" one blue)
    for (QPushButton *btn : filterButtons) {

        btn->setProperty("active", btn->text() == currentFilter);
        btn->style()->unpolish(btn);
        btn->style()->polish(btn);
    }

    // remove all the old rows from the screen
    while (QLayoutItem *child = rowsContainerLayout->takeAt(0)) {
        if (child->widget()) child->widget()->deleteLater();
        delete child;
    }

    // work out which entries go on the current page
    QVector<DebtEntry> filtered = getFilteredEntries();
    int count = filtered.size();
    int totalPages = std::max(1, (count + PAGE_SIZE - 1) / PAGE_SIZE);
    currentPage = std::clamp(currentPage, 1, totalPages);
    int start = (currentPage - 1) * PAGE_SIZE;
    int end = std::min(start + PAGE_SIZE, count);

    // nothing to show: display a message instead of rows
    if (filtered.isEmpty()) {
        QLabel *emptyLbl = new QLabel(entries.isEmpty() ? "No entries yet. Click \"+ Add Entry\" to start."
                                                        : "No entries found.");
        emptyLbl->setObjectName("dbEmpty");
        emptyLbl->setAlignment(Qt::AlignCenter);
        rowsContainerLayout->addWidget(emptyLbl);
    }

    // build one row for each entry on this page
    for (int i = start; i < end; ++i) {

        const DebtEntry &e = filtered[i];

        QLabel *friendLbl = new QLabel(e.friendName);
        friendLbl->setTextFormat(Qt::PlainText);
        friendLbl->setObjectName("dbFriend");

        QLabel *noteLbl = new QLabel(e.note.isEmpty() ? "-" : e.note);
        noteLbl->setObjectName("dbNote");
        noteLbl->setWordWrap(true);noteLbl->setTextFormat(Qt::PlainText);

        QLabel *dateLbl = new QLabel(US.toString(e.date, "MMM d, yyyy"));
        dateLbl->setObjectName("dbDate");

        // decides the color: red for money I owe, green for money owed to me
        QLabel *amtLbl = new QLabel(formatMoney(e.amount));
        amtLbl->setObjectName(e.amount < 0 ? "dbAmountNeg" : "dbAmountPos");

        // the small ✕ button on the right of the row
        QPushButton *delBtn = new QPushButton("✕");
        delBtn->setObjectName("dbDelBtn");
        delBtn->setFixedSize(28, 28);
        delBtn->setCursor(Qt::PointingHandCursor);
        delBtn->setToolTip("Delete entry");

        // when ✕ is clicked: ask "are you sure?", and if yes, remove that entry (found by its id), save, and redraw
        connect(delBtn, &QPushButton::clicked, this, [this, id = e.id, who = e.friendName, actionEpoch=epoch]() {
            if (QMessageBox::question(this, "Delete entry", QString("Delete this entry for %1?").arg(who))
                != QMessageBox::Yes || actionEpoch!=epoch) return;
            if(busy || !ApiClient::instance()->authenticated())return;
            setBusy(true);backendStatus->setText("Deleting...");
            ApiClient::instance()->deleteDebt(id,this,[this](const QJsonValue&,const QString& error){
                if(!error.isEmpty()){backendStatus->setText(error+" Reload before retrying.");reloadButton->setEnabled(true);return;}
                reloadFromServer();
            });
        });

        // put all the pieces into one horizontal row
        QFrame *rowFrame = new QFrame();
        rowFrame->setObjectName("dbRow");
        rowFrame->setMinimumHeight(54);
        QHBoxLayout *rowLayout = new QHBoxLayout(rowFrame);
        rowLayout->setContentsMargins(6, 0, 6, 0);
        rowLayout->addWidget(friendLbl, 14);
        rowLayout->addWidget(noteLbl, 30);
        rowLayout->addWidget(dateLbl, 12);
        rowLayout->addWidget(amtLbl, 12);
        rowLayout->addWidget(delBtn);
        rowsContainerLayout->addWidget(rowFrame);
    }

    // update the footer text and grey out Back/Next when there's nowhere to go
    footerInfoLabel->setText(QString("Showing %1 to %2 of %3 items")
                                 .arg(count == 0 ? 0 : start + 1).arg(end).arg(count));
    backBtn->setEnabled(currentPage > 1);
    nextBtn->setEnabled(currentPage < totalPages);
}


void FriendsDebt::onSearchChanged(const QString &text) {
    currentSearch = text;
    currentPage = 1;
    refreshUI();
}


void FriendsDebt::onFilterClicked(const QString &filter) {

    currentFilter = filter;
    currentPage = 1;
    refreshUI();
}

// this opens the Add Entry popup, and if you press Add, saves the new entry and redraws the table
void FriendsDebt::onOpenAddModal() {
    if(busy || !ApiClient::instance()->authenticated())return;
    const auto actionEpoch=epoch;
    AddDebtModal modal(this);modal.setStyleSheet(styleSheet());
    if(modal.exec()!=QDialog::Accepted || actionEpoch!=epoch)return;
    const auto row=modal.getNewEntry();
    setBusy(true);backendStatus->setText("Saving...");
    ApiClient::instance()->createDebt({row.friendName,row.note,row.date,qRound64(row.amount*100)},this,[this](const QJsonValue&,const QString& error){
        if(!error.isEmpty()){backendStatus->setText(error+" Reload before retrying.");reloadButton->setEnabled(true);return;}
        currentFilter="All";currentPage=1;reloadFromServer();
    });
}

// this goes back one page
void FriendsDebt::onPrevPage() {
    currentPage--;
    refreshUI();
}

// this goes forward one page
void FriendsDebt::onNextPage() {
    currentPage++;
    refreshUI();
}


void FriendsDebt::applyStyles() {
    setStyleSheet(R"(
        QWidget#friendsDebtPage {
            background-color: #f8f7fa;
            font-family: "Poppins", "Inter", "Segoe UI", sans-serif;
            color: #1d1b20;
        }

        QFrame#dbSearch {
            background-color: #ece6f0;
            border-radius: 14px;
        }
        QLineEdit#dbSearchInput {
            border: none;
            background: transparent;
            font-size: 14px;
            color: #1d1b20;
        }
        QPushButton#dbAddBtn {
            background-color: #2b35d9;
            color: #ffffff;
            border: none;
            border-radius: 10px;
            padding: 0 20px;
            font-size: 18px;
            font-weight: 500;
        }
        QPushButton#dbAddBtn:hover {
            background-color: #3843ec;
        }

        QPushButton#dbChip {
            background-color: #ffffff;
            color: #1d1b20;
            border: none;
            border-radius: 20px;
            padding: 10px 24px;
            font-size: 16px;
        }
        QPushButton#dbChip:hover {
            background-color: #f3f3f8;
        }
        QPushButton#dbChip[active="true"] {
            background-color: #8ec5f5;
            color: #ffffff;
            padding: 10px 16px;
        }

        QFrame#dbCard {
            background-color: #ffffff;
            border: 1px solid #e4e4e4;
            border-radius: 8px;
        }
        QLabel#dbCardTitle {
            padding: 20px 24px 14px 24px;
            font-size: 17px;
            font-weight: 600;
            color: #1d1b20;
        }
        QFrame#dbRowHead {
            background-color: #f5f5f5;
        }
        QFrame#dbRowHead QLabel {
            color: #8a8a8a;
            font-size: 15px;
        }
        QFrame#dbRow {
            border-bottom: 1px solid #e4e4e4;
        }

        QLabel#dbFriend {
            font-size: 15px;
            font-weight: 550;
            padding-left: 14px;
            color: #1d1b20;
        }
        QLabel#dbNote {
            font-size: 14px;
            color: #555555;
        }
        QLabel#dbDate {
            font-size: 15px;
            color: #8a8a8a;
        }
        QLabel#dbAmountNeg, QLabel#dbAmountPos {
            font-family: "JetBrains Mono", "Courier New", monospace;
            font-weight: 600;
            font-size: 15px;
        }
        QLabel#dbAmountNeg {
            color: #e5484d;
        }
        QLabel#dbAmountPos {
            color: #3ccf4e;
        }
        QLabel#dbEmpty {
            color: #8a8a8a;
            padding: 32px 0;
            font-size: 15px;
        }

        QPushButton#dbDelBtn {
            background: transparent;
            border: none;
            border-radius: 14px;
            color: #b0b0b0;
            font-size: 14px;
        }
        QPushButton#dbDelBtn:hover {
            background-color: #fdecec;
            color: #e5484d;
        }

        QFrame#dbFooter {
            background-color: #f5f5f5;
            border-bottom-left-radius: 8px;
            border-bottom-right-radius: 8px;
        }
        QLabel#dbFooterLabel {
            color: #8a8a8a;
            font-size: 15px;
        }
        QPushButton#dbPagerBtn {
            background-color: #ffffff;
            color: #1d1b20;
            border: 1px solid #e4e4e4;
            border-radius: 6px;
            padding: 8px 18px;
            font-size: 14px;
        }
        QPushButton#dbPagerBtn:disabled {
            color: #bdbdbd;
            background-color: #fafafa;
        }

        QDialog#dbModal {
            background-color: #ffffff;
        }
        QLabel#dbModalTitle {
            font-size: 20px;
            font-weight: 600;
            color: #1d1b20;
        }
        QLabel#dbModalLabel {
            font-size: 13px;
            color: #555555;
        }
        QLabel#dbModalError {
            color: #e5484d;
            font-size: 13px;
        }
        QLineEdit#dbModalInput, QComboBox#dbModalInput, QDateEdit#dbModalInput,
        QPlainTextEdit#dbModalInput {
            border: 1px solid #d6d6de;
            border-radius: 8px;
            padding: 8px 10px;
            font-size: 14px;
            background: #ffffff;
            color: #1d1b20;
        }
        QComboBox#dbModalInput QAbstractItemView {
            background-color: #ffffff;
            color: #000000;
            border: 1px solid #d6d6de;
            selection-background-color: #ece6f0;
            selection-color: #000000;
            outline: 0;
        }
        QComboBox#dbModalInput QAbstractItemView::item {
            min-height: 28px;
            padding: 4px 8px;
            color: #000000;
        }
        QPushButton#dbModalAddBtn {
            background-color: #2b35d9;
            color: #ffffff;
            border: none;
            border-radius: 10px;
            padding: 0 20px;
            height: 40px;
            font-size: 15px;
        }
        QPushButton#dbBtnSecondary {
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