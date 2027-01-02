// The lock for turning, beside the clock: whether the picture turns along with a tablet or a folded laptop.
#pragma once
#include "turning.h"
#include "words.h"
#include <Plasma/Applet>

class TurningApplet : public Plasma::Applet
{
    Q_OBJECT
    Q_PROPERTY(Turning *turning READ turning CONSTANT)
public:
    TurningApplet(QObject *parent, const KPluginMetaData &data, const QVariantList &args);
    ~TurningApplet() override;
    Turning *turning() { return &m_turning; }

private:
    Words m_words;
    Turning m_turning;
};
