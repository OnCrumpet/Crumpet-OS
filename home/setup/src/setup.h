// What the first setup asks for, and where the answers go: to systemd's own services, which keep
// them on the data partition (docs/SETTINGS.md).
#pragma once
#include "choose.h"
#include <QLocale>
#include <QObject>
#include <QTranslator>
#include <QVariantList>

class QDBusMessage;

/// The words of one language, from files named LANGUAGE.json: the English text and what it is there.
class Words : public QTranslator
{
public:
    bool read(const QStringList &files);
    QString translate(const char *context, const char *text, const char *, int) const override;
    bool isEmpty() const override { return m_words.isEmpty(); }

private:
    QHash<QString, QString> m_words;
};

class Setup : public QObject
{
    Q_OBJECT
    /// { id, name, title, help, offer }, all but the first in that language. `help` is for a first remote,
    /// `offer` and `how` for who cannot see the screen.
    Q_PROPERTY(QVariantList languages MEMBER m_languages CONSTANT)
    Q_PROPERTY(QString language MEMBER m_language NOTIFY changed)
    Q_PROPERTY(QString country MEMBER m_country NOTIFY changed)
    Q_PROPERTY(QString zone MEMBER m_zone NOTIFY changed)
    /// The layouts in use by their XKB names, "us,ru", or empty when that is not known.
    Q_PROPERTY(QString keyboard MEMBER m_keyboard NOTIFY changed)
    Q_PROPERTY(bool rightToLeft READ rightToLeft NOTIFY changed)
    /// "tv", "phone" or "desk".
    Q_PROPERTY(QString edition MEMBER m_edition CONSTANT)
    /// The language was already chosen in the installer.
    Q_PROPERTY(bool languageKnown MEMBER m_languageKnown CONSTANT)
public:
    /// The home screens' settings use this too, with folders for words of their own. The last one
    /// that has a text says how it is.
    Setup(const QString &folder, const QStringList &moreWords = {}, QObject *parent = nullptr);
    /// Starts from what the device has now, and changes nothing. An empty country is one that is
    /// not known.
    void readDevice();
    QLocale locale() const;
    bool rightToLeft() const { return QLocale(m_language).textDirection() == Qt::RightToLeft; }

    Q_INVOKABLE void setLanguage(const QString &language);
    /// What /usr/lib/crumpet-os/from-installer left. Returns whether the screen is to be read aloud.
    bool takeUp(const QString &fromInstaller);
    /// Another language in the same country, saved at once.
    Q_INVOKABLE void changeLanguage(const QString &language);
    /// { id, name } of the countries that have this language, then with `all` of all others.
    Q_INVOKABLE QVariantList countries(bool all) const;
    Q_INVOKABLE void setCountry(const QString &country);
    /// { id, name, others, time, likely } of the chosen country. Cities whose clocks always agree are one
    /// line: Canada has 28 zones, and most differ only in the past. By their clocks, and one
    /// is marked `likely`.
    Q_INVOKABLE QVariantList zones() const;
    Q_INVOKABLE void setZone(const QString &zone);
    /// { letters, signs } Chinese signs for what was typed by its sound, and how much of it they stand for.
    Q_INVOKABLE QVariantMap signsFor(const QString &sound) const;
    /// The whole words or the name that these letters are, or nothing.
    Q_INVOKABLE QString wholeWords(const QString &sound) const;
    /// Whether the letters can be read as Chinese at all.
    Q_INVOKABLE bool isSounds(const QString &letters) const;
    /// { id, name } The one that fits first, then with `all` all others.
    Q_INVOKABLE QVariantList keyboards(bool all) const;
    Q_INVOKABLE void setKeyboard(const QString &layouts);
    /// Whether this can be chosen here: "protection" of the system, "lock" of the screen, or a phone's "files" after a restart.
    Q_INVOKABLE bool canProtect(const QString &page) const;
    /// "ask", with the PIN, or "open".
    Q_INVOKABLE void protect(const QString &page, const QString &mode, const QString &pin);
    /// Notes that it was done. What ends the program is in main.cpp.
    /// `next`: a section of the home screen's settings that it should begin with.
    Q_INVOKABLE void finish(const QString &next = {});
    /// What was given to finish() last. Only once.
    Q_INVOKABLE QString takeNext();
    Q_SIGNAL void finishing();
Q_SIGNALS:
    void changed();
    /// The texts on the screen have to be made again.
    void spoken();
    /// The device has this locale from now on, "fr_CA.UTF-8".
    void localeSaved(const QString &locale);
    void isProtected();
    /// Before isProtected, if there is a code for the files now. Nobody can show it a second time.
    void recoveryKey(const QString &key);
    void couldNot(const QString &why);
    /// Instead of isProtected.
    void couldNotProtect(const QString &why);

private:
    void ask(QDBusMessage call);
    void saveLocale();
    /// Whether these are answers of this run, where one leads to the next, or what the device uses.
    bool m_asking = true;
    bool m_protecting = false;
    QString m_lock; // the PIN of the lock screen, for the page after it
    bool traditional() const;
    QString m_folder, m_keyboard, m_language = QStringLiteral("en"), m_country, m_zone, m_edition;
    bool m_languageKnown = false;
    QStringList m_moreWords;
    QVariantList m_languages;
    QList<choose::Layout> m_layouts;
    Words m_words;
};
