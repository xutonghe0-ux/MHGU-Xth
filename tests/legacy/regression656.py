from pathlib import Path
import subprocess,sys,json

root=Path(__file__).resolve().parents[1]
out=root/'build/regression656';out.mkdir(parents=True,exist_ok=True)
names=['move612','aim611','lock530','bow607','free606','center605','swipe604','arc546',
       'valor552','hud600','share560','keys614','hud615','haptics615',
       'ammo_ui624','layers625','ammo_guard626','async_shader627','shader_index633','empty_ammo635','ammo_click636','new617','stick621','guard622','feedback561','haptic551','haptic616','volume616','ammo616','wheel564','ammo_state640','ammo_refresh641','shader642']
tests=['run_'+n+'.py' for n in names]+['test_native615.py','run_present656.py']
results=[]
with (out/'regression.log').open('wb') as log:
    for name in tests:
        p=subprocess.run([sys.executable,'-X','utf8',str(root/'src/tests'/name)],cwd=root,capture_output=True)
        body=p.stdout+p.stderr
        log.write(('=== '+name+' ===\n').encode()+body+b'\n')
        (out/(name+'.log')).write_bytes(body)
        results.append({'test':name,'exit_code':p.returncode,'passed':p.returncode==0})
        print(('PASS ' if p.returncode==0 else 'FAIL ')+name,flush=True)
        if p.returncode:
            print(body.decode('utf8',errors='replace'))
            (out/'results.json').write_text(json.dumps(results,indent=2),encoding='utf8')
            # Continue to report all independent regression results.
(out/'results.json').write_text(json.dumps(results,indent=2),encoding='utf8')
print('Completed '+str(len(tests))+' regression scripts')


assert len(results)==35 and all(x["passed"] for x in results), "regression failures"
