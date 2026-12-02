#pragma once

#include <QCollator>
#include <QList>
#include <QRegularExpression>
#include <QSortFilterProxyModel>

class QFileSystemModel;

// Matches file names against a user-typed pattern list such as "*.cpp *.h", ".md" or "readme".
//   token with * or ?  -> wildcard match on the whole name
//   token starting "." -> extension match
//   anything else      -> case-insensitive substring match
// A name matches when it matches any token. An empty pattern matches everything.
class FileNameFilter
{
public:
    void setPattern(const QString &pattern);
    bool isEmpty() const { return m_regexes.isEmpty() && m_suffixes.isEmpty() && m_substrings.isEmpty(); }
    bool matches(const QString &fileName) const;

private:
    QList<QRegularExpression> m_regexes;
    QStringList m_suffixes;
    QStringList m_substrings;
};

class FileSortProxy : public QSortFilterProxyModel
{
    Q_OBJECT

public:
    enum class SortMode { Name, Extension, Size, Modified };
    Q_ENUM(SortMode)

    explicit FileSortProxy(QFileSystemModel *source, QObject *parent = nullptr);

    void setSortMode(SortMode mode);
    SortMode sortMode() const { return m_mode; }

    void setFilterPattern(const QString &pattern);
    const FileNameFilter &nameFilter() const { return m_filter; }

    // Compares two file infos with the current mode; directories always come first.
    bool fileLessThan(const class QFileInfo &a, const class QFileInfo &b) const;

protected:
    bool lessThan(const QModelIndex &left, const QModelIndex &right) const override;
    bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override;

private:
    QFileSystemModel *m_fsModel;
    SortMode m_mode = SortMode::Name;
    FileNameFilter m_filter;
    QCollator m_collator;
};
