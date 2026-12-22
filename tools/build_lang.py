#!/usr/bin/env python3
"""Build TH_lang.mor: the texts of every language except English.

The translations are still edited where they always were, in src/Localization*.cpp,
but they are not compiled into the exe any more. This script reads those sources and
writes one binary file per language (lang\\polish.dat, lang\\russian.dat, ...) into an
MPQ archive. At start the game reads only the file of the language set in config.ini
(src/LangPack.cpp). No archive, or no file for that language: the game is in English.

Usage (from the repo root):
    python tools/build_lang.py                              # -> TH_lang.mor
    python tools/build_lang.py -o "C:/Games/TH4/TH_lang.mor"
    python tools/build_lang.py --only polish,german -o TH_lang.mor
    python tools/build_lang.py --check                      # read and check, write nothing

Run it again after every change in src/Localization*.cpp. Needs only Python 3.

File layout (little endian), read by LangPack_Parse():
    char magic[4] = "THLG"; u32 format; u32 language; u32 sections; u32 textSize
    sections x { u32 kind; u32 id; u32 count; }
    the rows of all sections, one after another, each row two u32
        kind 0  text -> text      { offset of the English text, offset of the translation }
        kind 1  number -> text    { number, offset of the translation }
    char text[textSize]           zero-terminated strings, the last byte is 0
"""
import argparse
import os
import re
import struct
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pack_assets  # noqa: E402  (the MPQ writer)

FORMAT = 1  # keep equal to LANGPACK_FORMAT in src/LangPack.h
KIND_TEXT, KIND_NUMBER = 0, 1

# Order = enum LANGPACK_NUMBER_TABLE in src/LangPack.h; the first three are OVL_SPEECH.. in Localization.cpp
NUMBER_FUNCS = ['MonsterName', 'UniqueMonsterName', 'TraitName', 'TraitBenefit', 'TraitPenalty', 'GCInfoName', 'GCInfoDesc']
FIRST_NUMBER_FUNC = 3


class SourceError(Exception):
    pass


# ---- reading C++ ------------------------------------------------------------------------------

TOKEN = re.compile(rb'''
    (?P<skip> \s+ | //[^\n]* | /\*.*?\*/ )
  | (?P<str>  "(?:\\.|[^"\\\n])*" )
  | (?P<chr>  '(?:\\.|[^'\\\n])*' )
  | (?P<num>  0[xX][0-9a-fA-F]+ | \d+ )
  | (?P<id>   [A-Za-z_]\w* )
  | (?P<op>   :: | . )
''', re.X | re.S)

SIMPLE_ESCAPES = {ord('n'): 10, ord('t'): 9, ord('r'): 13, ord('a'): 7, ord('b'): 8, ord('f'): 12, ord('v'): 11,
                  ord('\\'): 92, ord('"'): 34, ord("'"): 39, ord('?'): 63}


def unescape(raw, where):
    out = bytearray()
    i = 0
    while i < len(raw):
        c = raw[i]
        if c != 92:
            out.append(c)
            i += 1
            continue
        c = raw[i + 1]
        if c == ord('x'):
            m = re.compile(rb'[0-9a-fA-F]+').match(raw, i + 2)
            if not m or int(m.group(), 16) > 255:
                raise SourceError('%s: bad \\x escape in "%s"' % (where(), raw.decode('latin-1')))
            out.append(int(m.group(), 16))
            i = m.end()
        elif 48 <= c <= 55:
            m = re.compile(rb'[0-7]{1,3}').match(raw, i + 1)
            out.append(int(m.group(), 8) & 255)
            i = m.end()
        elif c in SIMPLE_ESCAPES:
            out.append(SIMPLE_ESCAPES[c])
            i += 2
        else:
            raise SourceError('%s: unknown escape \\%c' % (where(), c))
    if 0 in out:
        raise SourceError('%s: zero byte inside a string' % where())
    return bytes(out)


class Source:
    """A tokenized .cpp file. Tokens are (kind, value, offset); neighbouring string literals are joined."""

    def __init__(self, path):
        self.name = os.path.basename(path)
        with open(path, 'rb') as f:
            self.data = f.read()
        # preprocessor lines carry no data; blank them so an '#ifdef' cannot end up between two tokens
        text = re.sub(rb'(?m)^[ \t]*#(?:[^\n\\]|\\\r?\n|\\)*', lambda m: b' ' * len(m.group()), self.data)
        self.tokens = []
        joinable = False
        for m in TOKEN.finditer(text):
            kind = m.lastgroup
            if kind == 'skip':
                continue
            if kind == 'str':
                value = unescape(m.group()[1:-1], lambda: self.where(m.start()))
                if joinable:
                    prev = self.tokens[-1]
                    self.tokens[-1] = ('str', prev[1] + value, prev[2])
                else:
                    self.tokens.append(('str', value, m.start()))
                joinable = True
                continue
            joinable = False
            self.tokens.append((kind, m.group().decode('latin-1'), m.start()))
        self.values = [t[1] if t[0] != 'str' else None for t in self.tokens]

    def where(self, offset):
        return '%s:%d' % (self.name, self.data.count(b'\n', 0, offset) + 1)

    def fail(self, i, message):
        raise SourceError('%s: %s' % (self.where(self.tokens[min(i, len(self.tokens) - 1)][2]), message))

    def find(self, *pattern):
        """Index just after the first place where the tokens read like pattern, or -1."""
        n = len(pattern)
        values = self.values
        for i in range(len(values) - n + 1):
            if values[i] == pattern[0] and tuple(values[i:i + n]) == pattern:
                return i + n
        return -1

    def body(self, i):
        """i is just after an opening brace: returns the index of the matching closing one."""
        depth = 1
        while depth:
            if i >= len(self.values):
                self.fail(i, 'unbalanced braces')
            if self.values[i] == '{':
                depth += 1
            elif self.values[i] == '}':
                depth -= 1
            i += 1
        return i - 1

    # -- the three shapes the translations come in --

    def table(self, name, numbered):
        """static const X name[] = { { key, "text" }, ... }; -> rows"""
        i = self.find(name, '[', ']', '=', '{')
        if i < 0:
            raise SourceError('%s: table %s not found' % (self.name, name))
        end = self.body(i)
        rows = []
        while i < end:
            if self.values[i] != '{':
                self.fail(i, 'expected { in table %s' % name)
            close = self.body(i + 1)
            row = self.tokens[i + 1:close]
            if row and row[-1][1] == ',':
                row = row[:-1]
            negative = numbered and len(row) == 4 and row[0][1] == '-'
            if negative:
                row = row[1:]
            if len(row) != 3 or row[1][1] != ',':
                self.fail(i, 'row of table %s is not { key, text }' % name)
            key, value = row[0], row[2]
            if value[0] == 'str' and not negative and key[0] == ('num' if numbered else 'str'):
                rows.append((int(key[1], 0) if numbered else key[1], value[1]))
            elif value[1] not in ('0', 'nullptr', 'NULL'):  # { 0, 0 } / { -1, 0 }: placeholder of an empty table
                self.fail(i, 'row of table %s is not { key, text }' % name)
            i = close + 1
            if self.values[i] == ',':
                i += 1
        return rows

    def switch(self, name, enums):
        """const char* name( T id ){ ... switch( id ){ case A: return "text"; ... } } -> {number: text}"""
        i = -1
        for pos in range(len(self.values) - 5):
            if self.values[pos] == name and self.values[pos + 1] == '(':
                close = self.values.index(')', pos)
                if self.values[close + 1] == '{':
                    i = close + 2
                    break
        if i < 0:
            raise SourceError('%s: function %s not found' % (self.name, name))
        end = self.body(i)
        while i < end and self.values[i] != 'switch':
            i += 1
        i = self.values.index('{', i) + 1
        end = self.body(i)
        out, labels = {}, []
        while i < end:
            word = self.values[i]
            if word == 'case':
                colon = self.values.index(':', i)
                label = ''.join(v or '' for v in self.values[i + 1:colon])
                if label not in enums and not label.isdigit():
                    self.fail(i, 'unknown id %s' % label)
                labels.append(enums[label] if label in enums else int(label))
                i = colon + 1
            elif word == 'default':
                labels.append(None)
                i += 2
            elif word == 'return':
                kind, value, _ = self.tokens[i + 1]
                if self.values[i + 2] != ';' or (kind != 'str' and value not in ('0', 'nullptr', 'NULL')):
                    self.fail(i, 'return of something else than a text in %s' % name)
                for label in labels:
                    if kind == 'str':
                        if label is None:
                            self.fail(i, 'default: with a text in %s' % name)
                        out[label] = value
                labels = []
                i += 3
            elif word in ('break', ';'):
                labels = []
                i += 1
            else:
                self.fail(i, 'unexpected %r in %s' % (word, name))
        return out

    def assignments(self, name, enums):
        """name[ ID ][ LANG_RU ] = "text"; -> {number: text}"""
        out = {}
        for i in range(len(self.values) - 8):
            if self.values[i] == name and self.values[i + 5:i + 9] == ['LANG_RU', ']', '=', None]:
                label = self.values[i + 2]
                if label not in enums:
                    self.fail(i, 'unknown id %s' % label)
                out[enums[label]] = self.tokens[i + 8][1]
        if not out:
            raise SourceError('%s: no %s[..][LANG_RU]' % (self.name, name))
        return out


def read_enum(source, *head):
    """Values of an enum, by name; TraitId::Value for an enum class.
    An enum without a name is asked for as '{' and its first value."""
    i = source.find('enum', *head)
    if i < 0:
        raise SourceError('%s: enum %s not found' % (source.name, ' '.join(head)))
    prefix = head[1] + '::' if head[0] == 'class' else ''
    i = i - 1 if head[0] == '{' else source.values.index('{', i) + 1
    end = source.body(i)
    out, value = {}, 0
    while i < end:
        name = source.values[i]
        i += 1
        if source.values[i] == '=':
            sign = -1 if source.values[i + 1] == '-' else 1
            i += 2 if sign < 0 else 1
            kind, text, _ = source.tokens[i]
            if kind == 'num':
                value = sign * int(text, 0)
            elif prefix + str(text) in out:
                value = out[prefix + text]
            else:
                source.fail(i, 'cannot read the value of %s' % name)
            i += 1
        out[prefix + name] = value
        value += 1
        if i < end:
            if source.values[i] != ',':
                source.fail(i, 'cannot read enum value %s' % name)
            i += 1
    return out


# ---- collecting a language ----------------------------------------------------------------------

def registered_tables(source, name, ids):
    """XX_GetStrTable(): case OVL_UI: *n = ...; return PL_Ui; -> {0: 'PL_Ui', ...}"""
    out = {}
    start = source.find(name, '(')
    if start < 0:
        raise SourceError('%s: function %s not found' % (source.name, name))
    i = source.values.index('{', start) + 1
    end = source.body(i)
    label = None
    while i < end:
        if source.values[i] == 'case':
            label = ids[source.values[i + 1]]
        elif source.values[i] == 'return' and label is not None:
            if source.tokens[i + 1][0] == 'id' and source.values[i + 1] not in ('nullptr', 'NULL'):
                out[label] = source.values[i + 1]
            label = None
        i += 1
    if not out:
        raise SourceError('%s: %s registers nothing' % (source.name, name))
    return out


def russian_tables(main):
    text, number = {}, {}
    for i, value in enumerate(main.values):
        if value == 'REG_STR' and main.values[i + 2] == 'LANG_RU':
            text[main.values[i + 4]] = main.values[i + 6]
        elif value == 'registerIdxTable' and main.values[i + 2] == 'LANG_RU':
            number[main.values[i + 4]] = main.values[i + 11]
    return text, number


def read_language(src, main, code, text_ids, number_ids, enums):
    if code == 'RU':  # the oldest translation lives in Localization.cpp itself
        text_names, number_names = russian_tables(main)
        text = {text_ids[k]: main.table(v, False) for k, v in text_names.items()}
        number = {number_ids[k]: main.table(v, True) for k, v in number_names.items()}
        functions = {
            'MonsterName': main.assignments('MonsterNameLoc', enums),
            'UniqueMonsterName': main.assignments('UniqueMonsterNameLoc', enums),
        }
        for name in NUMBER_FUNCS[2:]:
            functions[name] = main.switch('Localized' + name, enums)
    else:
        source = Source(os.path.join(src, 'Localization%s.cpp' % code))
        text = {k: source.table(v, False) for k, v in
                registered_tables(source, code + '_GetStrTable', text_ids).items()}
        number = {k: source.table(v, True) for k, v in
                  registered_tables(source, code + '_GetIdxTable', number_ids).items()}
        functions = {name: source.switch('%s_%s' % (code, name), enums) for name in NUMBER_FUNCS}
    for i, name in enumerate(NUMBER_FUNCS):
        number[FIRST_NUMBER_FUNC + i] = sorted(functions[name].items())
    return text, number


# ---- checks -------------------------------------------------------------------------------------

# A space flag ("50% damage") is prose in this game, never a format.
CONVERSION = re.compile(rb'%(?:%|[-+#0]*(?:\d+|\*)?(?:\.(?:\d+|\*)?)?(hh|h|ll|l|I64|I32|z|j|t)?([diouxXeEfFgGaAcCsSpn]))')


def arguments(text):
    """The printf arguments a text takes: the same rule as Arguments() in src/LangPack.cpp."""
    out = []
    for m in CONVERSION.finditer(text):
        if m.group(2):
            out += ['int'] * m.group().count(b'*')
            c = m.group(2).decode()
            kind = 'text' if c in 'sS' else 'real' if c in 'eEfFgGaA' else 'write' if c == 'n' else 'int'
            out.append(kind + ('64' if m.group(1) in (b'll', b'I64') else ''))
    return out


def check_formats(name, text):
    bad = 0
    for rows in text.values():
        for en, tr in rows:
            want, have = arguments(en), arguments(tr)
            if have != want[:len(have)]:
                bad += 1
                print('  %s: the game will skip this row, its %%-codes differ from English: "%s" -> "%s"'
                      % (name, en.decode('latin-1'), tr.decode('latin-1')))
    return bad


# ---- writing ------------------------------------------------------------------------------------

def encode(language, text, number):
    pool, offsets = bytearray(), {}

    def put(value):
        if value not in offsets:
            offsets[value] = len(pool)
            pool.extend(value + b'\0')
        return offsets[value]

    sections, rows = [], []
    for table in sorted(text):
        sections.append((KIND_TEXT, table, len(text[table])))
        rows += [(put(en), put(tr)) for en, tr in text[table]]
    for table in sorted(number):
        sections.append((KIND_NUMBER, table, len(number[table])))
        rows += [(key, put(tr)) for key, tr in number[table]]
    out = struct.pack('<4s4I', b'THLG', FORMAT, language, len(sections), len(pool))
    out += b''.join(struct.pack('<3I', *s) for s in sections)
    out += b''.join(struct.pack('<2I', *r) for r in rows)
    return out + bytes(pool)


def main():
    repo = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    parser = argparse.ArgumentParser(description='Build TH_lang.mor from src/Localization*.cpp.')
    parser.add_argument('-o', '--output', default='TH_lang.mor', help='archive to write (default: ./TH_lang.mor)')
    parser.add_argument('--src', default=os.path.join(repo, 'src'), help='folder with the sources (default: src)')
    parser.add_argument('--only', help='comma separated languages, e.g. polish,german (default: all)')
    parser.add_argument('--check', action='store_true', help='read and check the sources, write nothing')
    args = parser.parse_args()

    main_source = Source(os.path.join(args.src, 'Localization.cpp'))
    enums_source = Source(os.path.join(args.src, 'enums.h'))
    vars_source = Source(os.path.join(args.src, 'vars.h'))
    enums = {}
    enums.update(read_enum(enums_source, 'BASE_MONSTER'))
    enums.update(read_enum(enums_source, 'UNIQUE_MONSTER'))
    enums.update(read_enum(enums_source, 'class', 'TraitId'))
    languages = read_enum(vars_source, '{', 'LANG_EN')
    text_ids = read_enum(main_source, '{', 'OVL_UI')
    number_ids = read_enum(main_source, '{', 'OVL_SPEECH')

    i = main_source.values.index('LanguageNames')
    i = main_source.values.index('{', i) + 1
    names = [t[1].decode() for t in main_source.tokens[i:main_source.body(i)] if t[0] == 'str']

    codes = sorted((v, k[5:]) for k, v in languages.items() if k not in ('LANG_EN', 'LANG_COUNT'))
    if len(names) != languages['LANG_COUNT'] or [v for v, _ in codes] != list(range(1, len(names))):
        sys.exit('LanguageNames[] and the LANG_ enum do not match')
    wanted = set(args.only.split(',')) if args.only else set(names[1:])
    if wanted - set(names[1:]):
        sys.exit('unknown language: %s' % ', '.join(sorted(wanted - set(names[1:]))))

    files, bad = [], 0
    for number, code in codes:
        name = names[number]
        if name not in wanted:
            continue
        text, by_number = read_language(args.src, main_source, code, text_ids, number_ids, enums)
        bad += check_formats(name, text)
        data = encode(number, text, by_number)
        count = sum(map(len, text.values())) + sum(map(len, by_number.values()))
        print('%-11s %6d texts  %4d KB' % (name, count, len(data) // 1024))
        files.append(('lang\\%s.dat' % name, data))
    if bad:
        print('%d rows with wrong %%-codes (shown in English in the game)' % bad)
    if args.check:
        return

    size = pack_assets.write_archive(args.output, files)
    with open(args.output, 'rb') as f:
        archive = f.read()
    for name, data in files:
        if pack_assets.read_file(archive, name) != data:
            sys.exit('check failed for %s -- archive is broken' % name)
    print('%s: %d languages, %.1f MB, checked OK' % (args.output, len(files), size / 1048576.0))


if __name__ == '__main__':
    try:
        main()
    except SourceError as error:
        sys.exit('error: %s' % error)
