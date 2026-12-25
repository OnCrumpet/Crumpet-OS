// The few things UPnP needs of XML.
#pragma once
#include <QHash>
#include <QString>

namespace xml {
/// What an action was asked with. Nothing in `name` when it cannot be read.
struct Call { QString service, name; QHash<QString, QString> with; };
Call readCall(const QByteArray &envelope);
/// The title and kind of what is sent, from its description (DIDL-Lite).
struct About { QString title, mime, kind; };
About readAbout(const QString &didl);
}
