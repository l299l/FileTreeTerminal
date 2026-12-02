#pragma once

#include "filesortproxy.h"

#include <QObject>
#include <QStringList>

#include <atomic>
#include <memory>

// Walks a folder recursively on a worker thread and reports matching paths in batches.
class FileSearchWorker : public QObject
{
    Q_OBJECT

public:
    static constexpr int maxResults = 2000;

    FileSearchWorker(int generation,
                     const QString &root,
                     const QString &query,
                     const FileNameFilter &fileFilter,
                     bool includeHidden,
                     std::shared_ptr<std::atomic_bool> cancelled);

    void run();

Q_SIGNALS:
    void found(int generation, const QStringList &paths);
    void finished(int generation, bool truncated);

private:
    bool queryMatches(const QString &fileName) const;

    int m_generation;
    QString m_root;
    FileNameFilter m_query;
    FileNameFilter m_fileFilter;
    bool m_includeHidden;
    std::shared_ptr<std::atomic_bool> m_cancelled;
};
