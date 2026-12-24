// The square for a phone's camera.
#pragma once
#include <QQuickPaintedItem>

class Picture : public QQuickPaintedItem
{
    Q_OBJECT
    Q_PROPERTY(QString text MEMBER m_text NOTIFY textChanged)
public:
    explicit Picture(QQuickItem *parent = nullptr);
    void paint(QPainter *painter) override;
Q_SIGNALS:
    void textChanged();

private:
    QString m_text;
};
