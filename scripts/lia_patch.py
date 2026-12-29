import re
from pathlib import Path

root = Path('.')
out = []

def emit(name, text):
    out.append(f'===== {name} =====\n{text}')

def lines_of(rel):
    return (root / rel).read_text(errors='replace').splitlines()

def numbered(lines, s, e):
    s = max(0, s)
    e = min(len(lines), e)
    return '\n'.join(f'{i+1}: {lines[i]}' for i in range(s, e))

def around(rel, needle, before=5, after=40, occ=0):
    lines = lines_of(rel)
    hits = [i for i, l in enumerate(lines) if needle in l]
    if not hits:
        return f'(not found: {needle})'
    i = hits[min(occ, len(hits) - 1)]
    return numbered(lines, i - before, i + after + 1)

def around_any(rel, needles, before=18, after=25):
    lines = lines_of(rel)
    hits = [i for i, l in enumerate(lines) if any(n in l for n in needles)]
    keep = []
    for i in hits:
        s = max(0, i - before)
        e = min(len(lines), i + after + 1)
        if keep and s <= keep[-1][1]:
            keep[-1] = (keep[-1][0], max(keep[-1][1], e))
        else:
            keep.append((s, e))
    if not keep:
        return '(no match)'
    return '\n---\n'.join(numbered(lines, s, e) for s, e in keep)

emit('app/app.blood page_input', around('app/app.blood', 'fn page_input', 6, 75))
emit('app/app.blood continuous_stage', around('app/app.blood', 'fn continuous_stage', 4, 115))
emit('app/app.blood page nodes', around_any('app/app.blood', ['"page_frame"', 'v.image("page"', 'page_input('], 22, 28))
emit('app/app.blood adopt_document', around('app/app.blood', 'pub fn Screen.adopt_document', 2, 105))
emit('app/app.blood end_selection', around('app/app.blood', 'pub fn Screen.end_selection', 2, 25))
emit('app/app.blood paint start', around('app/app.blood', 'fn Screen.paint', 3, 65))
emit('app/app.blood open_find', around('app/app.blood', 'pub fn Screen.open_find', 2, 35))
emit('app/app_tests bare_screen', around('app/app_tests.blood', 'fn bare_screen', 3, 40))
emit('app/AGENTS tail', numbered(lines_of('app/AGENTS.md'), 64, 120))
ml = lines_of('app/main.blood')
emit('app/main.blood tail', numbered(ml, max(0, len(ml) - 45), len(ml)))
emit('ui/reply', around('app/app.blood', '.Send(', 3, 10))
emit('native/unix.c head', numbered(lines_of('native/src/unix.c'), 0, 50))
emit('native/unix.c default reader', around('native/src/unix.c', 'tsuro_native_set_default_reader', 20, 85))
emit('native/unix.c statics', '\n'.join(l for l in lines_of('native/src/unix.c') if l.startswith('static ') or l.startswith('int tsuro_native_')))
emit('native/windows.c head', numbered(lines_of('native/src/windows.c'), 0, 85))
emit('native/windows.c default reader', around('native/src/windows.c', 'tsuro_native_set_default_reader', 12, 65))
emit('native/windows.c ShellExecute', around('native/src/windows.c', 'ShellExecute', 8, 12))
emit('native/windows.c wide', around('native/src/windows.c', 'MultiByteToWideChar', 6, 8))

blood_files = sorted((root / '.blood').rglob('*.blood')) if (root / '.blood').exists() else []
emit('.blood files', '\n'.join(str(p) for p in blood_files[:80]))
found = {}
for key in ['enum Reply', 'struct InputEvent', 'enum Input', 'struct Color']:
    for p in blood_files:
        t = p.read_text(errors='replace')
        if key in t:
            ls = t.splitlines()
            hits = [i for i, l in enumerate(ls) if key in l]
            chunk = '\n'.join(numbered(ls, i - 4, i + 28) for i in hits[:2])
            found.setdefault(p, []).append(f'-- {key}\n{chunk}')
for p, chunks in list(found.items())[:6]:
    emit(f'.blood {p}', '\n'.join(chunks))

cur = []
for p in blood_files:
    ls = p.read_text(errors='replace').splitlines()
    for i, l in enumerate(ls):
        if 'cursor' in l.lower():
            cur.append(f'{p}:{i+1}: {l.strip()}')
            if len(cur) >= 25:
                break
    if len(cur) >= 25:
        break
emit('.blood cursor lines', '\n'.join(cur) if cur else '(none)')

(root / 'lia-digest.txt').write_text('\n\n'.join(out))
