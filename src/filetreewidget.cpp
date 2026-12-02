#include "filetreewidget.h"
#include "filesearch.h"

#include "session/Session.h"
#include "session/SessionController.h"

#include <KLocalizedString>

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QClipboard>
#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QFileSystemModel>
#include <QHeaderView>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QSettings>
#include <QShortcut>
#include <QStackedWidget>
#include <QThread>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QTreeView>
#include <QUrl>
#include <QVBoxLayout>

namespace
{
const auto settingsGroup = QStringLiteral("plugins/filetree");
const auto followKey = QStringLiteral("followTerminal");
const auto hiddenKey = QStringLiteral("showHidden");
const auto sortModeKey = QStringLiteral("sortMode");
const auto sortDescendingKey = QStringLiteral("sortDescending");

constexpr int pathRole = Qt::UserRole;
constexpr int isDirRole = Qt::UserRole + 1;

void saveSetting(const QString &key, const QVariant &value)
{
    QSettings s;
    s.beginGroup(settingsGroup);
    s.setValue(key, value);
}
}

FileTreeWidget::FileTreeWidget(QWidget *parent)
    : QWidget(parent)
    , m_model(new QFileSystemModel(this))
    , m_proxy(new FileSortProxy(m_model, this))
    , m_view(new QTreeView(this))
    , m_results(new QListWidget(this))
    , m_stack(new QStackedWidget(this))
    , m_pathLabel(new QLabel(this))
    , m_statusLabel(new QLabel(this))
    , m_searchEdit(new QLineEdit(this))
    , m_filterEdit(new QLineEdit(this))
    , m_searchTimer(new QTimer(this))
{
    QSettings settings;
    settings.beginGroup(settingsGroup);

    // --- Toolbar -------------------------------------------------------------
    auto *toolbar = new QToolBar(this);
    toolbar->setIconSize(QSize(16, 16));

    toolbar->addAction(QIcon::fromTheme(QStringLiteral("go-up")), i18n("Parent Folder"), this, [this] {
        QDir dir(m_rootPath);
        if (dir.cdUp()) {
            setRootPath(dir.absolutePath());
        }
    });
    toolbar->addAction(QIcon::fromTheme(QStringLiteral("go-home")), i18n("Home"), this, [this] {
        setRootPath(QDir::homePath());
    });
    toolbar->addAction(QIcon::fromTheme(QStringLiteral("go-jump")), i18n("Go to Terminal Folder"), this, [this] {
        const QString dir = terminalDirectory();
        if (!dir.isEmpty()) {
            setRootPath(dir);
        }
    });
    toolbar->addSeparator();

    m_followAction = toolbar->addAction(QIcon::fromTheme(QStringLiteral("link")), i18n("Follow Terminal Folder"));
    m_followAction->setCheckable(true);
    m_followAction->setChecked(settings.value(followKey, true).toBool());
    connect(m_followAction, &QAction::toggled, this, [this](bool on) {
        saveSetting(followKey, on);
        if (on) {
            onTerminalDirectoryChanged(terminalDirectory());
        }
    });

    m_hiddenAction = toolbar->addAction(QIcon::fromTheme(QStringLiteral("view-hidden")), i18n("Show Hidden Files"));
    m_hiddenAction->setCheckable(true);
    m_hiddenAction->setChecked(settings.value(hiddenKey, false).toBool());
    connect(m_hiddenAction, &QAction::toggled, this, [this](bool on) {
        saveSetting(hiddenKey, on);
        setShowHidden(on);
        if (!m_searchEdit->text().trimmed().isEmpty()) {
            startSearch();
        }
    });

    toolbar->addSeparator();
    auto *sortButton = new QToolButton(toolbar);
    sortButton->setIcon(QIcon::fromTheme(QStringLiteral("view-sort")));
    sortButton->setToolTip(i18n("Sort By"));
    sortButton->setPopupMode(QToolButton::InstantPopup);
    sortButton->setMenu(createSortMenu());
    toolbar->addWidget(sortButton);

    // --- Path / search / filter ---------------------------------------------
    m_pathLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_pathLabel->setContentsMargins(4, 2, 4, 2);
    m_pathLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);

    m_searchEdit->setPlaceholderText(i18n("Search in subfolders…"));
    m_searchEdit->setToolTip(i18n("Searches file names below the shown folder.\n"
                                  "Examples: main   *.cpp   .md   test_*"));
    m_searchEdit->setClearButtonEnabled(true);
    m_searchEdit->addAction(QIcon::fromTheme(QStringLiteral("search")), QLineEdit::LeadingPosition);
    m_searchEdit->installEventFilter(this);

    m_filterEdit->setPlaceholderText(i18n("Filter, e.g. *.cpp .h readme"));
    m_filterEdit->setToolTip(i18n("Show only files matching any of these patterns (folders stay visible).\n"
                                  "*.cpp  wildcard  ·  .md  extension  ·  readme  part of the name"));
    m_filterEdit->setClearButtonEnabled(true);
    m_filterEdit->addAction(QIcon::fromTheme(QStringLiteral("view-filter")), QLineEdit::LeadingPosition);
    m_filterEdit->installEventFilter(this);

    m_searchTimer->setSingleShot(true);
    m_searchTimer->setInterval(300);
    connect(m_searchTimer, &QTimer::timeout, this, &FileTreeWidget::startSearch);
    connect(m_searchEdit, &QLineEdit::textChanged, this, [this](const QString &text) {
        if (text.trimmed().isEmpty()) {
            cancelSearch();
            m_stack->setCurrentWidget(m_view);
            m_statusLabel->hide();
        } else {
            m_searchTimer->start();
        }
    });
    connect(m_searchEdit, &QLineEdit::returnPressed, this, [this] {
        m_searchTimer->stop();
        startSearch();
    });
    connect(m_filterEdit, &QLineEdit::textChanged, this, &FileTreeWidget::onFilterChanged);

    auto *findShortcut = new QShortcut(QKeySequence::Find, this, nullptr, nullptr, Qt::WidgetWithChildrenShortcut);
    connect(findShortcut, &QShortcut::activated, this, [this] {
        m_searchEdit->setFocus();
        m_searchEdit->selectAll();
    });

    // --- Tree ---------------------------------------------------------------
    m_model->setRootPath(QDir::rootPath());
    m_model->setReadOnly(true);
    setShowHidden(m_hiddenAction->isChecked());

    m_view->setModel(m_proxy);
    m_view->setHeaderHidden(true);
    for (int column = 1; column < m_model->columnCount(); ++column) {
        m_view->hideColumn(column);
    }
    m_view->header()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_view->header()->setStretchLastSection(false);
    m_view->setSortingEnabled(false);
    m_view->setUniformRowHeights(true);
    m_view->setDragEnabled(true);
    m_view->setDragDropMode(QAbstractItemView::DragOnly);
    m_view->setContextMenuPolicy(Qt::CustomContextMenu);
    m_view->setSelectionMode(QAbstractItemView::SingleSelection);

    connect(m_view, &QTreeView::activated, this, &FileTreeWidget::onActivated);
    connect(m_view, &QTreeView::customContextMenuRequested, this, [this](const QPoint &pos) {
        const QModelIndex index = m_proxy->mapToSource(m_view->indexAt(pos));
        const QString path = index.isValid() ? m_model->filePath(index) : m_rootPath;
        const bool isDir = !index.isValid() || m_model->isDir(index);
        showContextMenuForPath(path, isDir, m_view->viewport()->mapToGlobal(pos), false);
    });

    // --- Search results -----------------------------------------------------
    m_results->setUniformItemSizes(true);
    m_results->setContextMenuPolicy(Qt::CustomContextMenu);
    m_results->setTextElideMode(Qt::ElideLeft);
    connect(m_results, &QListWidget::itemActivated, this, [this](QListWidgetItem *item) {
        activatePath(item->data(pathRole).toString());
    });
    connect(m_results, &QListWidget::customContextMenuRequested, this, [this](const QPoint &pos) {
        QListWidgetItem *item = m_results->itemAt(pos);
        if (item == nullptr) {
            return;
        }
        showContextMenuForPath(item->data(pathRole).toString(), item->data(isDirRole).toBool(), m_results->viewport()->mapToGlobal(pos), true);
    });

    m_statusLabel->setContentsMargins(4, 2, 4, 2);
    m_statusLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    m_statusLabel->hide();

    m_stack->addWidget(m_view);
    m_stack->addWidget(m_results);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(2);
    layout->addWidget(toolbar);
    layout->addWidget(m_pathLabel);
    layout->addWidget(m_searchEdit);
    layout->addWidget(m_filterEdit);
    layout->addWidget(m_stack, 1);
    layout->addWidget(m_statusLabel);

    setSortOrder(m_descendingAction->isChecked() ? Qt::DescendingOrder : Qt::AscendingOrder);
    setRootPath(QDir::homePath());
}

FileTreeWidget::~FileTreeWidget()
{
    cancelSearch();
    for (const QPointer<QThread> &thread : std::as_const(m_searchThreads)) {
        if (thread) {
            thread->wait();
        }
    }
}

bool FileTreeWidget::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::KeyPress && (watched == m_searchEdit || watched == m_filterEdit)) {
        auto *lineEdit = static_cast<QLineEdit *>(watched);
        const int key = static_cast<QKeyEvent *>(event)->key();
        if (key == Qt::Key_Escape && !lineEdit->text().isEmpty()) {
            lineEdit->clear();
            return true;
        }
        if (key == Qt::Key_Down) {
            QAbstractItemView *target = m_stack->currentWidget() == m_results ? static_cast<QAbstractItemView *>(m_results) : m_view;
            target->setFocus();
            if (!target->currentIndex().isValid() && target->model()->rowCount(target->rootIndex()) > 0) {
                target->setCurrentIndex(target->model()->index(0, 0, target->rootIndex()));
            }
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

QMenu *FileTreeWidget::createSortMenu()
{
    QSettings settings;
    settings.beginGroup(settingsGroup);
    const int savedMode = settings.value(sortModeKey, static_cast<int>(FileSortProxy::SortMode::Name)).toInt();

    auto *menu = new QMenu(this);
    m_sortGroup = new QActionGroup(menu);
    m_sortGroup->setExclusive(true);

    const std::pair<FileSortProxy::SortMode, QString> modes[] = {
        {FileSortProxy::SortMode::Name, i18n("Name")},
        {FileSortProxy::SortMode::Extension, i18n("Extension")},
        {FileSortProxy::SortMode::Size, i18n("Size")},
        {FileSortProxy::SortMode::Modified, i18n("Modified Date")},
    };
    for (const auto &[mode, label] : modes) {
        QAction *action = menu->addAction(label);
        action->setCheckable(true);
        action->setData(static_cast<int>(mode));
        action->setChecked(static_cast<int>(mode) == savedMode);
        m_sortGroup->addAction(action);
        connect(action, &QAction::triggered, this, [this, mode] {
            setSortMode(mode);
        });
    }
    m_proxy->setSortMode(static_cast<FileSortProxy::SortMode>(savedMode));

    menu->addSeparator();
    m_descendingAction = menu->addAction(i18n("Descending"));
    m_descendingAction->setCheckable(true);
    m_descendingAction->setChecked(settings.value(sortDescendingKey, false).toBool());
    connect(m_descendingAction, &QAction::toggled, this, [this](bool on) {
        saveSetting(sortDescendingKey, on);
        setSortOrder(on ? Qt::DescendingOrder : Qt::AscendingOrder);
    });

    return menu;
}

void FileTreeWidget::setSortMode(FileSortProxy::SortMode mode)
{
    saveSetting(sortModeKey, static_cast<int>(mode));
    m_proxy->setSortMode(mode);
    setSortOrder(m_descendingAction->isChecked() ? Qt::DescendingOrder : Qt::AscendingOrder);
}

void FileTreeWidget::setSortOrder(Qt::SortOrder order)
{
    m_proxy->sort(0, order);
}

void FileTreeWidget::setCurrentController(Konsole::SessionController *controller)
{
    if (controller == m_controller) {
        return;
    }
    disconnect(m_dirConnection);
    m_controller = controller;
    if (controller == nullptr) {
        return;
    }
    m_dirConnection = connect(controller, &Konsole::SessionController::currentDirectoryChanged, this, &FileTreeWidget::onTerminalDirectoryChanged);
    onTerminalDirectoryChanged(terminalDirectory());
}

void FileTreeWidget::setRootPath(const QString &path)
{
    const QFileInfo info(path);
    if (!info.isDir()) {
        return;
    }
    const QString newRoot = info.absoluteFilePath();
    const bool changed = newRoot != m_rootPath;
    m_rootPath = newRoot;
    m_view->setRootIndex(m_proxy->mapFromSource(m_model->index(m_rootPath)));
    m_pathLabel->setText(QDir(m_rootPath) == QDir::home() ? QStringLiteral("~") : m_rootPath);
    m_pathLabel->setToolTip(m_rootPath);

    if (changed && !m_searchEdit->text().trimmed().isEmpty()) {
        m_searchTimer->start();
    }
}

void FileTreeWidget::revealPath(const QString &path)
{
    const QFileInfo info(path);
    m_searchEdit->clear();
    setRootPath(info.absolutePath());
    const QModelIndex index = m_proxy->mapFromSource(m_model->index(info.absoluteFilePath()));
    if (index.isValid()) {
        m_view->setCurrentIndex(index);
        m_view->scrollTo(index);
    } else {
        // The model may still be loading the folder; select it once it shows up.
        QTimer::singleShot(250, this, [this, path] {
            const QModelIndex late = m_proxy->mapFromSource(m_model->index(path));
            if (late.isValid()) {
                m_view->setCurrentIndex(late);
                m_view->scrollTo(late);
            }
        });
    }
    m_view->setFocus();
}

void FileTreeWidget::onTerminalDirectoryChanged(const QString &path)
{
    if (m_followAction->isChecked() && !path.isEmpty()) {
        setRootPath(path);
    }
}

void FileTreeWidget::onActivated(const QModelIndex &index)
{
    activatePath(m_model->filePath(m_proxy->mapToSource(index)));
}

void FileTreeWidget::activatePath(const QString &path)
{
    if (QFileInfo(path).isDir()) {
        if (terminalIsAtPrompt()) {
            changeTerminalDirectory(path);
        }
        m_searchEdit->clear();
        setRootPath(path);
        return;
    }
    QDesktopServices::openUrl(QUrl::fromLocalFile(path));
}

void FileTreeWidget::showContextMenuForPath(const QString &path, bool isDir, const QPoint &globalPos, bool fromSearch)
{
    QMenu menu(this);

    if (isDir) {
        auto *cd = menu.addAction(QIcon::fromTheme(QStringLiteral("utilities-terminal")), i18n("cd Here"), this, [this, path] {
            changeTerminalDirectory(path);
            m_searchEdit->clear();
            setRootPath(path);
        });
        cd->setEnabled(terminalIsAtPrompt());
        menu.addAction(QIcon::fromTheme(QStringLiteral("folder-open")), i18n("Show as Root"), this, [this, path] {
            m_searchEdit->clear();
            setRootPath(path);
        });
    } else {
        menu.addAction(QIcon::fromTheme(QStringLiteral("document-open")), i18n("Open"), this, [path] {
            QDesktopServices::openUrl(QUrl::fromLocalFile(path));
        });
    }

    if (fromSearch) {
        menu.addAction(QIcon::fromTheme(QStringLiteral("go-jump")), i18n("Show in Tree"), this, [this, path] {
            revealPath(path);
        });
    }

    menu.addAction(QIcon::fromTheme(QStringLiteral("system-file-manager")), i18n("Open in File Manager"), this, [path, isDir] {
        const QString dir = isDir ? path : QFileInfo(path).absolutePath();
        QDesktopServices::openUrl(QUrl::fromLocalFile(dir));
    });
    menu.addSeparator();
    menu.addAction(QIcon::fromTheme(QStringLiteral("edit-paste")), i18n("Insert Path into Terminal"), this, [this, path] {
        insertIntoTerminal(shellQuote(path) + QLatin1Char(' '));
    });
    menu.addAction(QIcon::fromTheme(QStringLiteral("edit-copy")), i18n("Copy Path"), this, [path] {
        QApplication::clipboard()->setText(path);
    });

    menu.exec(globalPos);
}

void FileTreeWidget::setShowHidden(bool show)
{
    QDir::Filters filters = QDir::AllEntries | QDir::NoDotAndDotDot | QDir::AllDirs;
    if (show) {
        filters |= QDir::Hidden;
    }
    m_model->setFilter(filters);
}

void FileTreeWidget::onFilterChanged(const QString &text)
{
    m_proxy->setFilterPattern(text);
    if (!m_searchEdit->text().trimmed().isEmpty()) {
        m_searchTimer->start();
    }
}

void FileTreeWidget::cancelSearch()
{
    m_searchTimer->stop();
    if (m_searchCancelled) {
        m_searchCancelled->store(true);
        m_searchCancelled.reset();
    }
    ++m_searchGeneration;
}

void FileTreeWidget::startSearch()
{
    cancelSearch();
    const QString query = m_searchEdit->text().trimmed();
    if (query.isEmpty() || m_rootPath.isEmpty()) {
        return;
    }

    m_results->clear();
    m_stack->setCurrentWidget(m_results);
    m_statusLabel->setText(i18n("Searching…"));
    m_statusLabel->show();

    m_searchCancelled = std::make_shared<std::atomic_bool>(false);
    auto *worker = new FileSearchWorker(m_searchGeneration, m_rootPath, query, m_proxy->nameFilter(), m_hiddenAction->isChecked(), m_searchCancelled);
    QThread *thread = QThread::create([worker] {
        worker->run();
    });
    connect(worker, &FileSearchWorker::found, this, &FileTreeWidget::onSearchFound);
    connect(worker, &FileSearchWorker::finished, this, &FileTreeWidget::onSearchFinished);
    connect(thread, &QThread::finished, worker, &QObject::deleteLater);
    connect(thread, &QThread::finished, thread, &QObject::deleteLater);

    m_searchThreads.removeAll(nullptr);
    m_searchThreads.append(thread);
    thread->start(QThread::LowPriority);
}

void FileTreeWidget::onSearchFound(int generation, const QStringList &paths)
{
    if (generation != m_searchGeneration) {
        return;
    }
    const QIcon folderIcon = QIcon::fromTheme(QStringLiteral("folder"));
    const QIcon fileIcon = QIcon::fromTheme(QStringLiteral("text-x-generic"));

    const QDir root(m_rootPath);
    for (const QString &path : paths) {
        const bool isDir = QFileInfo(path).isDir();
        auto *item = new QListWidgetItem(isDir ? folderIcon : fileIcon, root.relativeFilePath(path), m_results);
        item->setData(pathRole, path);
        item->setData(isDirRole, isDir);
        item->setToolTip(path);
    }
    m_statusLabel->setText(i18np("Searching… %1 result", "Searching… %1 results", m_results->count()));
}

void FileTreeWidget::onSearchFinished(int generation, bool truncated)
{
    if (generation != m_searchGeneration) {
        return;
    }
    m_searchCancelled.reset();
    const int count = m_results->count();
    if (count == 0) {
        m_statusLabel->setText(i18n("No matches"));
    } else if (truncated) {
        m_statusLabel->setText(i18n("Showing first %1 results", count));
    } else {
        m_statusLabel->setText(i18np("%1 result", "%1 results", count));
    }
}

void FileTreeWidget::changeTerminalDirectory(const QString &path)
{
    if (!m_controller || !m_controller->session()) {
        return;
    }
    m_controller->session()->sendTextToTerminal(QStringLiteral("cd ") + shellQuote(path), QLatin1Char('\r'));
}

void FileTreeWidget::insertIntoTerminal(const QString &text)
{
    if (!m_controller || !m_controller->session()) {
        return;
    }
    m_controller->session()->sendTextToTerminal(text);
}

bool FileTreeWidget::terminalIsAtPrompt() const
{
    if (!m_controller || !m_controller->session()) {
        return false;
    }
    return !m_controller->session()->isForegroundProcessActive();
}

QString FileTreeWidget::terminalDirectory() const
{
    if (!m_controller) {
        return {};
    }
    return m_controller->currentDir();
}

QString FileTreeWidget::shellQuote(const QString &path)
{
    QString quoted = path;
    quoted.replace(QLatin1Char('\''), QStringLiteral("'\\''"));
    return QLatin1Char('\'') + quoted + QLatin1Char('\'');
}
