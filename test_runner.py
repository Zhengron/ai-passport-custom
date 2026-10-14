"""Native Windows host gate; use tools/validate.sh in an activated POSIX IDF shell."""
from pathlib import Path
import os
import subprocess
import sys
import uuid
from datetime import datetime
ROOT=Path(__file__).resolve().parent
os.chdir(ROOT)
sys.stdout.reconfigure(encoding='utf-8',errors='replace')
sys.stderr.reconfigure(encoding='utf-8',errors='replace')
os.environ['PYTHONUTF8']='1'
os.environ['ZIG_GLOBAL_CACHE_DIR']=str(ROOT/'.tools/zig-cache')
os.environ['ZIG_LOCAL_CACHE_DIR']=str(ROOT/'.tools/zig-local-cache')
os.environ['PYTHONDONTWRITEBYTECODE']='1'
OUT=ROOT/'build/host';OUT.mkdir(parents=True,exist_ok=True)
temp=ROOT/'.tools/test-tmp';temp.mkdir(parents=True,exist_ok=True)
for key in ['TMP','TEMP','TMPDIR']: os.environ[key]=str(temp)
CC=ROOT/'.tools/w64devkit/bin/gcc.exe'
os.environ['PATH']=str(CC.parent)+os.pathsep+str(ROOT/'.tools/venv/Scripts')+os.pathsep+os.environ['PATH']
def run(args):
    with (ROOT/'.agent_history.log').open('a',encoding='utf-8') as f: f.write('['+datetime.now().isoformat()+'] [EXEC] '+' '.join(map(str,args))+'\n')
    result=subprocess.run(list(map(str,args)),cwd=ROOT,capture_output=True,text=True,encoding='utf-8',errors='replace')
    if result.returncode:
        print('\n'.join((result.stdout+result.stderr).splitlines()[-30:]))
        raise SystemExit(result.returncode)
    output=(result.stdout+result.stderr).strip()
    if output: print('\n'.join(output.splitlines()[-10:]) if '--build' in args else output,flush=True)
def compile_test(name,sources,includes,extra=()):
    exe=OUT/(name+'.exe')
    optimize=['-O2','-fwhole-program'] if name.startswith('test_demo_') and name.endswith('_runtime') else ['-O0']
    run([CC,'-std=c11','-Wall','-Wextra','-Werror',*optimize,*['-I'+i for i in includes],*sources,*extra,'-o',exe])
    run([exe])
compile_test('test_racer',['tests/test_racer.c','main/racer.c','main/racer_render.c'],['main'])
compile_test('test_suite',['tests/test_suite.c','main/suite.c','main/suite_render.c','main/flashcards.c','main/racer.c','main/racer_render.c'],['main'])
compile_test('test_network_model',['tests/test_network_model.c','main/network_model.c','.tools/esp-idf/components/json/cJSON/cJSON.c'],['main','.tools/esp-idf/components/json/cJSON'])
compile_test('test_network_app',['tests/test_network_app.c','main/network_model.c','.tools/esp-idf/components/json/cJSON/cJSON.c'],['tests/network_stubs','main','.tools/esp-idf/components/json/cJSON'],['-Wl,--wrap=malloc,--wrap=calloc'])
for name,sources,includes in [
 ('ui_pixel_math',['main/ui_pixel_math.c'],['main']),
 ('demo_navigation',['main/demo_navigation.c'],['main']),
 ('key_guard',[],['main']),
 ('bsp_display_rounding',['components/bsp/src/bsp_display_rounding.c'],['components/bsp/src']),
 ('bsp_es8311_sleep_check',['components/bsp/src/bsp_es8311_sleep_check.c'],['components/bsp/src']),
 ('bsp_button',[],['tests/bsp_stubs','components/bsp/include']),
 ('bsp_lvgl_init',['components/bsp/src/bsp_display_rounding.c'],['tests/bsp_stubs','components/bsp/include']),
 ('bsp_audio_recovery',['components/bsp/src/bsp_es8311_sleep_check.c'],['tests/audio_stubs','components/bsp/include','components/bsp/src']),
]: compile_test('test_'+name,['tests/test_'+name+'.c',*sources],includes)
for name in ['audio','low_power','ble','wifi']:
    compile_test('test_demo_'+name+'_runtime',['tests/test_demo_'+name+'_runtime.c'],['tests/demo_stubs','main'])
for name in ['deep_sleep_contract','key_wake_contract','check_repo','verify_firmware','archive_firmware','install_passport_skills']:
    run([sys.executable,'tests/test_'+name+'.py'])
run([sys.executable,'tools/check_repo.py'])
run([ROOT/'.tools/actionlint.exe','-shellcheck=','-pyflakes=',*ROOT.glob('.github/workflows/*.yml')])
cmake=ROOT/'.tools/venv/Scripts/cmake.exe'
run([cmake,'-S','tests/racer_host','-B','build/ui-host','-G','Ninja',
     '-DCMAKE_C_COMPILER='+str(CC),'-DCMAKE_CXX_COMPILER='+str(CC.with_name('g++.exe'))])
run([cmake,'--build','build/ui-host','--parallel','4'])
def rotate_profiles(directory):
    profiles=ROOT/'build/coverage/previous';profiles.mkdir(parents=True,exist_ok=True)
    for profile in (ROOT/directory).rglob('*.gcda'):
        assert profile.resolve().is_relative_to(ROOT)
        destination=profiles/(profile.name+'.'+uuid.uuid4().hex)
        with (ROOT/'.agent_history.log').open('a',encoding='utf-8') as log:
            log.write('['+datetime.now().isoformat()+'] [MOVE] '+profile.relative_to(ROOT).as_posix()+' -> '+destination.relative_to(ROOT).as_posix()+'\n')
        profile.rename(destination)
rotate_profiles('build/ui-host')
run([ROOT/'build/ui-host/test_racer_app.exe'])
run([ROOT/'build/ui-host/test_suite_app.exe'])
rotate_profiles('build/coverage')
run([sys.executable,'tools/check_racer_coverage.py'])
run([sys.executable,'tools/render_racer_preview.py'])
run([cmake,'-S','tests/racer_host','-B','build/ui-pool','-G','Ninja','-DSUITE_POOL_TEST=ON',
     '-DCMAKE_C_COMPILER='+str(CC),'-DCMAKE_CXX_COMPILER='+str(CC.with_name('g++.exe'))])
run([cmake,'--build','build/ui-pool','--parallel','4'])
rotate_profiles('build/ui-pool')
run([sys.executable,'-c',"import subprocess; subprocess.run(['build/ui-pool/test_suite_app.exe'],check=True,timeout=30)"])
print('Host tests: PASS')
