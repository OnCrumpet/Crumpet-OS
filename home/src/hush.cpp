#include "hush.h"
#include <PulseAudioQt/Client>
#include <PulseAudioQt/Context>
#include <PulseAudioQt/SinkInput>
#include <QTimer>
#include <algorithm>

using namespace Qt::StringLiterals;
using namespace PulseAudioQt;

Hush::Hush(QObject *parent)
    : QObject(parent)
    , m_settings(u"crumpet-home"_s, u"silenced"_s)
{
    auto *context = Context::instance();
    connect(context, &Context::sinkInputAdded, this, [this](SinkInput *input) {
        // Whose it is may be told a moment later.
        connect(input, &SinkInput::clientChanged, this, [this, input] { look(input); });
        connect(input, &PulseObject::propertiesChanged, this, [this, input] { look(input); });
        connect(input, &VolumeObject::mutedChanged, this, [this, input] { look(input); });
        look(input);
    });
    connect(context, &Context::clientAdded, this, &Hush::lookAtAll);
    lookAtAll();
}

void Hush::only(const Whose &whose)
{
    m_whose = whose;
    lookAtAll();
}

void Hush::lookAtAll()
{
    const auto inputs = Context::instance()->sinkInputs();
    for (SinkInput *input : inputs)
        look(input);
}

QVariantMap Hush::says(SinkInput *input)
{
    QVariantMap says = input->properties();
    if (const Client *client = input->client())
        for (const auto &[name, value] : client->properties().asKeyValueRange())
            if (!says.contains(name))
                says.insert(name, value);
    return says;
}

bool Hush::theirs(const QVariantMap &says) const
{
    // The sound server finds this out by itself, for an app in a Flatpak.
    QString app = says.value(u"pipewire.access.portal.app_id"_s).toString();
    if (app.isEmpty())
        app = says.value(u"application.id"_s).toString();
    return !m_whose.nobody() && m_whose.has(app, Whose::unitOf(says.value(u"application.process.id"_s).toUInt()));
}

silence::Do Hush::about(SinkInput *input) const
{
    const QVariantMap what = says(input);
    const QString key = silence::keyOf(what);
    const auto all = Context::instance()->sinkInputs();
    const bool shared = std::any_of(all.cbegin(), all.cend(), [&](SinkInput *one) {
        const QVariantMap its = says(one);
        return silence::keyOf(its) == key && theirs(its);
    });
    return silence::about(theirs(what), input->isMuted(), m_settings.value(u"keys"_s).toStringList().contains(key), shared);
}

void Hush::look(SinkInput *input)
{
    const QString key = silence::keyOf(says(input));
    QStringList silenced = m_settings.value(u"keys"_s).toStringList();
    switch (about(input)) {
    case silence::Do::Nothing:
        return;
    case silence::Do::Silence:
        // Written down first, or a power cut in between would leave it silent.
        if (!key.isEmpty() && !silenced.contains(key)) {
            m_settings.setValue(u"keys"_s, silenced << key);
            m_settings.sync();
        }
        input->setMuted(true);
        return;
    case silence::Do::Restore:
        input->setMuted(false);
        return;
    case silence::Do::CrossOut:
        // Not at once: the sound server gives a new sound its old silence back a moment after it began.
        QTimer::singleShot(5000, input, [this, input, key] {
            if (about(input) != silence::Do::CrossOut)
                return;
            QStringList silenced = m_settings.value(u"keys"_s).toStringList();
            silenced.removeAll(key);
            m_settings.setValue(u"keys"_s, silenced);
            m_settings.sync();
        });
    }
}
