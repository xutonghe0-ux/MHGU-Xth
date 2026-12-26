#include <jni.h>
#include <whisper.h>
extern "C" int config_live_speech_chat(void);

#include <algorithm>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace {
std::mutex g_asr_mutex;
whisper_context *g_asr_context;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_mhgu_xth_OfflineSpeechInput_initModel(JNIEnv *env, jclass, jstring path) {
    const char *model_path = env->GetStringUTFChars(path, nullptr);
    if (!model_path) return JNI_FALSE;

    std::lock_guard<std::mutex> lock(g_asr_mutex);
    if (!g_asr_context) {
        whisper_context_params params = whisper_context_default_params();
        params.use_gpu = false;
        g_asr_context = whisper_init_from_file_with_params(model_path, params);
    }
    env->ReleaseStringUTFChars(path, model_path);
    return g_asr_context ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT void JNICALL
Java_com_mhgu_xth_OfflineSpeechInput_freeModel(JNIEnv *, jclass) {
    std::lock_guard<std::mutex> lock(g_asr_mutex);
    if (g_asr_context) whisper_free(g_asr_context);
    g_asr_context = nullptr;
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_mhgu_xth_OfflineSpeechInput_transcribe(JNIEnv *env, jclass, jshortArray audio) {
    if (!audio) return nullptr;
    const jsize sample_count = env->GetArrayLength(audio);
    if (sample_count <= 0) return nullptr;

    std::vector<jshort> pcm16(static_cast<size_t>(sample_count));
    env->GetShortArrayRegion(audio, 0, sample_count, pcm16.data());
    if (env->ExceptionCheck()) return nullptr;

    std::vector<float> pcmf32(pcm16.size());
    std::transform(pcm16.begin(), pcm16.end(), pcmf32.begin(),
                   [](jshort sample) { return static_cast<float>(sample) / 32768.0f; });

    std::lock_guard<std::mutex> lock(g_asr_mutex);
    if (!g_asr_context) return nullptr;

    whisper_full_params params = whisper_full_default_params(WHISPER_SAMPLING_BEAM_SEARCH);
    params.beam_search.beam_size = 3;
    params.initial_prompt = "简体中文。怪物猎人集会所多人联机聊天，玩家在交流组队、房间和狩猎任务。";
    params.n_threads = std::clamp(static_cast<int>(std::thread::hardware_concurrency()), 2, 6);
    params.translate = false;
    params.no_context = true;
    params.single_segment = true;
    params.print_progress = false;
    params.print_realtime = false;
    params.print_timestamps = false;
    params.no_timestamps = true;
    params.language = "zh";
    params.detect_language = false;
    params.abort_callback = [](void *) { return !config_live_speech_chat(); };

    if (whisper_full(g_asr_context, params, pcmf32.data(), pcmf32.size()) != 0) return nullptr;

    std::string text;
    const int segment_count = whisper_full_n_segments(g_asr_context);
    for (int i = 0; i < segment_count; ++i) {
        const char *segment = whisper_full_get_segment_text(g_asr_context, i);
        if (segment) text += segment;
    }
    return env->NewStringUTF(text.c_str());
}
