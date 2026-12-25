// Opens a file in the app for it, as the home screen opens apps.
#pragma once
#include <QObject>

class Network;

class Opener : public QObject
{
    Q_OBJECT
public:
    explicit Opener(Network *network, QObject *parent = nullptr) : QObject(parent), m_network(network) {}
    ~Opener() override { letGo(); }
    void letGo();
    Q_INVOKABLE void open(const QString &address);
Q_SIGNALS:
    void told(const QString &text);
    /// Something will come, or told() says why not.
    void opening(const QString &name);
private:
    void mount(const QString &address);
    void openHere(const QString &path);
    Network *m_network;
    QString m_shown;
};
