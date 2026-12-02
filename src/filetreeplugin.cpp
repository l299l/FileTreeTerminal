#include "filetreeplugin.h"
#include "filetreewidget.h"
#include "tabsplitmenu.h"

#include "MainWindow.h"

#include <KActionCollection>
#include <KLocalizedString>

#include <QDockWidget>
#include <QMap>
#include <QPointer>

K_PLUGIN_CLASS_WITH_JSON(FileTreePlugin, "konsole_filetree.json")

struct FileTreePlugin::Private {
    QMap<Konsole::MainWindow *, QPointer<FileTreeWidget>> widgetForWindow;
    QMap<Konsole::MainWindow *, QPointer<QDockWidget>> dockForWindow;
};

FileTreePlugin::FileTreePlugin(QObject *parent, const QVariantList &args)
    : Konsole::IKonsolePlugin(parent, args)
    , d(std::make_unique<Private>())
{
    setName(QStringLiteral("FileTree"));
}

FileTreePlugin::~FileTreePlugin() = default;

void FileTreePlugin::createWidgetsForMainWindow(Konsole::MainWindow *mainWindow)
{
    auto *dock = new QDockWidget(mainWindow);
    auto *widget = new FileTreeWidget(dock);
    dock->setWindowTitle(i18n("File Tree"));
    dock->setWidget(widget);
    dock->setObjectName(QStringLiteral("FileTreeDock"));
    dock->setVisible(false);
    dock->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);
    mainWindow->addDockWidget(Qt::LeftDockWidgetArea, dock);

    d->widgetForWindow[mainWindow] = widget;
    d->dockForWindow[mainWindow] = dock;

    new TabSplitMenu(mainWindow);

    connect(mainWindow, &QObject::destroyed, this, [this, mainWindow] {
        d->widgetForWindow.remove(mainWindow);
        d->dockForWindow.remove(mainWindow);
    });
}

void FileTreePlugin::activeViewChanged(Konsole::SessionController *controller, Konsole::MainWindow *mainWindow)
{
    if (mainWindow == nullptr || controller == nullptr) {
        return;
    }
    if (auto widget = d->widgetForWindow.value(mainWindow)) {
        widget->setCurrentController(controller);
    }
}

QList<QAction *> FileTreePlugin::menuBarActions(Konsole::MainWindow *mainWindow) const
{
    QDockWidget *dock = d->dockForWindow.value(mainWindow);
    if (dock == nullptr) {
        return {};
    }

    auto *toggle = new QAction(QIcon::fromTheme(QStringLiteral("folder-tree")), i18n("Show File Tree"), mainWindow);
    toggle->setCheckable(true);
    mainWindow->actionCollection()->addAction(QStringLiteral("filetree_toggle"), toggle);
    mainWindow->actionCollection()->setDefaultShortcut(toggle, QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_F3));
    connect(toggle, &QAction::triggered, dock, &QDockWidget::setVisible);
    connect(dock, &QDockWidget::visibilityChanged, toggle, &QAction::setChecked);

    return {toggle};
}

#include "filetreeplugin.moc"
