// Opens a file in the app for it, as the home screen opens apps.
#pragma once
#include <QObject>

class Network;
class QUrl;

class Opener : public QObject
{
    Q_OBJECT
public:
    explicit Opener(Network *network, QObject *parent = nullptr) : QObject(parent), m_network(network) {}
    Q_INVOKABLE void open(const QString &address);
Q_SIGNALS:
    void told(const QString &text);
private:
    void mount(const QUrl &url, const QString &address);
    void openHere(const QString &path);
    Network *m_network;
};
