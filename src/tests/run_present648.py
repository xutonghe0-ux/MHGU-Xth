# fix655 changes touch persistence and AA/HDR configuration; covered by scripts/test655.py.
# fix654 intentionally changes hudbar.c. Its new pin path is covered by scripts/test654.py.
from pathlib import Path
import subprocess,os,json
r=Path(__file__).resolve().parents[2];v=r/'src/runtime/nvn/vulkan';out=r/'build/present648';out.mkdir(parents=True,exist_ok=True)
vc=r'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat'
p=subprocess.run(f'call "{vc}" >nul && set',shell=True,capture_output=True,text=True,check=True);env=os.environ.copy()
for line in p.stdout.splitlines():
 k,sep,val=line.partition('=')
 if sep:env[k]=val
cc=Path(next(x for k,x in env.items() if k.lower()=='vctoolsinstalldir'))/'bin/Hostx64/x64/cl.exe'
p=subprocess.run([str(cc),'/nologo','/std:c11','/utf-8','/Od','/I'+str(r/'src/tests/present648_host'),'/I'+str(v),'/IC:/VulkanSDK/1.4.341.1/Include',str(r/'src/tests/present648_host/test.c'),'/Fe'+str(out/'test.exe'),'/Fo'+str(out)+'\\'],env=env,capture_output=True)
(out/'compile.log').write_bytes(p.stdout+p.stderr);assert not p.returncode,(p.stdout+p.stderr).decode(errors='replace')
with (out/'thread.log').open('wb') as log:
 for i in range(20):
  p=subprocess.run([str(out/'test.exe')],capture_output=True,timeout=10);log.write(p.stdout+p.stderr);assert not p.returncode,(p.stdout+p.stderr).decode(errors='replace')
dev=(v/'device.c').read_text('utf8');fsr=(v/'fsr41.c').read_text('utf8')
for text in ['queue_props648[g_vk.qfam].queueCount>=2','present_vk_queue648!=g_vk.queue','second queue device creation failed','qi.queueCount=queue_count648=1','config_live_lsfg() && !hdr && present_jobs648.started','job.present_id=present_time.presentID;job.desired_ns=present_time.desiredPresentTime;','if(!async648 && (r==VK_SUCCESS||r==VK_SUBOPTIMAL_KHR))','worker_present=%.2f']:assert text in dev,text
for fn in ['create_swapchain','recreate_swapchain','surface_destroy']:
 assert 'static void '+fn+'(void) {\n    present_collect648(1);' in dev,fn
assert 'present_collect648(1);xth_present_stop648(&present_jobs648);' in dev
assert 'f.canvas=xth_fsr_canvas648(w,h);' in fsr
for name in ['runtime/hle/vi.c']:
 assert (r/'src'/name).read_bytes()==(r.parent/'xth647_latency_cadence/src'/name).read_bytes(),name
(out/'results.json').write_text(json.dumps(dict(real_threaded_runs=20,jobs_per_run=212,max_pending=2,ordering_checked=True,backpressure_checked=True,arguments_owned=True,counts_only_after_driver_success=True,error_priority_checked=True,drain_and_restart_checked=True,separate_queue_required=True,single_queue_fallback=True,swapchain_teardown_drains=True,exact_input_dimensions_passed=True,phone_tested=False,actual_wsi_tested=False),indent=2),'utf8')
print('PASS 20 real-thread runs x212 jobs, bounded backpressure, ownership, FIFO, success-only counters, error handling, teardown drain, restart, queue fallback, exact FSR input geometry')
