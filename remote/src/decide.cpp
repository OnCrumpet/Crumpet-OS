#include "decide.h"
#include <QCoreApplication>
#include <QFileInfo>
#include <QHash>
#include <QRandomGenerator>
#include <QStringList>
#include <QUrl>
#include <algorithm>
#include <linux/input-event-codes.h>

using namespace Qt::StringLiterals;

namespace decide {

// Without I, L, O and U. 32 of them, so that each is worth five bits: a code has forty.
static const QString letters = u"0123456789ABCDEFGHJKMNPQRSTVWXYZ"_s;
static constexpr int codeLength = 8;

QString newCode()
{
    QString code;
    for (int i = 0; i < codeLength; ++i)
        code += letters[QRandomGenerator::system()->bounded(int(letters.size()))];
    return code;
}

QString readCode(const QString &typed)
{
    QString code;
    for (QChar c : typed.toUpper()) {
        if (c == u'-' || c.isSpace())
            continue;
        c = c == u'O' ? QChar(u'0') : c == u'I' || c == u'L' ? QChar(u'1') : c;
        if (!letters.contains(c))
            return {};
        code += c;
    }
    return code.size() == codeLength ? code : QString();
}

QString showCode(const QString &code)
{
    return code.isEmpty() ? code : code.first(codeLength / 2) + u'-' + code.sliced(codeLength / 2);
}

bool isNear(const QHostAddress &who, const QList<Net> &nets)
{
    bool four = false;
    const QHostAddress plain(who.toIPv4Address(&four));
    if (!four)
        return false;
    return std::any_of(nets.begin(), nets.end(), [&](const Net &net) { return net.prefix > 0 && plain.isInSubnet(net.address, net.prefix); });
}

bool isOwn(const QHostAddress &who, const QList<QHostAddress> &ours)
{
    return who.isLoopback() || std::any_of(ours.begin(), ours.end(), [&](const QHostAddress &one) { return one.isEqual(who, QHostAddress::TolerantConversion); });
}

QHostAddress best(const QList<Net> &nets)
{
    const auto home = std::find_if(nets.begin(), nets.end(), [](const Net &net) { return net.address.isPrivateUse(); });
    return home != nets.end() ? home->address : nets.isEmpty() ? QHostAddress() : nets.first().address;
}

bool isOurs(const QByteArray &host, const QList<Net> &nets, quint16 port)
{
    return std::any_of(nets.begin(), nets.end(), [&](const Net &net) { return host == net.address.toString().toLatin1() + ':' + QByteArray::number(port); });
}

int keyFor(const QString &name)
{
    // Back is Escape, as it is for the TV's own remote and for a controller.
    static const QHash<QString, int> keys = {
        {u"up"_s, KEY_UP}, {u"down"_s, KEY_DOWN}, {u"left"_s, KEY_LEFT}, {u"right"_s, KEY_RIGHT}, {u"ok"_s, KEY_ENTER},
        {u"back"_s, KEY_ESC}, {u"home"_s, KEY_HOMEPAGE}, {u"menu"_s, KEY_COMPOSE}, {u"delete"_s, KEY_BACKSPACE},
        {u"play"_s, KEY_PLAYPAUSE}, {u"next"_s, KEY_NEXTSONG}, {u"previous"_s, KEY_PREVIOUSSONG},
        {u"louder"_s, KEY_VOLUMEUP}, {u"quieter"_s, KEY_VOLUMEDOWN}, {u"mute"_s, KEY_MUTE}};
    return keys.value(name);
}

std::optional<Ask> readAsk(const QByteArray &start, bool *bad)
{
    *bad = false;
    const qsizetype end = start.indexOf("\r\n\r\n");
    if (end < 0) {
        *bad = start.size() > 8192;
        return {};
    }
    const QList<QByteArray> lines = start.first(end).split('\n');
    const QList<QByteArray> first = lines.first().trimmed().split(' ');
    *bad = true;
    if (first.size() != 3 || !first[2].startsWith("HTTP/1.") || !first[1].startsWith('/'))
        return {};
    Ask ask{first[0], first[1].split('?').first(), {}, {}, false};
    int hosts = 0;
    for (const QByteArray &line : lines.sliced(1)) {
        const qsizetype colon = line.indexOf(':');
        if (colon < 1)
            return {};
        const QByteArray name = line.first(colon).toLower(), value = line.sliced(colon + 1).trimmed();
        if (name == "host") {
            ask.host = value;
            ++hosts;
        } else if (name == "origin") {
            ask.origin = value;
        } else if (name == "upgrade") {
            ask.socket = value.toLower() == "websocket";
        }
    }
    if (hosts != 1)
        return {};
    *bad = false;
    return ask;
}

QString safeName(const QString &name)
{
    QString safe;
    for (const char32_t c : name.sliced(std::max(name.lastIndexOf(u'/'), name.lastIndexOf(u'\\')) + 1).toUcs4()) {
        // Also what turns the direction of writing around, with which "gpj.exe" can look like "exe.jpg".
        const auto kind = QChar::category(c);
        if (kind != QChar::Other_Control && kind != QChar::Other_Format && kind != QChar::Other_Surrogate && kind != QChar::Separator_Line && kind != QChar::Separator_Paragraph)
            safe += QString::fromUcs4(&c, 1);
    }
    safe = safe.trimmed();
    while (safe.startsWith(u'.'))
        safe = safe.sliced(1).trimmed();
    // A file system takes 255 bytes. Some are left for a number, and for the name while it arrives.
    QString ending = QFileInfo(safe).suffix();
    ending = ending.isEmpty() || ending.toUtf8().size() > 16 ? QString() : u'.' + ending;
    QString stem = safe.chopped(ending.size());
    while ((stem + ending).toUtf8().size() > 200)
        stem.chop(stem.size() > 1 && stem.back().isLowSurrogate() ? 2 : 1);
    return stem.isEmpty() ? u"file"_s + ending : stem + ending;
}

QString another(const QString &name, int again)
{
    if (again < 2)
        return name;
    const QString ending = QFileInfo(name).suffix();
    const QString stem = ending.isEmpty() ? name : name.chopped(ending.size() + 1);
    return u"%1 (%2)%3"_s.arg(stem).arg(again).arg(ending.isEmpty() ? QString() : u'.' + ending);
}

Shelf shelfFor(const QString &name)
{
    static const QStringList pictures = {u"jpg"_s, u"jpeg"_s, u"png"_s, u"gif"_s, u"webp"_s, u"heic"_s, u"heif"_s, u"avif"_s, u"dng"_s};
    static const QStringList videos = {u"mp4"_s, u"mov"_s, u"m4v"_s, u"webm"_s, u"mkv"_s, u"3gp"_s};
    const QString ending = QFileInfo(name).suffix().toLower();
    return pictures.contains(ending) ? Shelf::Pictures : videos.contains(ending) ? Shelf::Videos : Shelf::Downloads;
}

QString webLink(const QString &sent)
{
    if (sent.size() > 8000)
        return {};
    const QUrl link(sent.trimmed(), QUrl::StrictMode);
    const bool web = link.scheme() == "http"_L1 || link.scheme() == "https"_L1;
    if (!link.isValid() || !web || link.host().isEmpty() || !link.userInfo().isEmpty())
        return {};
    return QString::fromLatin1(link.toEncoded());
}

static QString tr(const char *text) { return QCoreApplication::translate("", text); }

QString phoneKind(const QString &agent)
{
    for (const auto &[word, kind] : {std::pair{u"iPhone"_s, u"iPhone"_s}, {u"iPad"_s, u"iPad"_s}, {u"Android"_s, tr("Android phone")},
                                     {u"Macintosh"_s, u"Mac"_s}, {u"Windows"_s, tr("Windows computer")}, {u"Linux"_s, tr("Linux computer")}})
        if (agent.contains(word))
            return kind;
    return tr("Phone");
}

}
