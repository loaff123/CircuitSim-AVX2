"""Validate the native run and export a classic script for file:// and Pages."""
import hashlib
import json
import math
from pathlib import Path
from statistics import median, geometric_mean

root = Path(__file__).resolve().parent
data = json.loads((root / 'results/full.json').read_text(encoding='utf-8'))
assert data['sha256'] == hashlib.sha256((root / 'solution.cpp').read_bytes()).hexdigest()
assert data['full'] and not data['baseline_only']
assert [r['id'] for r in data['rows']] == list(range(1, 10))
for r in data['rows']:
    a,b = r['reference'],r['candidate']
    assert r['pass'] and len(a) == len(b) == 3 and min(a+b)>0
    assert math.isclose(median(a)/median(b),r['speedup'],rel_tol=1e-12)
print('geometric mean',geometric_mean(r['speedup'] for r in data['rows']))
for i in range(0,9,3):
    print('family', i//3+1, geometric_mean(r['speedup'] for r in data['rows'][i:i+3]))
out = root / 'docs/measurements.js'
out.write_text('const measurements = '+json.dumps(data, indent=2)+';\n',encoding='utf-8',newline='\n')
