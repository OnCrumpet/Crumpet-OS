// The towns there are, looked for on the device: what someone types goes nowhere. places/ has the list.
#pragma once
#include <QList>
#include <QString>
#include <QVariantList>

class Towns
{
public:
    struct Town {
        QString name;      ///< as this language calls it
        QString first, own; ///< GeoNames' own name for it, and what it is called there
        QString country;   ///< "CA"
        int region = -1;
        double lat = 0, lon = 0;
        QString zone;
    };
    /// `folder` is places/. The list is read on first use, which takes a moment.
    Towns(const QString &folder, const QString &language) : m_folder(folder), m_language(language) {}
    /// The largest first. What starts with the words comes before what only holds them.
    QList<Town> find(const QString &typed, int most);
    /// The largest of a country, those of a time zone first.
    QList<Town> largest(const QString &country, const QString &zone, int most);
    QString regionOf(const Town &town);
    /// The countries that have any.
    QStringList countries();
    /// Small letters without accents, so that "Malmo" and "malmö" are the same. For any alphabet.
    static QString plain(const QString &text);

private:
    void read();
    QString m_folder, m_language;
    QList<Town> m_towns;
    QList<QString> m_keys; ///< every name of each, plain, with "\n" before each
    QStringList m_regions;
};
