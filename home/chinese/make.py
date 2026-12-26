# make.py JIEBA_DICT: writes hans.txt and hant.txt, the words that the keyboard on the screen offers for Chinese typed by its sound.
# Needs pypinyin 0.56 and opencc-python-reimplemented 0.1.7. The device needs neither.
import collections, re, sys
from pathlib import Path
from opencc import OpenCC
from pypinyin import Style, lazy_pinyin

# The family names that choose.cpp begins with. Of a foreign name written by its sound the second sign is no given name.
FAMILIES = re.search('inNames = QStringLiteral\\(\\s*"([^"]+)"', (Path(__file__).parent.parent / "setup/src/choose.cpp").read_text("utf8"))[1]
# Not offered unasked, also to children. Their signs are there.
RUDE = "奸 淫 嫖 妓 鸡巴 他妈 妈的 婊 肏 屄 屌 阴茎 阴道 卖淫 傻逼 王八蛋 狗日 操你".split(" ")
LEAST = 10          # how often a word was counted; below that are misspellings and names nobody knows
HAN = re.compile("^[\u4e00-\u9fff]+$")

def sounds(word):
    return [one.replace("ü", "v") for one in lazy_pinyin(word, style=Style.NORMAL, v_to_u=False)]

words, signs, given = [], collections.Counter(), collections.defaultdict(collections.Counter)
for line in Path(sys.argv[1]).read_text("utf8").splitlines():
    word, count, kind = line.split(" ")
    if not HAN.match(word):
        continue
    if len(word) == 1:
        signs[word] += int(count)
    elif 2 <= len(word) <= 6 and int(count) >= LEAST and not any(one in word for one in RUDE):
        words.append((word, int(count)))
    # The second and third sign of a person's name are the given name. How many people have it counts, not how known they are.
    if kind == "nr" and len(word) == 3 and word[0] in FAMILIES:
        for sign in word[1:]:
            given[sounds(sign)[0]][sign] += 1
words.sort(key=lambda one: (-one[1], one[0]))

for name, way in (("hans", None), ("hant", OpenCC("s2tw"))):
    lines, used = collections.defaultdict(list), {}
    def add(key, sign, most):
        sign = way.convert(sign) if way else sign
        if sign not in lines[key] and len(lines[key]) < most:
            lines[key].append(sign)
    for word, count in words:
        read = sounds(word)
        if not all(re.fullmatch("[a-z]+", one) for one in read):
            continue
        add("".join(read), word, 12)
        # How much the first is used, from 1 to 9: longer words are offered before all of it is typed, those used most first.
        used.setdefault("".join(read), min(9, len(bin(count)) // 2 - 1))
        # Only the first letters: "zg" for "zhongguo".
        add("1" + "".join(one[0] for one in read), word, 18)
    for sound, some in given.items():
        for sign, _ in some.most_common(8):
            add("2" + sound, sign, 4)
    for sign, count in signs.most_common(4000):
        add("3", sign, 4000)
    Path(__file__).with_name(name + ".txt").write_text("".join(f"{key} {used.get(key, 0)} {' '.join(some)}\n" for key, some in sorted(lines.items())), "utf8")
