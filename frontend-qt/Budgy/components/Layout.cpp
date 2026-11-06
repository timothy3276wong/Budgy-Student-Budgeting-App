
#include "Layout.h"
#include "Header.h"
#include "Sidebar.h"
#include "QtIncludes.h"

// Universal application layout
Layout::Layout(QWidget *parent) : QWidget(parent){
    setObjectName("appLayout");

    QHBoxLayout *appLayout = new QHBoxLayout(this);
    appLayout->setContentsMargins(0, 0, 0, 0);
    appLayout->setSpacing(0);

    // One persistent sidebar
    sidebar = new Sidebar(this);
    appLayout->addWidget(sidebar);

    // Main application area
    QWidget *mainArea = new QWidget(this);
    mainArea->setObjectName("appMain");

    QVBoxLayout *mainLayout = new QVBoxLayout(mainArea);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);

    // One persistent header
    header = new Header("Dashboard", mainArea);
    mainLayout->addWidget(header);

    // Forward logout requests from Header to Budgy
    connect(header, &Header::logoutRequested,
            this, &Layout::logoutRequested);

    // One content area that switches pages
    QWidget *contentContainer = new QWidget(mainArea);
    contentContainer->setObjectName("appContent");

    QVBoxLayout *contentLayout = new QVBoxLayout(contentContainer);
    contentLayout->setContentsMargins(40, 40, 40, 40);

    contentStack = new QStackedWidget(contentContainer);
    contentLayout->addWidget(contentStack);

    mainLayout->addWidget(contentContainer, 1);
    appLayout->addWidget(mainArea, 1);

    // Sidebar controls navigation
    connect(sidebar, &Sidebar::pageRequested,
            this, &Layout::showPage);
}

// Registers a page without creating another Sidebar or Header
void Layout::addPage(const QString &pageId, const QString &title, QWidget *content){
    if (pageWidgets.contains(pageId) || content == nullptr) {
        return;
    }

    contentStack->addWidget(content);
    pageWidgets.insert(pageId, content);
    pageTitles.insert(pageId, title);
}

// Switches the page content and updates the shared components
void Layout::showPage(const QString &pageId){
    if (!pageWidgets.contains(pageId)) {
        return;
    }

    contentStack->setCurrentWidget(pageWidgets.value(pageId));
    header->setTitle(pageTitles.value(pageId));
    sidebar->setActivePage(pageId);
}
