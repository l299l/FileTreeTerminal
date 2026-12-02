#pragma once

#include "filesortproxy.h"

#include <QList>
#include <QPointer>
#include <QWidget>

#include <atomic>
#include <memory>

class QAction;
class QActionGroup;
class QFileSystemModel;
class QLabel;
class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QMenu;
class QStackedWidget;
class QThread;
class QTimer;
class QTreeView;

namespace Konsole
{
class SessionController;
}

class FileTreeWidget : public QWidget
{
    Q_OBJECT

public:
    explicit FileTreeWidget(QWidget *parent = nullptr);
    ~FileTreeWidget() override;

    void setCurrentController(Konsole::SessionController *controller);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    QMenu *createSortMenu();
    void setSortMode(FileSortProxy::SortMode mode);
    void setSortOrder(Qt::SortOrder order);

    void setRootPath(const QString &path);
    void revealPath(const QString &path);
    void onTerminalDirectoryChanged(const QString &path);
    void onActivated(const QModelIndex &index);
    void activatePath(const QString &path);
    void showContextMenuForPath(const QString &path, bool isDir, const QPoint &globalPos, bool fromSearch);
    void setShowHidden(bool show);
    void onFilterChanged(const QString &text);

    void startSearch();
    void cancelSearch();
    void onSearchFound(int generation, const QStringList &paths);
    void onSearchFinished(int generation, bool truncated);

    void changeTerminalDirectory(const QString &path);
    void insertIntoTerminal(const QString &text);
    bool terminalIsAtPrompt() const;
    QString terminalDirectory() const;

    static QString shellQuote(const QString &path);

    QFileSystemModel *m_model;
    FileSortProxy *m_proxy;
    QTreeView *m_view;
    QListWidget *m_results;
    QStackedWidget *m_stack;
    QLabel *m_pathLabel;
    QLabel *m_statusLabel;
    QLineEdit *m_searchEdit;
    QLineEdit *m_filterEdit;
    QTimer *m_searchTimer;
    QAction *m_followAction;
    QAction *m_hiddenAction;
    QAction *m_descendingAction;
    QActionGroup *m_sortGroup;
    QPointer<Konsole::SessionController> m_controller;
    QMetaObject::Connection m_dirConnection;
    QString m_rootPath;

    int m_searchGeneration = 0;
    std::shared_ptr<std::atomic_bool> m_searchCancelled;
    QList<QPointer<QThread>> m_searchThreads;
};
