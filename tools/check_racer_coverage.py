"""Measure GCC branch outcomes and lines in all changed game C sources."""
from pathlib import Path
import gzip
import json
import os
import subprocess

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'build/coverage';OUT.mkdir(parents=True,exist_ok=True)
CC=ROOT/'.tools/w64devkit/bin/gcc.exe'
GCOV=CC.with_name('gcov.exe')
os.environ['PATH']=str(CC.parent)+os.pathsep+os.environ['PATH']
subprocess.run([str(CC),'--coverage','-std=c11','-O0','-Imain','tests/test_racer.c','main/racer.c','main/racer_render.c','-o',str(OUT/'core.exe')],cwd=ROOT,check=True)
subprocess.run([str(OUT/'core.exe')],cwd=ROOT,check=True)
notes=[OUT/'core-racer.gcno',OUT/'core-racer_render.gcno',ROOT/'build/ui-host/CMakeFiles/test_racer_app.dir/test_app.c.gcno']
for note in notes:
    subprocess.run([str(GCOV),'-b','-c','--json-format',str(note)],cwd=OUT,check=True,capture_output=True)
metrics={}
for report in OUT.glob('*.gcov.json.gz'):
    data=json.loads(gzip.decompress(report.read_bytes()))
    for f in data['files']:
        path=Path(f['file'])
        if path.name not in ['racer.c','racer_render.c','racer_app.c']:continue
        lines=f['lines']; branches=[b for line in lines for b in line.get('branches',[])]
        metrics[path.name]={'line_percent':round(100*sum(line['count']>0 for line in lines)/len(lines),2),
                            'branch_percent':round(100*sum(b['count']>0 for b in branches)/len(branches),2)}
        assert metrics[path.name]['line_percent']>=90 and metrics[path.name]['branch_percent']>=90,metrics[path.name]
assert set(metrics)=={'racer.c','racer_render.c','racer_app.c'},metrics
(OUT/'summary.json').write_text(json.dumps(metrics,indent=2)+'\n',encoding='utf-8')
print(json.dumps(metrics,ensure_ascii=False))
