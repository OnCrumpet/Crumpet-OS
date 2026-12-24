// People can change the interface: their files go before ours.
#pragma once
#include <QFile>
#include <QObject>
#include <QQmlAbstractUrlInterceptor>
#include <QUrl>

/// A file with the same name in the person's own folder takes the place of ours.
class OwnFiles : public QObject, public QQmlAbstractUrlInterceptor
{
public:
    OwnFiles(const QString &ours, const QString &theirs) : m_ours(ours + u'/'), m_theirs(theirs + u'/') {}
    QUrl intercept(const QUrl &url, DataType) override
    {
        const QString path = url.toLocalFile();
        if (path.startsWith(m_ours))
            if (const QString own = m_theirs + path.mid(m_ours.size()); QFile::exists(own) && !own.endsWith(QLatin1String("qmldir")))
                return QUrl::fromLocalFile(own);
        return url;
    }
private:
    QString m_ours, m_theirs;
};
