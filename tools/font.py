# SPDX-License-Identifier: GPL-3.0-only
"""Turns the watch's own 5x7 letters (src/ui/gfx.cpp) into site/fonts/spacecrud.woff2.
Needs: pip install fonttools brotli"""
import re, pathlib
from fontTools.fontBuilder import FontBuilder
from fontTools.pens.ttGlyphPen import TTGlyphPen
root = pathlib.Path(__file__).resolve().parent.parent
src = (root / 'src/ui/gfx.cpp').read_text()
def block(name):
    body = re.search(name + r'\[\d+\]\[5\] = \{(.*?)\};', src, re.S).group(1)
    return [[int(v, 16) for v in re.findall(r'0x[0-9A-Fa-f]+', g)] for g in re.findall(r'\{([^{}]*)\}', body)]
def one(name): return [int(v, 16) for v in re.findall(r'0x[0-9A-Fa-f]+', re.search(name + r'\[5\] = \{(.*?)\}', src).group(1))]
g = {chr(65 + i): c for i, c in enumerate(block('kAz'))} | {chr(48 + i): c for i, c in enumerate(block('k09'))}
g |= {'.': one('kDot'), '%': one('kPct'), '+': one('kPlus'), '-': one('kDash'), '!': one('kBang')}
def art(*rows): return [sum((rows[r][c] == '#') << r for r in range(len(rows))) for c in range(5)]   # web-only; rows 8 and 9 hang below the line
g |= {',': art('.....','.....','.....','.....','.##..','.##..','.#...'), ':': art('.....','.##..','.##..','.....','.##..','.##..','.....'),
      "'": art('..#..','..#..','..#..','.....','.....','.....','.....'), '?': art('.###.','#...#','....#','..##.','..#..','.....','..#..'),
      '/': art('....#','....#','...#.','..#..','.#...','#....','#....'), '(': art('...#.','..#..','.#...','.#...','.#...','..#..','...#.'),
      ')': art('.#...','..#..','...#.','...#.','...#.','..#..','.#...'), '&': art('.##..','#..#.','#.#..','.#...','#.#.#','#..#.','.##.#'),
      '→': art('.....','..#..','...#.','#####','...#.','..#..','.....'), '=': art('.....','.....','#####','.....','#####','.....','.....'),
      '"': art('.#.#.','.#.#.','.#.#.','.....','.....','.....','.....'), '#': art('.#.#.','.#.#.','#####','.#.#.','#####','.#.#.','.#.#.')}
g |= {'–': g['-'], '—': g['-'], '’': g["'"], '·': art('.....','.....','.....','..#..','.....','.....','.....'), ' ': [0] * 5}

# The website talks in lowercase, which the watch doesn't have. Same grid.
low = {
 'a': '...../...../.###./....#/.####/#...#/.####', 'b': '#..../#..../####./#...#/#...#/#...#/####.', 'c': '...../...../.####/#..../#..../#..../.####',
 'd': '....#/....#/.####/#...#/#...#/#...#/.####', 'e': '...../...../.###./#...#/#####/#..../.####', 'f': '..##./.#.../####./.#.../.#.../.#.../.#...',
 'g': '...../...../.####/#...#/#...#/#...#/.####/....#/.###.', 'h': '#..../#..../####./#...#/#...#/#...#/#...#', 'i': '..#../...../.##../..#../..#../..#../.###.',
 'j': '...#./...../..##./...#./...#./...#./...#./...#./.##..', 'k': '#..../#..../#...#/#..#./###../#..#./#...#', 'l': '.##../..#../..#../..#../..#../..#../.###.',
 'm': '...../...../####./#.#.#/#.#.#/#.#.#/#.#.#', 'n': '...../...../####./#...#/#...#/#...#/#...#', 'o': '...../...../.###./#...#/#...#/#...#/.###.',
 'p': '...../...../####./#...#/#...#/#...#/####./#..../#....', 'q': '...../...../.####/#...#/#...#/#...#/.####/....#/....#', 'r': '...../...../#.##./##..#/#..../#..../#....',
 's': '...../...../.####/#..../.###./....#/####.', 't': '.#.../.#.../####./.#.../.#.../.#.../..##.', 'u': '...../...../#...#/#...#/#...#/#...#/.####',
 'v': '...../...../#...#/#...#/#...#/.#.#./..#..', 'w': '...../...../#.#.#/#.#.#/#.#.#/#.#.#/.#.#.', 'x': '...../...../#...#/.#.#./..#../.#.#./#...#',
 'y': '...../...../#...#/#...#/#...#/#...#/.####/....#/.###.', 'z': '...../...../#####/...#./..#../.#.../#####' }
g |= {k: art(*v.split('/')) for k, v in low.items()}
U = 100
def draw(cols):
    pen = TTGlyphPen(None)
    for x, col in enumerate(cols):
        for r in range(9):
            if col >> r & 1:
                l, t = x * U, (7 - r) * U
                pen.moveTo((l, t)); pen.lineTo((l + U, t)); pen.lineTo((l + U, t - U)); pen.lineTo((l, t - U)); pen.closePath()
    return pen.glyph()
names = {c: f'u{ord(c):04X}' for c in g}
fb = FontBuilder(800, isTTF=True)
order = ['.notdef'] + list(names.values())
fb.setupGlyphOrder(order)
cmap = {ord(c): n for c, n in names.items()}
fb.setupCharacterMap(cmap)
fb.setupGlyf({'.notdef': draw([0x7F, 0x41, 0x41, 0x41, 0x7F])} | {names[c]: draw(v) for c, v in g.items()})
glyf = fb.font['glyf']
fb.setupHorizontalMetrics({n: (600, getattr(glyf[n], 'xMin', 0) if glyf[n].numberOfContours else 0) for n in order})
fb.setupHorizontalHeader(ascent=800, descent=-200)
fb.setupOS2(sTypoAscender=800, sTypoDescender=-200, usWinAscent=800, usWinDescent=200, sCapHeight=700, sxHeight=500)
fb.setupNameTable({'familyName': 'SpaceCRUD', 'styleName': 'Regular'}); fb.setupPost()
fb.font.flavor = 'woff2'
out = root / 'site/fonts/spacecrud.woff2'; out.parent.mkdir(parents=True, exist_ok=True); fb.save(out); print(out, out.stat().st_size, 'bytes')
