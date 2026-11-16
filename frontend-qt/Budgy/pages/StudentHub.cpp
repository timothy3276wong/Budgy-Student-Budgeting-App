
#include "StudentHub.h"
#include "../network/ApiClient.h"
#include <stdexcept>
#include "../components/QtIncludes.h"

namespace {

QLabel *makeLabel(const QString &text, const QString &role = ""){
    auto *label = new QLabel(text);

    if (!role.isEmpty())
        label->setProperty("role", role);

    return label;
}


class BlankAreaDoubleClickFilter : public QObject{
public:
    BlankAreaDoubleClickFilter(
        QTableWidget *table,
        std::function<void()> addRow,
        QObject *parent = nullptr
    )
        : QObject(parent),
          table(table),
          addRow(addRow)
    {
    }

protected:
    bool eventFilter(QObject *watched, QEvent *event) override{
        if (watched == table->viewport() &&
            event->type() == QEvent::MouseButtonDblClick) {

            auto *mouseEvent =
                static_cast<QMouseEvent *>(event);

            if (mouseEvent->button() == Qt::LeftButton &&
                table->indexAt(mouseEvent->position().toPoint()).isValid() == false) {

                addRow();
                return true;
            }
        }

        return QObject::eventFilter(watched, event);
    }

private:
    QTableWidget *table;
    std::function<void()> addRow;
};


    const QString &studentDialogStyle(){
        static const QString style = R"(
            QDialog, QMessageBox, QInputDialog {
                background-color: #FFFFFF;
                color: #172554;
            }

            QLabel {
                color: #172554;
                background: transparent;
                font-size: 13px;
            }

            QSpinBox, QComboBox, QLineEdit {
                background-color: #FFFFFF;
                color: #172554;
                border: 1px solid #D6DDEC;
                border-radius: 6px;
                min-height: 30px;
                padding: 4px 8px;
                selection-background-color: #E9E7FF;
                selection-color: #172554;
            }

            QComboBox QAbstractItemView {
                background-color: #FFFFFF;
                color: #172554;
                selection-background-color: #E9E7FF;
                selection-color: #172554;
            }

            QPushButton {
                background-color: #EEEBFF;
                color: #4936A8;
                border: 1px solid #DCD5FF;
                border-radius: 7px;
                min-width: 65px;
                padding: 8px 14px;
            }

            QPushButton:hover {
                background-color: #DDD6FE;
            }

            QPushButton:default {
                background-color: #172554;
                color: #FFFFFF;
                border: 1px solid #172554;
            }
        )";

        return style;
    }


    QPushButton *makeButton(const QString &text, const QString &role = ""){
        auto *button = new QPushButton(text);

        if (!role.isEmpty())
            button->setProperty("role", role);

        button->setCursor(Qt::PointingHandCursor);

        return button;
    }

    void clearLayout(QLayout *layout){
        while (QLayoutItem *item = layout->takeAt(0)) {
            if (QWidget *widget = item->widget()) {
                widget->hide();
                widget->deleteLater();
            }
            else if (QLayout *child = item->layout()) {
                clearLayout(child);
            }

            delete item;
        }
    }

    QTableWidgetItem *editableCell(const QString &value){
        auto *item = new QTableWidgetItem(value);

        item->setTextAlignment(
            Qt::AlignLeft | Qt::AlignVCenter
        );

        return item;
    }

    QString money(double amount){
        return QLocale(QLocale::English, QLocale::Canada).toCurrencyString(amount);
    }

}


StudentHub::StudentHub(QWidget *parent) : QWidget(parent){
    setObjectName("studentHubPage");

    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);

    auto* bar = new QHBoxLayout;
    backendStatus = new QLabel("Sign in to load your student plan",this);
    backendStatus->setObjectName("studentBackendStatus");
    backendStatus->setTextFormat(Qt::PlainText);
    backendStatus->setWordWrap(true);
    saveButton = new QPushButton("Save",this);saveButton->setObjectName("studentSaveButton");
    reloadButton = new QPushButton("Reload",this);reloadButton->setObjectName("studentReloadButton");
    bar->addWidget(backendStatus,1);bar->addWidget(saveButton);bar->addWidget(reloadButton);
    outer->addLayout(bar);
    auto *scroll = new QScrollArea(this);
    editor=scroll;editor->setEnabled(false);saveButton->setEnabled(false);
    connect(saveButton,&QPushButton::clicked,this,&StudentHub::saveToServer);
    connect(reloadButton,&QPushButton::clicked,this,[this]{
        if(loaded && encodeYears()!=savedYears && QMessageBox::question(this,"Reload plan","Discard unsaved changes and reload?")!=QMessageBox::Yes)return;
        reloadFromServer();
    });
    connect(ApiClient::instance(),&ApiClient::sessionChanged,this,[this]{
        ++epoch;loaded=false;busy=false;revision=0;savedYears={};academicYears.clear();selectedYear=-1;selectedSemester=-1;
        editor->setEnabled(false);saveButton->setEnabled(false);reloadButton->setEnabled(true);
        backendStatus->setText("Signed out");render();publishFinances();
        if(ApiClient::instance()->authenticated())reloadFromServer();
    });
    scroll->setObjectName("studentHubScroll");
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);

    auto *container = new QWidget;
    container->setObjectName("studentHubContent");

    contentLayout = new QVBoxLayout(container);
    contentLayout->setContentsMargins(28, 24, 28, 32);
    contentLayout->setSpacing(16);

    scroll->setWidget(container);
    outer->addWidget(scroll);

    render();
}


void StudentHub::clearContent(){
    creditsValue = nullptr;
    expensesValue = nullptr;
    fundingValue = nullptr;
    remainingValue = nullptr;

    clearLayout(contentLayout);
}


StudentHub::AcademicYear *StudentHub::currentYear(){
    if (selectedYear < 0 || selectedYear >= academicYears.size())
        return nullptr;

    return &academicYears[selectedYear];
}


StudentHub::Semester *StudentHub::currentSemester(){
    AcademicYear *year = currentYear();

    if (!year)
        return nullptr;

    if (selectedSemester < 0 || selectedSemester >= year->semesters.size())
        return nullptr;

    return &year->semesters[selectedSemester];
}


QString StudentHub::formatMoney(double amount){
    return money(amount);
}


bool StudentHub::parseAmount(const QString &text, double &amount){
    QString cleaned = text.trimmed();

    if (cleaned.isEmpty())
        return false;

    cleaned.remove('$');
    cleaned.remove(',');
    cleaned.remove(' ');

    bool negative = false;

    if (cleaned.startsWith('(') && cleaned.endsWith(')')) {

        negative = true;
        cleaned = cleaned.mid(1, cleaned.length() - 2);
    }

    bool ok = false;
    amount = cleaned.toDouble(&ok);

    if (!ok || !std::isfinite(amount))
        return false;

    if (negative)
        amount = -amount;

    return true;
}


QWidget *StudentHub::createSummaryCard(const QString &title, const QString &value){
    auto *card = new QFrame;
    card->setObjectName("studentSummaryCard");

    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(18, 16, 18, 16);
    layout->setSpacing(8);

    layout->addWidget(makeLabel(title, "cardTitle"));

    auto *number = makeLabel(value, "cardValue");

    layout->addWidget(number);

    if (title == "Total credits")
        creditsValue = number;
    else if (title == "Course tuition + fees")
        expensesValue = number;
    else if (title == "Funding")
        fundingValue = number;
    else if (title == "Remaining gap")
        remainingValue = number;

    return card;
}


void StudentHub::render(){
    clearContent();
    if(loaded && !busy)backendStatus->setText(encodeYears()==savedYears ? "Saved on server" : "Unsaved changes — click Save");

    contentLayout->addWidget(makeLabel(
        "Plan your courses, tuition and student funding.",
        "pageSubtitle"
    ));


    // Academic year selection
    auto *yearRow = new QHBoxLayout;
    yearRow->setSpacing(12);

    auto *yearSelector = new QComboBox;
    yearSelector->setObjectName("studentYearSelector");
    yearSelector->setMinimumWidth(220);

    yearSelector->addItem("Select an academic year");

    for (const AcademicYear &year : academicYears) {
        yearSelector->addItem(
            QString("%1-%2")
                .arg(year.startYear)
                .arg(year.startYear + 1)
        );
    }

    // Add year option at the bottom of the dropdown
    yearSelector->addItem("+ Add academic year...");

    yearSelector->setCurrentIndex(
        selectedYear >= 0 ? selectedYear + 1 : 0
    );

    yearRow->addWidget(
        makeLabel("Academic year", "fieldLabel")
    );

    yearRow->addWidget(yearSelector, 1);

    // Keep Delete Year button
    auto *deleteYearButton =
        makeButton("Delete Year", "danger");

    yearRow->addWidget(deleteYearButton);

    contentLayout->addLayout(yearRow);

    connect(yearSelector, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, yearSelector](int index) {

            // Last option = Add academic year
            if (index == yearSelector->count() - 1) {

                // Restore previous selection before opening dialog
                yearSelector->blockSignals(true);
                yearSelector->setCurrentIndex(
                    selectedYear >= 0 ? selectedYear + 1 : 0
                );
                yearSelector->blockSignals(false);

                // Opens existing starting-year input
                addYear();
                return;
            }

            selectedYear = index - 1;
            selectedSemester = -1;

            QTimer::singleShot(0, this, [this]() {
                render();
            });
        }
    );

    connect(deleteYearButton, &QPushButton::clicked, this, &StudentHub::removeYear);


    if (!currentYear()) {
        auto *section = new QFrame;
        section->setObjectName("studentSection");

        auto *layout = new QVBoxLayout(section);
        layout->setContentsMargins(20, 20, 20, 20);

        layout->addWidget(makeLabel(
            "Add an academic year to get started.",
            "sectionTitle"
        ));

        contentLayout->addWidget(section);
        contentLayout->addStretch();

        return;
    }

    // Semester selection
    auto *semesterRow = new QHBoxLayout;
    semesterRow->setSpacing(12);

    auto *semesterSelector = new QComboBox;
    semesterSelector->setObjectName("studentSemesterSelector");

    semesterSelector->addItem("Select a semester");

    for (const Semester &semester : currentYear()->semesters) {
        semesterSelector->addItem(semester.name);
    }

    // Add semester option at the bottom
    semesterSelector->addItem("+ Add semester...");

    semesterSelector->setCurrentIndex(
        selectedSemester >= 0
            ? selectedSemester + 1
            : 0
    );

    semesterRow->addWidget(makeLabel("Semester", "fieldLabel"));

    semesterRow->addWidget(semesterSelector, 1);

    // Keep Delete Semester button
    auto *deleteSemesterButton =
        makeButton("Delete Semester", "danger");

    semesterRow->addWidget(deleteSemesterButton);

    contentLayout->addLayout(semesterRow);

    connect(semesterSelector, QOverload<int>::of(&QComboBox::currentIndexChanged), this,[this, semesterSelector](int index) {
            // Last option = Add semester
            if (index == semesterSelector->count() - 1) {

                // Restore previous selection
                semesterSelector->blockSignals(true);
                semesterSelector->setCurrentIndex(selectedSemester >= 0 ? selectedSemester + 1: 0);
                semesterSelector->blockSignals(false);

                // Opens existing Fall/Winter/Summer dialog
                addSemester();
                return;
            }

            selectedSemester = index - 1;

            QTimer::singleShot(0, this, [this]() {
                render();
            });
        }
    );

    connect(deleteSemesterButton, &QPushButton::clicked, this, &StudentHub::removeSemester);


    if (!currentSemester()) {
        contentLayout->addWidget(makeLabel(
            "Select or add a semester to view its details.",
            "muted"
        ));

        contentLayout->addStretch();
        return;
    }

    // Summary
    auto *summary = new QGridLayout;
    summary->setSpacing(12);


    summary->addWidget( createSummaryCard("Total credits", "0.0"), 0, 0);

    summary->addWidget(
        createSummaryCard("Course tuition + fees", "$0.00"), 0, 1);

    summary->addWidget(createSummaryCard("Funding", "$0.00"), 1, 0);

    summary->addWidget(createSummaryCard("Remaining gap", "$0.00"), 1, 1);


    contentLayout->addLayout(summary);

    // Tuition and university balance
    auto *tuitionSection = new QFrame;
    tuitionSection->setObjectName("studentSection");

    auto *tuitionLayout = new QVBoxLayout(tuitionSection);
    tuitionLayout->setContentsMargins(20, 18, 20, 18);
    tuitionLayout->setSpacing(12);

    tuitionLayout->addWidget(makeLabel(
        "Tuition & university balance",
        "sectionTitle"
    ));

    tuitionLayout->addWidget(makeLabel(
        "Flat tuition is for reference only. "
        "Course tuition and fees determine the calculated total.",
        "muted"
    ));

    auto *form = new QFormLayout;

    auto *tuitionInput = new QLineEdit(
        currentSemester()->flatTuition
    );

    tuitionInput->setPlaceholderText("0.00");
    tuitionInput->setObjectName("studentAmountInput");

    auto *balanceInput = new QLineEdit(
        currentSemester()->universityBalance
    );

    balanceInput->setPlaceholderText("e.g. -100.00 or 500.00");

    balanceInput->setObjectName("studentAmountInput");

    form->addRow("Flat semester tuition (reference only):", tuitionInput);

    form->addRow("University account balance ($):", balanceInput);

    tuitionLayout->addLayout(form);

    contentLayout->addWidget(tuitionSection);

    connect(balanceInput, &QLineEdit::textChanged, this, [this](const QString &text) {
            Semester *semester = currentSemester();

            if (!semester)
                return;

            semester->universityBalance = text;
            updateSummary();
        }
    );

    connect(tuitionInput, &QLineEdit::textChanged, this, [this](const QString &text) {
            Semester *semester = currentSemester();

            if (!semester)
                return;

            semester->flatTuition = text;
        }
    );

    // Editable tables
    contentLayout->addWidget(createTableSection(
        "Courses & credits",
        "Click on a cell to edit it, double-click for new row.",
        {"Course code", "Course name", "Credits", "Tuition ($)"},
        "courses"
    ));

    contentLayout->addWidget(createTableSection(
        "Additional university fees",
        "Click on a cell to edit it, double-click for new row.",
        {"Description", "Amount ($)"},
        "fees"
    ));

    contentLayout->addWidget(createTableSection(
        "Financial aid & funding",
        "Click on a cell to edit it, double-click for new row.",
        {"Funding source", "Amount ($)"},
        "funding"
    ));

    updateSummary();

    contentLayout->addStretch();
}



QWidget *StudentHub::createTableSection(
    const QString &title,
    const QString &description,
    const QStringList &headers,
    const QString &type){

    auto *section = new QFrame;
    section->setObjectName("studentSection");

    auto *layout = new QVBoxLayout(section);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(12);

    layout->addWidget(makeLabel(title, "sectionTitle"));
    layout->addWidget(makeLabel(description, "muted"));

    auto *table = new QTableWidget(section);
    table->setObjectName("studentEditableTable");
    table->setProperty("studentSection",type);

    // No separate Select column.
    table->setColumnCount(headers.size());
    table->setHorizontalHeaderLabels(headers);

    // Every column gets its share of the available width.
    auto *header = table->horizontalHeader();
    header->setSectionResizeMode(QHeaderView::Stretch);
    header->setMinimumSectionSize(110);
    header->setDefaultAlignment(Qt::AlignCenter);

    table->verticalHeader()->hide();
    table->verticalHeader()->setDefaultSectionSize(44);

    table->setShowGrid(true);
    table->setGridStyle(Qt::SolidLine);
    table->setWordWrap(false);


    // Click once to edit a cell.
    table->setSelectionBehavior(
        QAbstractItemView::SelectItems
    );

    table->setSelectionMode(
        QAbstractItemView::SingleSelection
    );

    table->setEditTriggers(
        QAbstractItemView::SelectedClicked |
        QAbstractItemView::CurrentChanged |
        QAbstractItemView::EditKeyPressed
    );

    table->setAlternatingRowColors(false);
    table->setHorizontalScrollMode(
        QAbstractItemView::ScrollPerPixel
    );
    table->setSizePolicy(
        QSizePolicy::Expanding,
        QSizePolicy::Fixed
    );

    Semester *semester = currentSemester();

    if (!semester)
        return section;

    int count = 0;

    if (type == "courses")
        count = semester->courses.size();
    else if (type == "fees")
        count = semester->fees.size();
    else
        count = semester->funding.size();

    table->setRowCount(count);

    // Populate each row using the correct column indexes.
    auto populateRow = [this, table, type](int row) {
        Semester *current = currentSemester();

        if (!current)
            return;

        if (type == "courses") {
            const Course &course = current->courses[row];

            table->setItem(
                row, 0, editableCell(course.code)
            );
            table->setItem(
                row, 1, editableCell(course.name)
            );
            table->setItem(
                row, 2, editableCell(course.credits)
            );
            table->setItem(
                row, 3, editableCell(course.tuition)
            );
        }
        else {
            const Entry &entry = type == "fees" ? current->fees[row] : current->funding[row];

            // Both name and amount are editable.
            table->setItem(row, 0, editableCell(entry.name));
            table->setItem(row, 1, editableCell(entry.amount));
        }
    };

    // Prevent population from triggering edits.
    table->blockSignals(true);

    for (int row = 0; row < count; ++row)
        populateRow(row);

    table->blockSignals(false);

    // Resize to fit the header and visible rows.
    auto resizeTable = [table]() {
        int height = table->horizontalHeader()->height() + 6;

        for (int row = 0; row < table->rowCount(); ++row)
            height += table->rowHeight(row);

        table->setFixedHeight(qMax(110, height));
    };

    resizeTable();

    // Save cell edits into the current semester.
    connect(table, &QTableWidget::cellChanged,this, [this, table, type](int row, int column) {
            Semester *current = currentSemester();

            if (!current)
                return;

            QTableWidgetItem *item =
                table->item(row, column);

            if (!item)
                return;

            const QString value = item->text();

            if (type == "courses") {
                if (row < 0 ||
                    row >= current->courses.size())
                    return;

                Course &course = current->courses[row];

                switch (column) {
                case 0:
                    course.code = value;
                    break;
                case 1:
                    course.name = value;
                    break;
                case 2:
                    course.credits = value;
                    break;
                case 3:
                    course.tuition = value;
                    break;
                default:
                    return;
                }
            }
            else {
                QVector<Entry> &entries =
                    type == "fees"
                        ? current->fees
                        : current->funding;

                if (row < 0 || row >= entries.size())
                    return;

                if (column == 0)
                    entries[row].name = value;
                else if (column == 1)
                    entries[row].amount = value;
                else
                    return;
            }

            // Recalculate the academic-year totals.
            updateSummary();
        }
    );

    layout->addWidget(table);

    auto *actions = new QHBoxLayout;

    QString addText;

    if (type == "courses")
        addText = "+ Add a course row";
    else if (type == "fees")
        addText = "+ Add a fee row";
    else
        addText = "+ Add a funding row";

    auto *addButton = makeButton(addText, "primary");
    auto *removeButton =
        makeButton("Remove selected row", "danger");

    actions->addWidget(addButton);
    actions->addStretch();
    actions->addWidget(removeButton);

    layout->addLayout(actions);


    // Shared action for adding a new row.
    auto addNewRow = [this, table, type, populateRow, resizeTable]() {
        Semester *current = currentSemester();

        if (!current)
            return;

        if (type == "courses")
            current->courses.append(Course{});
        else if (type == "fees")
            current->fees.append(Entry{});
        else
            current->funding.append(Entry{});

        const int row = table->rowCount();

        table->blockSignals(true);
        table->insertRow(row);
        populateRow(row);
        table->blockSignals(false);

        resizeTable();

        // Select the first cell and begin editing.
        table->setCurrentCell(row, 0);
        table->editItem(table->item(row, 0));

        updateSummary();
    };

    // Add row button still works.
    connect(addButton, &QPushButton::clicked, this, addNewRow);

    // Double-click blank table space to add a row.
    auto *blankAreaFilter = new BlankAreaDoubleClickFilter(
        table,
        addNewRow,
        table
    );

    table->viewport()->installEventFilter(blankAreaFilter);


    // Remove whichever row contains the selected cell.
    connect(removeButton, &QPushButton::clicked, this, [this, table, type, resizeTable]() {
            const int row = table->currentRow();

            if (row < 0) {
                QMessageBox message(this);

                message.setWindowTitle("Select a row");
                message.setText("Click any cell in the row you want to remove.");

                message.setIcon(QMessageBox::Information);
                message.setStandardButtons(QMessageBox::Ok);
                message.setStyleSheet(studentDialogStyle());

                message.exec();
                return;
            }

            Semester *current = currentSemester();

            if (!current)
                return;

            if (type == "courses") {
                if (row >= current->courses.size())
                    return;

                current->courses.removeAt(row);
            }
            else if (type == "fees") {
                if (row >= current->fees.size())
                    return;

                current->fees.removeAt(row);
            }
            else {
                if (row >= current->funding.size())
                    return;

                current->funding.removeAt(row);
            }

            table->blockSignals(true);
            table->removeRow(row);
            table->blockSignals(false);

            table->clearSelection();
            table->setCurrentCell(-1, -1);

            resizeTable();
            updateSummary();
        }
    );

    return section;
}



void StudentHub::publishFinances(){
    if(loaded && !busy)backendStatus->setText(encodeYears()==savedYears ? "Saved on server" : "Unsaved changes — click Save");
    double allCredits = 0.0;
    double allTuitionAndFees = 0.0;
    double allFunding = 0.0;
    double allBalances = 0.0;

    for (const AcademicYear &year : academicYears) {
        for (const Semester &semester : year.semesters) {
            double value = 0.0;

            for (const Course &course : semester.courses) {
                if (parseAmount(course.credits, value))
                    allCredits += value;

                if (parseAmount(course.tuition, value))
                    allTuitionAndFees += value;
            }

            for (const Entry &fee : semester.fees) {
                if (parseAmount(fee.amount, value))
                    allTuitionAndFees += value;
            }

            for (const Entry &fund : semester.funding) {
                if (parseAmount(fund.amount, value))
                    allFunding += value;
            }

            if (parseAmount(semester.universityBalance, value))
                allBalances += value;
        }
    }

    emit financesChanged(
        allCredits,
        allTuitionAndFees,
        allFunding,
        allTuitionAndFees - allFunding + allBalances
    );
}

void StudentHub::updateSummary(){
    AcademicYear *year = currentYear();

    if (!year)
        return;

    double totalCredits = 0.0;
    double totalCourseTuition = 0.0;
    double totalFees = 0.0;
    double totalFunding = 0.0;
    double totalUniversityBalance = 0.0;

    // Calculate totals across every semester
    // in the selected academic year.
    for (const Semester &semester : year->semesters) {

        for (const Course &course : semester.courses) {
            double value = 0.0;

            if (parseAmount(course.credits, value))
                totalCredits += value;

            if (parseAmount(course.tuition, value))
                totalCourseTuition += value;
        }

        for (const Entry &fee : semester.fees) {
            double value = 0.0;

            if (parseAmount(fee.amount, value))
                totalFees += value;
        }

        for (const Entry &entry : semester.funding) {
            double value = 0.0;

            if (parseAmount(entry.amount, value))
                totalFunding += value;
        }

        // University balance only affects remaining gap.
        double balance = 0.0;

        if (parseAmount(semester.universityBalance, balance))
            totalUniversityBalance += balance;
    }

    // Flat semester tuition is intentionally excluded.
    double tuitionAndFees = totalCourseTuition + totalFees;

    double remainingGap = tuitionAndFees - totalFunding + totalUniversityBalance;

    if (creditsValue)
        creditsValue->setText(QString::number(totalCredits, 'f', 1));

    if (expensesValue)
        expensesValue->setText(formatMoney(tuitionAndFees));

    if (fundingValue)
        fundingValue->setText(formatMoney(totalFunding));

    if (remainingValue)
        remainingValue->setText(formatMoney(remainingGap));

    publishFinances();
}


void StudentHub::addYear(){
    const auto actionEpoch=epoch;
    if(!loaded || busy)return;
    QInputDialog dialog(this);

    dialog.setWindowTitle("Add academic year");
    dialog.setLabelText("Enter the starting year:");
    dialog.setInputMode(QInputDialog::IntInput);
    dialog.setIntRange(1900, 2200);
    dialog.setIntValue(QDate::currentDate().year());
    dialog.setStyleSheet(studentDialogStyle());
    dialog.setMinimumWidth(340);

    if (dialog.exec() != QDialog::Accepted || actionEpoch!=epoch)
        return;

    int startYear = dialog.intValue();

    for (const AcademicYear &year : academicYears) {
        if (year.startYear == startYear) {
            QMessageBox message(this);
            message.setWindowTitle("Year already exists");
            message.setText("This academic year already exists.");
            message.setIcon(QMessageBox::Information);
            message.setStandardButtons(QMessageBox::Ok);
            message.setStyleSheet(studentDialogStyle());
            message.exec();
            return;
        }
    }

    AcademicYear year;
    year.startYear = startYear;
    academicYears.append(year);

    std::sort(
        academicYears.begin(),
        academicYears.end(),
        [](const AcademicYear &a, const AcademicYear &b) {
            return a.startYear < b.startYear;
        }
    );

    for (int i = 0; i < academicYears.size(); ++i) {
        if (academicYears[i].startYear == startYear) {
            selectedYear = i;
            break;
        }
    }

    selectedSemester = -1;

    QTimer::singleShot(0, this, [this]() {
        render();
    });
}


void StudentHub::removeYear(){
    const auto actionEpoch=epoch;
    if(!loaded || busy)return;
    if (!currentYear())
        return;

    QMessageBox message(this);

    message.setWindowTitle("Delete academic year");
    message.setText(
        "Are you sure you want to delete this academic year "
        "and all its data?"
    );
    message.setIcon(QMessageBox::Warning);
    message.setStandardButtons(
        QMessageBox::Yes | QMessageBox::No
    );
    message.setDefaultButton(QMessageBox::No);
    message.setStyleSheet(studentDialogStyle());
    message.setMinimumWidth(360);

    if (message.exec() != QMessageBox::Yes || actionEpoch!=epoch)
        return;

    academicYears.removeAt(selectedYear);

    selectedYear = -1;
    selectedSemester = -1;

    // Update Dashboard after deleting an academic year
    publishFinances();

    QTimer::singleShot(0, this, [this]() {
        render();
    });
}





void StudentHub::addSemester(){
    const auto actionEpoch=epoch;
    if(!loaded || busy)return;
    AcademicYear *year = currentYear();

    if (!year)
        return;

    QStringList terms = {
        "Fall",
        "Winter",
        "Summer"
    };

    QInputDialog dialog(this);

    dialog.setWindowTitle("Add semester");
    dialog.setLabelText("Select semester:");
    dialog.setInputMode(QInputDialog::TextInput);
    dialog.setComboBoxItems(terms);
    dialog.setComboBoxEditable(false);
    dialog.setStyleSheet(studentDialogStyle());
    dialog.setMinimumWidth(340);

    if (dialog.exec() != QDialog::Accepted || actionEpoch!=epoch)
        return;

    QString term = dialog.textValue();

    int calendarYear = term == "Fall" ? year->startYear : year->startYear + 1;

    QString name = QString("%1 %2").arg(term).arg(calendarYear);

    for (const Semester &semester : year->semesters) {
        if (semester.name == name) {
            QMessageBox message(this);
            message.setWindowTitle("Semester already exists");
            message.setText("This semester already exists.");
            message.setIcon(QMessageBox::Information);
            message.setStandardButtons(QMessageBox::Ok);
            message.setStyleSheet(studentDialogStyle());
            message.exec();
            return;
        }
    }

    Semester semester;
    semester.name = name;
    year->semesters.append(semester);

    auto semesterOrder = [](const QString &name) {
        if (name.startsWith("Fall"))
            return 0;
        if (name.startsWith("Winter"))
            return 1;
        return 2;
    };

    std::sort(
        year->semesters.begin(),
        year->semesters.end(),
        [&](const Semester &a, const Semester &b) {
            return semesterOrder(a.name) < semesterOrder(b.name);
        }
    );

    for (int i = 0; i < year->semesters.size(); ++i) {
        if (year->semesters[i].name == name) {
            selectedSemester = i;
            break;
        }
    }

    QTimer::singleShot(0, this, [this]() {
        render();
    });
}




void StudentHub::removeSemester(){
    const auto actionEpoch=epoch;
    if(!loaded || busy)return;
    AcademicYear *year = currentYear();

    if (!year || !currentSemester())
        return;

    QMessageBox message(this);

    message.setWindowTitle("Delete semester");
    message.setText(
        "Are you sure you want to delete this semester "
        "and all its data?"
    );
    message.setIcon(QMessageBox::Warning);
    message.setStandardButtons(
        QMessageBox::Yes | QMessageBox::No
    );
    message.setDefaultButton(QMessageBox::No);
    message.setStyleSheet(studentDialogStyle());
    message.setMinimumWidth(360);

    if (message.exec() != QMessageBox::Yes || actionEpoch!=epoch)
        return;

    year->semesters.removeAt(selectedSemester);

    selectedSemester = -1;

    // Update Dashboard after deleting a semester
    publishFinances();

    QTimer::singleShot(0, this, [this]() {
        render();
    });
}

QJsonArray StudentHub::encodeYears() const {
    auto amount=[](const QString& s,int scale){
        if(s.trimmed().isEmpty())return qint64(0);
        double value=0;
        if(!parseAmount(s,value) || qAbs(value)>1e9)return qint64(-1000000000001LL);
        return qint64(qRound64(value*scale));
    };
    QJsonArray years;
    for(const auto& year:academicYears){
        QJsonArray terms;
        for(const auto& term:year.semesters){
            QJsonArray courses,fees,funding;
            for(const auto& c:term.courses)courses.append(QJsonObject{{"code",c.code},{"name",c.name},{"credits_milli",amount(c.credits,1000)},{"tuition_cents",amount(c.tuition,100)}});
            for(const auto& f:term.fees)fees.append(QJsonObject{{"name",f.name},{"amount_cents",amount(f.amount,100)}});
            for(const auto& f:term.funding)funding.append(QJsonObject{{"name",f.name},{"amount_cents",amount(f.amount,100)}});
            terms.append(QJsonObject{{"name",term.name},{"courses",courses},{"fees",fees},{"funding",funding},{"flat_tuition_cents",amount(term.flatTuition,100)},{"university_balance_cents",amount(term.universityBalance,100)}});
        }
        years.append(QJsonObject{{"start_year",year.startYear},{"semesters",terms}});
    }
    return years;
}
void StudentHub::decodeYears(const QJsonArray& years){
    academicYears.clear();
    for(const auto& value:years){
        auto y=value.toObject();AcademicYear year{};year.startYear=y["start_year"].toInt();
        for(const auto& value:y["semesters"].toArray()){
            auto t=value.toObject();Semester term;term.name=t["name"].toString();
            term.flatTuition=QString::number(t["flat_tuition_cents"].toInteger()/100.0,'f',2);
            term.universityBalance=QString::number(t["university_balance_cents"].toInteger()/100.0,'f',2);
            for(const auto& value:t["courses"].toArray()){
                auto c=value.toObject();term.courses.append({c["code"].toString(),c["name"].toString(),QString::number(c["credits_milli"].toInteger()/1000.0,'f',3),QString::number(c["tuition_cents"].toInteger()/100.0,'f',2)});
            }
            for(const auto& value:t["fees"].toArray()){auto f=value.toObject();term.fees.append({f["name"].toString(),QString::number(f["amount_cents"].toInteger()/100.0,'f',2)});}
            for(const auto& value:t["funding"].toArray()){auto f=value.toObject();term.funding.append({f["name"].toString(),QString::number(f["amount_cents"].toInteger()/100.0,'f',2)});}
            year.semesters.append(term);
        }
        academicYears.append(year);
    }
    selectedYear=academicYears.isEmpty()?-1:0;
    selectedSemester=selectedYear<0 || academicYears[0].semesters.isEmpty()?-1:0;
}
void StudentHub::reloadFromServer(){
    if(!ApiClient::instance()->authenticated() || busy)return;
    busy=true;editor->setEnabled(false);saveButton->setEnabled(false);reloadButton->setEnabled(false);
    backendStatus->setText("Loading student plan...");
    ApiClient::instance()->getStudentHub(this,[this](const QJsonValue& value,const QString& error){
        busy=false;reloadButton->setEnabled(true);
        if(!error.isEmpty()){backendStatus->setText(error);return;}
        const auto plan=value.toObject();revision=plan["revision"].toInteger();decodeYears(plan["years"].toArray());savedYears=encodeYears();loaded=true;
        editor->setEnabled(true);saveButton->setEnabled(true);render();publishFinances();backendStatus->setText("Saved on server");
    });
}
void StudentHub::saveToServer(){
    if(!loaded || busy || !ApiClient::instance()->authenticated())return;
    QJsonArray years;
    try{years=encodeYears();}catch(const std::exception& e){backendStatus->setText(e.what());return;}
    busy=true;editor->setEnabled(false);saveButton->setEnabled(false);reloadButton->setEnabled(false);backendStatus->setText("Saving...");
    ApiClient::instance()->saveStudentHubDetailed(years,revision,this,[this,years](const QJsonValue& value,const ApiError& error){
        busy=false;reloadButton->setEnabled(true);
        if(error.failed()){
            if(error.httpStatus==400 || error.kind==ApiErrorKind::InvalidRequest){
                editor->setEnabled(true);saveButton->setEnabled(true);backendStatus->setText(error.displayMessage());return;
            }
            backendStatus->setText(error.displayMessage()+" Reload before saving again.");
            // Keep unsaved edits visible, but require a read after an uncertain write or conflict.
            return;
        }
        revision=value.toObject()["revision"].toInteger();savedYears=years;
        editor->setEnabled(true);saveButton->setEnabled(true);publishFinances();backendStatus->setText("Saved on server");
    });
}
