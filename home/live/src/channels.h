// The channels of this home and their guide, as they are kept on the device.
#pragma once
#include "receiver.h"
#include <QDateTime>
#include <QJsonObject>

struct Channel {
    Place place;
    Service service;
    bool favourite = false, away = false; // away: the person does not want to see it
    /// Nothing else is called like this.
    QString id() const { return service.guide; }
    QString number() const;
    /// What it is called, or its number for one without a name.
    QString name() const { return service.name.isEmpty() ? number() : service.name; }
};

class Channels
{
public:
    /// FOLDER: where the list is kept. CACHE: where the guide is.
    Channels(const QString &folder, const QString &cache);
    const QList<Channel> &all() const { return m_all; }
    /// Those to go through with the remote.
    QList<Channel> shown() const;
    int encrypted() const;
    /// While looking for channels: a list of its own, which takes the place of the old one at the end.
    void begin() { m_found.clear(); }
    void found(const News &news);
    int foundSoFar() const;
    /// False, and all stays as it was, when nothing was found. Were all of them put away, they come back.
    bool finish();
    /// From a frequency that is being watched. True if a name or number changed.
    bool learn(const News &news);
    void setFavourite(const QString &id, bool is);
    void setAway(const QString &id, bool is);
    QList<Place> places() const;
    /// What is on between these two times, one after the other.
    QList<Programme> guide(const QString &id, qint64 from, qint64 to) const;
    /// Together with what the search for the guide has saved meanwhile.
    void saveGuide();
    /// Takes that in. True if there was something.
    bool readGuide();
    /// The channel for what was typed, such as "5", "5.1" or "51" for 5.1. -1 if there is none.
    static int find(const QList<Channel> &shown, const QString &typed);
private:
    void save() const;
    void sort(QList<Channel> &list) const;
    void add(const QHash<QString, Guide> &guides);
    bool knows(const QString &id) const;
    const QString m_file, m_guideFile;
    QList<Channel> m_all, m_found;
    QHash<QString, Guide> m_guides;
    QDateTime m_guideOf; // the file, as it was read or written last
};
