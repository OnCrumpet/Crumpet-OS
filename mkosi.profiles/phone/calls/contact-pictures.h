// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only
// To offer to KDE: a repair for Plasma Dialer, Spacebar and Phonebook.
//
// The round picture of a contact is loaded on a thread of its own (Kirigami's Avatar asks for that),
// and to find it KPeople looks in its database, which the window's own thread is using too. A
// connection to SQLite is for one thread, so now and then the app crashed: Plasma Dialer did in the
// middle of a call. With this the picture is found on the window's thread, and what is left for the
// other one is only to unpack it.
#pragma once

#include <QBuffer>
#include <QImage>
#include <QQmlAbstractUrlInterceptor>
#include <QQmlEngine>
#include <QQuickImageProvider>

class ContactPictures : public QQmlAbstractUrlInterceptor
{
public:
    explicit ContactPictures(QQmlEngine *engine)
        : m_engine(engine)
    {
        m_engine->addUrlInterceptor(this);
    }
    ~ContactPictures() override
    {
        m_engine->removeUrlInterceptor(this);
    }

    QUrl intercept(const QUrl &url, DataType) override
    {
        // The first is KPeople's own, the second Spacebar's.
        if (url.scheme() != QLatin1String("image") || (url.host() != QLatin1String("kpeople-avatar") && url.host() != QLatin1String("avatar"))) {
            return url;
        }
        auto provider = dynamic_cast<QQuickImageProvider *>(m_engine->imageProvider(url.host()));
        if (!provider) {
            return url;
        }
        const QString id = url.toString(QUrl::RemoveScheme | QUrl::RemoveAuthority).mid(1);
        const QSize most(512, 512);
        QSize size;
        const QImage picture = provider->imageType() == QQmlImageProviderBase::Pixmap ? provider->requestPixmap(id, &size, most).toImage()
                                                                                      : provider->requestImage(id, &size, most);
        if (picture.isNull()) {
            return {}; // Without a picture the app shows their initials.
        }
        QByteArray data;
        QBuffer buffer(&data);
        buffer.open(QIODevice::WriteOnly);
        picture.save(&buffer, "PNG");
        return QUrl(QLatin1String("data:image/png;base64,") + QLatin1String(data.toBase64()));
    }

private:
    QQmlEngine *const m_engine;
};
