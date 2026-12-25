// The page "Sharper video" in the TV's settings. KWin does the work: this writes down what the
// person wants and tells it. On the desk the switch is in System Settings, under Desktop Effects.
// SPDX-License-Identifier: GPL-3.0-only
#include <KConfigGroup>
#include <KPluginFactory>
#include <KQuickConfigModule>
#include <KSharedConfig>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QTimer>

static const QString effect = QStringLiteral("crumpet_upscaler");

class UpscalerSettings : public KQuickConfigModule
{
    Q_OBJECT
    Q_PROPERTY(bool on READ on WRITE setOn NOTIFY changed)
    Q_PROPERTY(bool sideBySide READ sideBySide WRITE setSideBySide NOTIFY changed)
    // What was chosen last could not be written down.
    Q_PROPERTY(bool full MEMBER m_full NOTIFY changed)
    Q_PROPERTY(QVariantMap state READ state NOTIFY stateChanged)

public:
    UpscalerSettings(QObject *parent, const KPluginMetaData &data)
        : KQuickConfigModule(parent, data)
    {
        setButtons(NoAdditionalButton);
        QFile words(QStringLiteral(WORDS "/") + QLocale().name().section(QLatin1Char('_'), 0, 0) + QStringLiteral(".json"));
        if (words.open(QIODevice::ReadOnly)) {
            m_words = QJsonDocument::fromJson(words.readAll()).object();
        }
        auto timer = new QTimer(this);
        connect(timer, &QTimer::timeout, this, &UpscalerSettings::ask);
        timer->start(2000);
        ask();
    }
    bool on() const { return !m_offForNow && m_config->group(QStringLiteral("Plugins")).readEntry(effect + QStringLiteral("Enabled"), false); }
    void setOn(bool on)
    {
        const bool kept = write(QStringLiteral("Plugins"), effect + QStringLiteral("Enabled"), on);
        if (!kept && on) {
            return;
        }
        // Switching off works at least until the next start, also when that cannot be written down.
        m_offForNow = !kept;
        Q_EMIT changed();
        call(on ? QStringLiteral("loadEffect") : QStringLiteral("unloadEffect"));
        QTimer::singleShot(300, this, &UpscalerSettings::ask);
    }
    bool sideBySide() const { return m_config->group(QStringLiteral("Effect-crumpet_upscaler")).readEntry("SideBySide", false); }
    void setSideBySide(bool on)
    {
        if (write(QStringLiteral("Effect-crumpet_upscaler"), QStringLiteral("SideBySide"), on)) {
            call(QStringLiteral("reconfigureEffect"));
        }
    }
    QVariantMap state() const { return m_state; }
    // The text in the person's language, from words/.
    Q_INVOKABLE QString l(const QString &text) const { return m_words.value(text).toString(text); }

Q_SIGNALS:
    void changed();
    void stateChanged();

private:
    bool write(const QString &group, const QString &key, bool value)
    {
        m_config->group(group).writeEntry(key, value);
        m_config->syncNow();
        m_config->reparseConfiguration(); // What is in the file now counts, as after a restart.
        m_full = m_config->group(group).readEntry(key, false) != value;
        Q_EMIT changed();
        return !m_full;
    }
    void call(const QString &what)
    {
        auto message = QDBusMessage::createMethodCall(QStringLiteral("org.kde.KWin"), QStringLiteral("/Effects"), QStringLiteral("org.kde.kwin.Effects"), what);
        message << effect;
        QDBusConnection::sessionBus().asyncCall(message);
    }
    void ask()
    {
        const auto message = QDBusMessage::createMethodCall(QStringLiteral("org.kde.KWin"), QStringLiteral("/Upscaler"), QStringLiteral("io.github.oncrumpet.Upscaler"), QStringLiteral("state"));
        auto watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(message), this);
        connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher] {
            const QDBusPendingReply<QString> reply = *watcher;
            watcher->deleteLater();
            if (reply.isError()) {
                askWhy();
                return;
            }
            m_state = QJsonDocument::fromJson(reply.value().toUtf8()).object().toVariantMap();
            Q_EMIT stateChanged();
        });
    }
    // It does not run. Only KWin knows whether this chip could.
    void askWhy()
    {
        auto message = QDBusMessage::createMethodCall(QStringLiteral("org.kde.KWin"), QStringLiteral("/Effects"), QStringLiteral("org.kde.kwin.Effects"), QStringLiteral("isEffectSupported"));
        message << effect;
        auto watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(message), this);
        connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher] {
            const QDBusPendingReply<bool> reply = *watcher;
            m_state = {{QStringLiteral("broken"), !reply.isError() && !reply.value()}};
            watcher->deleteLater();
            Q_EMIT stateChanged();
        });
    }

    KSharedConfigPtr m_config = KSharedConfig::openConfig(QStringLiteral("kwinrc"));
    QVariantMap m_state;
    bool m_full = false, m_offForNow = false;
    QJsonObject m_words;
};

K_PLUGIN_CLASS_WITH_JSON(UpscalerSettings, "kcm_mediacenter_crumpet_upscaler.json")

#include "settings.moc"
