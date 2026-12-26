// What a sentence asks for: "play some jazz", "a cooking show", "open the radio". It is worked out here, on the
// device, by lists of words in ask/. Nothing is sent to anybody, and nothing is kept.
#pragma once
#include <QHash>
#include <QObject>
#include <QStringList>
#include <QVariantMap>
#include <optional>

class Ask : public QObject
{
    Q_OBJECT
public:
    /// `folder` has a file with words for each language. `browser` is where Crumpet Browser keeps its settings.
    explicit Ask(const QString &folder, const QString &browser = {}, QObject *parent = nullptr);
    /// As the setup calls it: "de", "pt" and so on. English is understood beside it.
    void setLanguage(const QString &language);

    /// What the sentence may mean, the likeliest first, five at most. Each has
    ///   does   "app", "place" (a page of the settings), "radio", "video", "web", "market" or "site"
    ///   id     of the app, the page or the kind of radio
    ///   words  what to look for, or the address
    ///   sure   for the first one only: there is nothing to choose, so it can be done at once
    /// `apps` and `places` are lists of {id, name}.
    Q_INVOKABLE QVariantList answers(const QString &sentence, const QVariantList &apps, const QVariantList &places) const;

    /// The address that looks for these words with the search engine chosen in Crumpet Browser.
    Q_INVOKABLE QString webAddress(const QString &words) const;
    /// Who gets the words then, such as "google.com".
    Q_INVOKABLE QString webHost() const;
    /// YouTube's own page for TVs, at what it finds. It asks nobody to sign in there.
    Q_INVOKABLE QString videoAddress(const QString &words) const;

private:
    QVariantList answers(const QString &sentence, const QVariantList &apps, const QVariantList &places, bool first) const;
    std::optional<QVariantList> inTwo(const QString &whole, const QVariantList &apps, const QVariantList &places) const;
    enum Verb { Open, Hear, See, Want, Get, Polite };
    struct Phrase { QString words; Verb verb; bool leads = false; bool maybe = false; QString unless; };
    struct Words {
        bool together = false; ///< written without spaces between the words, or with ones that say little
        bool splits = false;   ///< l'opéra is two words
        QList<Phrase> start, end;
        QStringList articles, joins, joinsOrTitle, wishes, goTo, I, thens, beside, youTube, onYouTube, asks, games, weather;
        QHash<QString, QStringList> kinds, apps;
        QList<std::pair<QString, QString>> around; ///< "turn … on"
    };
    /// A part of a sentence, as somebody wrote it and as it is compared.
    class Line;
    struct Said;
    Words read(const QString &language) const;
    Said listen(const QString &sentence, const Words &words) const;
    /// What kind of order it was, or none.
    std::optional<Verb> keepTitle(Line &line, const Words &words) const;
    QString searchTemplate() const;
    const QString m_folder, m_browser;
    Words m_words, m_english;
};
