#include "filesearch.h"

#include <QDirIterator>
#include <QElapsedTimer>
#include <QFileInfo>

FileSearchWorker::FileSearchWorker(int generation,
                                   const QString &root,
                                   const QString &query,
                                   const FileNameFilter &fileFilter,
                                   bool includeHidden,
                                   std::shared_ptr<std::atomic_bool> cancelled)
    : m_generation(generation)
    , m_root(root)
    , m_fileFilter(fileFilter)
    , m_includeHidden(includeHidden)
    , m_cancelled(std::move(cancelled))
{
    m_query.setPattern(query);
}

bool FileSearchWorker::queryMatches(const QString &fileName) const
{
    return m_query.matches(fileName);
}

void FileSearchWorker::run()
{
    QDir::Filters filters = QDir::AllEntries | QDir::NoDotAndDotDot | QDir::AllDirs;
    if (m_includeHidden) {
        filters |= QDir::Hidden;
    }

    QDirIterator it(m_root, filters, QDirIterator::Subdirectories);
    QStringList batch;
    int total = 0;
    bool truncated = false;
    QElapsedTimer sinceFlush;
    sinceFlush.start();

    while (it.hasNext()) {
        if (m_cancelled->load(std::memory_order_relaxed)) {
            return;
        }
        it.next();
        const QFileInfo info = it.fileInfo();
        const QString name = info.fileName();
        if (!queryMatches(name)) {
            continue;
        }
        if (!info.isDir() && !m_fileFilter.matches(name)) {
            continue;
        }
        batch.append(info.absoluteFilePath());
        if (++total >= maxResults) {
            truncated = true;
            break;
        }
        if (batch.size() >= 200 || sinceFlush.elapsed() > 150) {
            Q_EMIT found(m_generation, batch);
            batch.clear();
            sinceFlush.restart();
        }
    }

    if (!batch.isEmpty()) {
        Q_EMIT found(m_generation, batch);
    }
    Q_EMIT finished(m_generation, truncated);
}
