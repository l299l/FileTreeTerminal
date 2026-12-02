#include "filesortproxy.h"

#include <QFileInfo>
#include <QFileSystemModel>

void FileNameFilter::setPattern(const QString &pattern)
{
    m_regexes.clear();
    m_suffixes.clear();
    m_substrings.clear();

    static const QRegularExpression separators(QStringLiteral("[\\s,;]+"));
    const QStringList tokens = pattern.split(separators, Qt::SkipEmptyParts);
    for (const QString &token : tokens) {
        if (token.contains(QLatin1Char('*')) || token.contains(QLatin1Char('?')) || token.contains(QLatin1Char('['))) {
            QRegularExpression re = QRegularExpression::fromWildcard(token, Qt::CaseInsensitive, QRegularExpression::NonPathWildcardConversion);
            if (re.isValid()) {
                m_regexes.append(re);
            }
        } else if (token.startsWith(QLatin1Char('.')) && token.size() > 1) {
            m_suffixes.append(token.toLower());
        } else {
            m_substrings.append(token);
        }
    }
}

bool FileNameFilter::matches(const QString &fileName) const
{
    if (isEmpty()) {
        return true;
    }
    for (const QRegularExpression &re : m_regexes) {
        if (re.match(fileName).hasMatch()) {
            return true;
        }
    }
    const QString lower = fileName.toLower();
    for (const QString &suffix : m_suffixes) {
        if (lower.endsWith(suffix)) {
            return true;
        }
    }
    for (const QString &sub : m_substrings) {
        if (fileName.contains(sub, Qt::CaseInsensitive)) {
            return true;
        }
    }
    return false;
}

FileSortProxy::FileSortProxy(QFileSystemModel *source, QObject *parent)
    : QSortFilterProxyModel(parent)
    , m_fsModel(source)
{
    m_collator.setNumericMode(true);
    m_collator.setCaseSensitivity(Qt::CaseInsensitive);
    setSourceModel(source);
    setDynamicSortFilter(true);
    setRecursiveFilteringEnabled(false);
}

void FileSortProxy::setSortMode(SortMode mode)
{
    if (mode == m_mode) {
        return;
    }
    m_mode = mode;
    invalidate();
}

void FileSortProxy::setFilterPattern(const QString &pattern)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
    beginFilterChange();
    m_filter.setPattern(pattern);
    endFilterChange(Direction::Rows);
#else
    m_filter.setPattern(pattern);
    invalidateFilter();
#endif
}

bool FileSortProxy::fileLessThan(const QFileInfo &a, const QFileInfo &b) const
{
    const bool aDir = a.isDir();
    const bool bDir = b.isDir();
    if (aDir != bDir) {
        // Keep folders on top regardless of the sort direction.
        return sortOrder() == Qt::AscendingOrder ? aDir : bDir;
    }

    int cmp = 0;
    switch (m_mode) {
    case SortMode::Name:
        break;
    case SortMode::Extension:
        if (!aDir) {
            cmp = m_collator.compare(a.suffix(), b.suffix());
        }
        break;
    case SortMode::Size:
        if (!aDir && a.size() != b.size()) {
            cmp = a.size() < b.size() ? -1 : 1;
        }
        break;
    case SortMode::Modified: {
        const QDateTime ta = a.lastModified();
        const QDateTime tb = b.lastModified();
        if (ta != tb) {
            cmp = ta < tb ? -1 : 1;
        }
        break;
    }
    }
    if (cmp == 0) {
        cmp = m_collator.compare(a.fileName(), b.fileName());
    }
    return cmp < 0;
}

bool FileSortProxy::lessThan(const QModelIndex &left, const QModelIndex &right) const
{
    return fileLessThan(m_fsModel->fileInfo(left), m_fsModel->fileInfo(right));
}

bool FileSortProxy::filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const
{
    if (m_filter.isEmpty()) {
        return true;
    }
    const QModelIndex index = m_fsModel->index(sourceRow, 0, sourceParent);
    if (m_fsModel->isDir(index)) {
        return true;
    }
    return m_filter.matches(m_fsModel->fileName(index));
}
