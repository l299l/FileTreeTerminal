#pragma once

#include <QObject>
#include <QPointer>

class QAction;
class QMenu;
class QTabBar;

namespace Konsole
{
class MainWindow;
class TabbedViewContainer;
}

// Adds "Split Left/Right With" and "Split Top/Bottom With" submenus to the context menu Konsole
// shows when a tab is right-clicked. Each submenu lists the other tabs; picking one moves that
// tab's terminal next to the right-clicked tab's terminal, so two running sessions end up side by
// side. "New Terminal" at the bottom of the submenu splits with a fresh shell instead.
class TabSplitMenu : public QObject
{
    Q_OBJECT

public:
    explicit TabSplitMenu(Konsole::MainWindow *mainWindow);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void updateActions();
    void fillSubmenu(QMenu *submenu, Qt::Orientation orientation);
    void splitWithTab(int targetIndex, int sourceIndex, Qt::Orientation orientation);
    void splitWithNewTerminal(int targetIndex, Qt::Orientation orientation);

    QPointer<Konsole::MainWindow> m_mainWindow;
    QPointer<Konsole::TabbedViewContainer> m_container;
    QPointer<QTabBar> m_tabBar;
    QPointer<QMenu> m_menu;
    QMenu *m_leftRightMenu = nullptr;
    QMenu *m_topBottomMenu = nullptr;
    QAction *m_leftRight = nullptr;
    QAction *m_topBottom = nullptr;
    QAction *m_separator = nullptr;
    int m_tabIndex = -1;
};
