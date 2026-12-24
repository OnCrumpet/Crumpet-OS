#include "typing.h"

using namespace Qt::StringLiterals;

// From input-method-unstable-v1 and text-input-unstable-v1, which it takes these from.
enum Hint { AutoCompletion = 1, AutoCorrection = 2, AutoCapital = 4, Lowercase = 8, Uppercase = 0x10, Titlecase = 0x20, Hidden = 0x40, Sensitive = 0x80, Multiline = 0x200 };

Wants Wants::from(uint hint, uint purpose)
{
    static constexpr Field fields[] = {Field::Text, Field::Text, Field::Digits, Field::Number, Field::Phone, Field::Url, Field::Email,
                                       Field::Name, Field::Password, Field::Date, Field::Date, Field::Date, Field::Terminal};
    Wants wants;
    if (purpose < std::size(fields))
        wants.field = fields[purpose];
    wants.secret = hint & (Hidden | Sensitive) || wants.field == Field::Password;
    if (wants.secret && wants.field == Field::Text)
        wants.field = Field::Password;
    wants.lines = hint & Multiline || wants.field == Field::Terminal;
    if (wants.secret || hint & Lowercase || (wants.field != Field::Text && wants.field != Field::Name))
        wants.capital = None;
    else if (hint & Uppercase)
        wants.capital = All;
    else if (hint & Titlecase || wants.field == Field::Name)
        wants.capital = Words;
    else if (hint & AutoCapital)
        wants.capital = Sentence;
    else if ((hint & AutoCompletion) && (hint & AutoCorrection))
        wants.capital = None; // so says Qt for a field that wants none; others say less than this
    return wants;
}

void Before::typed(const QString &text)
{
    for (const QChar c : text) {
        if (c == u'\n')
            m_is = Start;
        else if (c.isSpace())
            m_is = m_is == Mark ? Between : m_is == Word ? Gap : m_is == Gap ? Other : m_is;
        else if (c.isLetterOrNumber())
            m_is = Word;
        else if (u".!?…"_s.contains(c))
            m_is = Mark;
        else if (!(m_is == Mark && u"\"')]»”’"_s.contains(c))) // the sentence ended inside of these
            m_is = c == u'\'' || c == u'’' ? Word : Other;
    }
}

Before Before::of(const QString &text)
{
    // The end of a long text says as much as all of it.
    constexpr int enough = 40;
    Before before(text.size() > enough ? Other : Start);
    before.typed(text.right(enough));
    return before;
}

bool Before::capital(const Wants &wants) const
{
    switch (wants.capital) {
    case Wants::None: return false;
    case Wants::All: return true;
    case Wants::Words: return m_is != Word;
    default: return m_is == Start || m_is == Between;
    }
}
