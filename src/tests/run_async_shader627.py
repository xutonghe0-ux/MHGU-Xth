from pathlib import Path
root=Path(__file__).resolve().parents[1]
p=(root/"runtime/settings_panel.cpp").read_text("utf8")
assert "Asynchronous shader compilation" in p
assert 'ifndef __ANDROID__  // (a phone: not worth a row)' not in p[p.index('add_bool(r, "stats"'):p.index('number(r, "drawdist"')]
zh=(root/"runtime/settings_locale_zh.h").read_text("utf8");assert '异步着色器编译' in zh
execs=(root/"runtime/nvn/vulkan/exec.c").read_text("utf8");assert 'shader_prewarm' in execs and 'pthread_create' in execs
print("PASS Android menu switch, localized label and existing async worker path")
