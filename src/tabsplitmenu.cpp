#include "tabsplitmenu.h"

#include "MainWindow.h"
#include "ViewManager.h"
#include "terminalDisplay/TerminalDisplay.h"
#include "widgets/ViewContainer.h"
#include "widgets/ViewSplitter.h"

#include <KActionCollection>
#include <KLocalizedString>

#include <QContextMenuEvent>
#include <QCursor>
#include <QMenu>
#include <QTabBar>

TabSplitMenu::TabSplitMenu(Konsole::MainWindow *mainWindow)
    : QObject(mainWindow)
    , m_mainWindow(mainWindow)
{
    if (mainWindow->viewManager() == nullptr) {
        return;
    }
    m_container = mainWindow->viewManager()->activeContainer();
    if (!m_container) {
        return;
    }
    m_tabBar = m_container->tabBar();

    // Konsole keeps its tab context menu private; it is a direct QMenu child of the tab bar
    // holding the "tab-close" action.
    const auto menus = m_tabBar->findChildren<QMenu *>(QString(), Qt::FindDirectChildrenOnly);
    for (QMenu *menu : menus) {
        const auto actions = menu->actions();
        for (QAction *action : actions) {
            if (action->objectName() == QLatin1String("tab-close")) {
                m_menu = menu;
                break;
            }
        }
        if (m_menu) {
            break;
        }
    }
    if (!m_menu) {
        return;
    }

    QAction *closeAction = nullptr;
    const auto actions = m_menu->actions();
    for (QAction *action : actions) {
        if (action->objectName() == QLatin1String("tab-close")) {
            closeAction = action;
        }
    }

    m_leftRightMenu = new QMenu(i18n("Split Left/Right With"), m_menu);
    m_leftRightMenu->setIcon(QIcon::fromTheme(QStringLiteral("view-split-left-right")));
    m_topBottomMenu = new QMenu(i18n("Split Top/Bottom With"), m_menu);
    m_topBottomMenu->setIcon(QIcon::fromTheme(QStringLiteral("view-split-top-bottom")));
    m_leftRight = m_leftRightMenu->menuAction();
    m_topBottom = m_topBottomMenu->menuAction();
    m_separator = new QAction(m_menu);
    m_separator->setSeparator(true);
    m_menu->insertAction(closeAction, m_leftRight);
    m_menu->insertAction(closeAction, m_topBottom);
    m_menu->insertAction(closeAction, m_separator);

    connect(m_menu, &QMenu::aboutToShow, this, &TabSplitMenu::updateActions);

    // Konsole computes the clicked tab inside its own slot; record it ourselves before that runs.
    m_tabBar->installEventFilter(this);
}

bool TabSplitMenu::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_tabBar && event->type() == QEvent::ContextMenu) {
        m_tabIndex = m_tabBar->tabAt(static_cast<QContextMenuEvent *>(event)->pos());
    }
    return QObject::eventFilter(watched, event);
}

void TabSplitMenu::updateActions()
{
    if (!m_container || !m_tabBar) {
        return;
    }
    if (m_tabIndex < 0) {
        m_tabIndex = m_tabBar->tabAt(m_tabBar->mapFromGlobal(QCursor::pos()));
    }
    const bool valid = m_tabIndex >= 0 && m_tabIndex < m_container->count();
    m_leftRight->setEnabled(valid);
    m_topBottom->setEnabled(valid);
    if (valid) {
        fillSubmenu(m_leftRightMenu, Qt::Horizontal);
        fillSubmenu(m_topBottomMenu, Qt::Vertical);
    }
}

void TabSplitMenu::fillSubmenu(QMenu *submenu, Qt::Orientation orientation)
{
    submenu->clear();
    const int target = m_tabIndex;
    const int current = m_container->currentIndex();

    // The tab you were working in comes first, then the rest in tab order.
    QList<int> order;
    if (current != target && current >= 0) {
        order.append(current);
    }
    for (int i = 0; i < m_container->count(); ++i) {
        if (i != target && i != current) {
            order.append(i);
        }
    }

    for (int source : std::as_const(order)) {
        QString text = m_tabBar->tabText(source);
        text.replace(QLatin1Char('&'), QStringLiteral("&&"));
        QAction *action = submenu->addAction(m_tabBar->tabIcon(source), text);
        connect(action, &QAction::triggered, this, [this, target, source, orientation] {
            splitWithTab(target, source, orientation);
        });
    }
    if (!order.isEmpty()) {
        submenu->addSeparator();
    }
    QAction *newTerminal = submenu->addAction(QIcon::fromTheme(QStringLiteral("utilities-terminal")), i18n("New Terminal"));
    connect(newTerminal, &QAction::triggered, this, [this, target, orientation] {
        splitWithNewTerminal(target, orientation);
    });
}

void TabSplitMenu::splitWithNewTerminal(int targetIndex, Qt::Orientation orientation)
{
    m_tabIndex = -1;
    if (!m_container || !m_mainWindow || targetIndex < 0 || targetIndex >= m_container->count()) {
        return;
    }
    m_container->setCurrentIndex(targetIndex);
    const QString name = orientation == Qt::Horizontal ? QStringLiteral("split-view-left-right") : QStringLiteral("split-view-top-bottom");
    if (QAction *action = m_mainWindow->actionCollection()->action(name)) {
        action->trigger();
    }
}

void TabSplitMenu::splitWithTab(int targetIndex, int sourceIndex, Qt::Orientation orientation)
{
    m_tabIndex = -1;
    if (!m_container || targetIndex == sourceIndex) {
        return;
    }
    const int count = m_container->count();
    if (targetIndex < 0 || targetIndex >= count || sourceIndex < 0 || sourceIndex >= count) {
        return;
    }

    Konsole::ViewSplitter *target = m_container->viewSplitterAt(targetIndex);
    Konsole::ViewSplitter *source = m_container->viewSplitterAt(sourceIndex);
    if (target == nullptr || source == nullptr) {
        return;
    }
    target->clearMaximized();
    source->clearMaximized();

    Konsole::TerminalDisplay *display = source->activeTerminalDisplay();
    if (display == nullptr) {
        return;
    }

    // Show the target tab first: once the source tab loses its only terminal Konsole removes it,
    // which would otherwise shift indexes and activate some unrelated tab.
    m_container->setCurrentIndex(targetIndex);
    if (Konsole::TerminalDisplay *targetDisplay = target->activeTerminalDisplay()) {
        targetDisplay->setFocus(Qt::OtherFocusReason);
    }

    // Same steps Konsole uses when a terminal is dragged onto another tab's terminal.
#ifdef KONSOLE_HAS_CONTAINER_WIDGET
    if (QWidget *oldWidget = Konsole::ViewSplitter::containerWidgetForDisplay(display)) {
        oldWidget->setVisible(false);
        oldWidget->setParent(nullptr);
    }
    // The picked tab's terminal goes first (left/top), the right-clicked tab's after it.
    target->addTerminalDisplay(display, orientation, Konsole::ViewSplitter::AddBehavior::AddBefore);
    if (QWidget *newWidget = Konsole::ViewSplitter::containerWidgetForDisplay(display)) {
        newWidget->setVisible(true);
    }
#else
    display->setVisible(false);
    display->setParent(nullptr);
    target->addTerminalDisplay(display, orientation);
    display->setVisible(true);
#endif
    display->setFocus(Qt::OtherFocusReason);
}
