// What the text before the cursor means for the next key: whether it gets a capital, and whether
// two spaces make a full stop. Nothing of the text itself is kept, only what kind of place it is.
#pragma once
#include "layout.h"

/// What the application says about its field, in the numbers of the input method protocol.
struct Wants {
    Field field = Field::Text;
    enum Case { Asks, None, Sentence, Words, All } capital = Asks; ///< Asks: it did not say
    bool secret = false;    ///< nothing shows what is typed
    bool lines = false;     ///< Enter begins a new line
    bool operator==(const Wants &) const = default;
    static Wants from(uint hint, uint purpose);
};

class Before
{
public:
    enum Is {
        Start,   ///< nothing, or a new line
        Word,    ///< a letter or number
        Gap,     ///< one space after a word
        Mark,    ///< a full stop or the like
        Between, ///< a space after that, so a sentence begins
        Other
    };
    Before() = default;
    explicit Before(Is is) : m_is(is) {}
    /// Reads what is before the cursor.
    static Before of(const QString &text);
    void typed(const QString &text);
    Is is() const { return m_is; }
    /// Whether what comes next begins with a capital.
    bool capital(const Wants &wants) const;
    bool operator==(const Before &) const = default;

private:
    Is m_is = Start;
};
