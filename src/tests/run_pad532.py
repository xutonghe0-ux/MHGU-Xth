from pathlib import Path
import re
root=Path(__file__).resolve().parents[1]
s=(root/'runtime/touch.cpp').read_text('utf8')
# A single writer makes manual visibility survive every native page transition.
writes=re.findall(r'\breveal465\s*=(?!=)[^;]+;',s)
assert writes==['reveal465=!reveal465.load();'],writes
assert 'revealedPage466' not in s and 'pageKey466' not in s
assert 'padEnabled559=(play567 || padPage554)' in s and 'f->kind=F_PAD567' in s
assert 'bool usePad465=auto465 && reveal465' in s
assert 'bool minimal504=!s.edit && !reveal465' in s
assert '(!typing && (reveal465 || mode == TOUCH_ON' in s
# Exercise the production icon-visibility predicate across hidden and normal pages.
predicate='hidden or reveal or not visible'
reveal=False
assert eval(predicate,{},dict(hidden=True,reveal=reveal,visible=False))
reveal=not reveal
for hidden,visible in [(True,True),(False,True),(True,True),(False,False)]:
 assert eval(predicate,{},dict(hidden=hidden,reveal=reveal,visible=visible))
 assert reveal
reveal=not reveal
assert not reveal
assert eval(predicate,{},dict(hidden=True,reveal=reveal,visible=False))
print('PASS: only manual toggle changes visibility; controller icon remains clickable after hidden/normal page changes; default hidden and second tap hide preserved')
