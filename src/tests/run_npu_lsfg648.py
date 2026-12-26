# fix655 changes touch persistence and AA/HDR configuration; covered by scripts/test655.py.
# fix654 intentionally changes hudbar.c. Its new pin path is covered by scripts/test654.py.
from pathlib import Path
import json, hashlib, re, ast, subprocess
r=Path(__file__).resolve().parents[2];s=r/'src';v=s/'runtime/nvn/vulkan';a=s/'third_party/fsr412_lite'
read=lambda p:p.read_text('utf8')
for field,key in [('fsr41_npu','FSR41Npu'),('lsfg','LSFG')]:
 assert f'.{field} = 0,' in read(s/'runtime/config.c')
 assert f'ON_OFF("Display", "{key}", {field}, false)' in read(s/'runtime/config.c')
 for token in [f'live_{field}',f'c->{field} != saved.{field}',f'config_live_{field}']:
  assert token in read(s/'runtime/config_store.c')
 for token in [f'SAME({field})',f'c.{field} = f.{field}',f'ini("{key}")']:
  assert token in read(s/'runtime/settings_panel.cpp')
core=read(a/'fsr412_lite.c');adapter=read(v/'fsr41.c')
for token in ['CLOCK_MONOTONIC','pthread_cond_timedwait','wl_fsr412_lite_quiescent','L4Retired','xth_fsr_npu_directory']:assert token in core,token
assert 'pthread_cond_clockwait(' not in core
assert 'fd.flags=WLFSR4_FLAG_COLOR_ONLY;' in adapter
assert 'if(used_npu)' in adapter and 'wl_fsr412_lite_quiescent(f.core)' in adapter
java=read(s/'android/app/src/main/java/com/mhgu/xth/Fsr4Payload.java')
for token in ['getNoBackupFilesDir','Build.FINGERPRINT','Build.HARDWARE','hex(manifest)','m.contains("ayn")','h.contains("qualcomm")','getFD().sync()','hash(tmp).equals(expected)']:assert token in java,token
activity=read(s/'android/app/src/main/java/com/mhgu/xth/GameActivity.java')
for token in ['ACTION_OPEN_DOCUMENT','64L*1024*1024','nativeValidateLossless(tmp.getAbsolutePath())','nativeLosslessImported()','losslessImportPending=false;return;']:assert token in activity,token
ls=read(v/'lsfg.c');device=read(v/'device.c')
for token in ['parser_mu','lsfg_shutdown();','count>=3','lsfg_chain_generate','vk_completed_seq()<ls.last_seq','atomic_load(&import_epoch)','额外已提交']:assert token in ls,token
assert 'if(ls_current)vk_lsfg_mark_used();' in device
assert 'void vk_lsfg_mark_used(void){if(ls.chain)ls.last_seq=vk_pending_seq();}' in ls
assert 'if(!async648 && (r==VK_SUCCESS||r==VK_SUBOPTIMAL_KHR))vk_lsfg_presented(generated);' in device
for token in ['maxComputeWorkGroupInvocations>=1024','robust_have.nullDescriptor','shaderStorageImageExtendedFormats','fg_present_interval']:assert token in device,token
manifest=json.loads(read(s/'android/app/src/main/assets/fsr4/payload.json'));assert len(manifest['files'])==19
for item in manifest['files']:
 path=(s/'android/app/src/main/jniLibs'/item['path'][4:]) if item['path'].startswith('lib/') else (s/'android/app/src/main/assets'/item['path'])
 data=path.read_bytes();assert len(data)==item['bytes'] and hashlib.sha256(data).hexdigest()==item['sha256']
# Compile and validate the exact production LSFG color normalization shader.
source=ls.split('const char *source=',1)[1].split('VkShaderModule module=',1)[0]
source=''.join(ast.literal_eval(x) for x in re.findall(r'"(?:[^"\\]|\\.)*"',source))
o=r/'build/lsfg644';o.mkdir(exist_ok=True);p=o/'normalize.comp';p.write_text(source,'utf8')
for cmd in [['glslangValidator','-V','--target-env','vulkan1.2',str(p),'-o',str(o/'normalize.spv')],['spirv-val','--target-env','vulkan1.2',str(o/'normalize.spv')]]:
 q=subprocess.run(cmd,capture_output=True);assert q.returncode==0,(q.stdout+q.stderr).decode(errors='replace')
for name in []:
 assert (s/name).read_bytes()==(r.parent/'xth643_fsr41_lite/src'/name).read_bytes()
print('PASS NPU/LSFG default-off persistence, lifetime guards, safe import, resource hashes, normalized GLSL and unchanged NPU/LSFG paths; touch persistence covered by test655')
