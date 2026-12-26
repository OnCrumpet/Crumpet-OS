#include "hush.h"
#include <PulseAudioQt/Client>
#include <PulseAudioQt/Context>
#include <PulseAudioQt/SinkInput>
#include <QTimer>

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

void Hush::look(SinkInput *input)
{
    QVariantMap says = input->properties();
    if (const Client *client = input->client())
        says.insert(client->properties());
    // The sound server finds this out by itself, for an app in a Flatpak.
    QString app = says.value(u"pipewire.access.portal.app_id"_s).toString();
    if (app.isEmpty())
        app = says.value(u"application.id"_s).toString();
    const bool theirs = !m_whose.nobody() && m_whose.has(app, Whose::unitOf(says.value(u"application.process.id"_s).toUInt()));
    // As the sound server knows it again. The number is another one next time.
    const QString known = says.value(u"application.name"_s).toString() + u'|' + says.value(u"application.process.binary"_s).toString();
    QStringList silenced = m_settings.value(u"apps"_s).toStringList();
    if (theirs && !input->isMuted()) {
        // Written down first, or a power cut in between would leave it silent.
        if (!silenced.contains(known)) {
            m_settings.setValue(u"apps"_s, silenced << known);
            m_settings.sync();
        }
        input->setMuted(true);
    } else if (!theirs && silenced.contains(known)) {
        if (input->isMuted()) {
            input->setMuted(false);
            return;
        }
        // Not crossed out at once: the sound server gives a new sound its old silence back a moment after it began.
        QTimer::singleShot(5000, input, [this, input, known] {
            QStringList silenced = m_settings.value(u"apps"_s).toStringList();
            if (!input->isMuted() && silenced.removeAll(known)) {
                m_settings.setValue(u"apps"_s, silenced);
                m_settings.sync();
            }
        });
    }
}
