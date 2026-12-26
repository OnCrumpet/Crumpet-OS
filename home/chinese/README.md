# Chinese words for the keyboard on the screen

`hans.txt` (simplified) and `hant.txt` (traditional, as in Taiwan) are read by `signsFor` in
`setup/src/choose.cpp`. A line is a sound without tones, how much its first word is used (1 to 9), and
the words that are read so, those used most first. Lines that begin with a digit are something else:

| Begins with | What |
|---|---|
| `1` | the first letters of the sounds: `1zg` has 中国 |
| `2` | signs that given names have, so that a name can be put together that no list has |
| `3` | the single signs, those used most first |

Rude words are left out, as nobody asked for them. They were made on 26 December 2026 with `make.py`, which says what it needs. The device needs none of it.

Where they come from:

- The words and how often each was counted: `dict.txt` of jieba 0.42.1 by Sun Junyi, under the MIT licence
- How they are read: pypinyin 0.56.0 by mozillazg, under the MIT licence
- The traditional signs: OpenCC's lists, in opencc-python-reimplemented 0.1.7, under the Apache licence 2.0
  (`apache-2.0.txt`). Changed: only the words of jieba were converted with them

jieba is Copyright (c) 2013 Sun Junyi. pypinyin is:

> The MIT License (MIT)
>
> Copyright (c) 2016 mozillazg, 闲耘 <hotoo.cn@gmail.com>
>
> Permission is hereby granted, free of charge, to any person obtaining a copy of
> this software and associated documentation files (the "Software"), to deal in
> the Software without restriction, including without limitation the rights to
> use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of
> the Software, and to permit persons to whom the Software is furnished to do so,
> subject to the following conditions:
>
> The above copyright notice and this permission notice shall be included in all
> copies or substantial portions of the Software.
>
> THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
> IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS
> FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR
> COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER
> IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN
> CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

The same words are the licence of jieba.
