#include "xml.h"
#include <QXmlStreamReader>

using namespace Qt::StringLiterals;

namespace xml {

Call readCall(const QByteArray &envelope)
{
    QXmlStreamReader in(envelope);
    Call call;
    if (!in.readNextStartElement() || in.name() != "Envelope"_L1)
        return {};
    while (in.readNextStartElement()) {
        if (in.name() != "Body"_L1) {
            in.skipCurrentElement();
            continue;
        }
        if (!in.readNextStartElement())
            return {};
        call.name = in.name().toString();
        call.service = in.namespaceUri().toString();
        while (in.readNextStartElement()) {
            const QString name = in.name().toString();
            call.with.insert(name, in.readElementText(QXmlStreamReader::SkipChildElements));
        }
        return in.hasError() ? Call() : call;
    }
    return {};
}

About readAbout(const QString &didl)
{
    QXmlStreamReader in(didl);
    About about;
    while (!in.atEnd()) {
        if (in.readNext() != QXmlStreamReader::StartElement)
            continue;
        if (in.name() == "title"_L1 && about.title.isEmpty())
            about.title = in.readElementText(QXmlStreamReader::SkipChildElements);
        else if (in.name() == "class"_L1 && about.kind.isEmpty())
            about.kind = in.readElementText(QXmlStreamReader::SkipChildElements);
        else if (in.name() == "res"_L1 && about.mime.isEmpty())
            // "http-get:*:video/mp4:DLNA.ORG_PN=…"
            about.mime = in.attributes().value("protocolInfo"_L1).toString().section(u':', 2, 2).toLower();
    }
    return about;
}

}
