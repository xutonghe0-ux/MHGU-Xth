package com.mhgu.xth;

import android.app.Activity;
import android.content.pm.PackageManager;
import android.media.AudioFormat;
import android.media.AudioRecord;
import android.media.MediaRecorder;
import android.os.Handler;
import android.os.Looper;
import android.os.SystemClock;
import android.util.Log;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.util.zip.ZipFile;
import java.util.zip.ZipEntry;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

final class OfflineSpeechInput {
    interface Listener {
        void onReady();
        void onResult(String text);
        void onFailure(String reason);
    }

    private static final String TAG = "OfflineSpeechInput";
    private static final int SAMPLE_RATE = 16000;
    private static final int FRAME_SAMPLES = 1600;
    private static final int INITIAL_SILENCE_MS = 1750;
    private static final int END_SILENCE_MS = 350;
    private static final int MAX_UTTERANCE_MS = 20000;

    private final Activity activity;
    private final Handler main = new Handler(Looper.getMainLooper());
    private final ExecutorService worker = Executors.newSingleThreadExecutor();
    private final ExecutorService modelWorker = Executors.newSingleThreadExecutor();
    private volatile AudioRecord recorder;
    private volatile boolean running;
    private volatile boolean cancelled;
    private boolean modelReady;
    private volatile boolean enabled = true;
    private static native void freeModel();

    private static native boolean initModel(String path);
    private static native String transcribe(short[] pcm);

    OfflineSpeechInput(Activity activity) {
        this.activity = activity;
    }

    boolean hasModelPackage() {
        try {
            String modelPackage = "com.mhgu.xth.speechmodel";
            return activity.getPackageManager().checkSignatures(activity.getPackageName(), modelPackage)
                    == PackageManager.SIGNATURE_MATCH;
        } catch (RuntimeException error) {
            return false;
        }
    }

    boolean isRunning() {
        return running;
    }

    void preload() {
        modelWorker.execute(() -> {
            try {
                ensureModel();
            } catch (Exception error) {
                Log.w(TAG, "offline model preload failed", error);
            }
        });
    }

    private synchronized void ensureModel() throws Exception {
        if (!enabled || modelReady) return;
        File model = prepareModel();
        if (!initModel(model.getAbsolutePath())) throw new IllegalStateException("model load failed");
        modelReady = true;
        Log.i(TAG, "offline Chinese model loaded");
    }

    void start(Listener listener) {
        if (!enabled || running) return;
        running = true;
        cancelled = false;
        worker.execute(() -> run(listener));
    }

    void stop() {
        cancelled = true;
        AudioRecord active = recorder;
        if (active != null && active.getRecordingState() == AudioRecord.RECORDSTATE_RECORDING) {
            try {
                active.stop();
            } catch (IllegalStateException ignored) {
            }
        }
    }

    void setEnabled(boolean value) {
        if (enabled == value) return;
        enabled = value;
        if (!value) {
            stop();
            modelWorker.execute(this::releaseModel);
        }
    }

    private synchronized void releaseModel() {
        if (enabled || !modelReady) return;
        freeModel();
        modelReady = false;
    }

    void close() {
        setEnabled(false);
        stop();
        worker.shutdownNow();
        modelWorker.shutdown();
    }

    private void run(Listener listener) {
        try {
            String text = captureAndTranscribe(listener);
            if (!cancelled) deliver(() -> listener.onResult(text));
        } catch (Exception error) {
            Log.e(TAG, "offline recognition failed", error);
            if (!cancelled) deliver(() -> listener.onFailure(error.getMessage()));
        } finally {
            AudioRecord active = recorder;
            recorder = null;
            if (active != null) active.release();
            running = false;
        }
    }

    private File prepareModel() throws Exception {
        File folder = new File(activity.getFilesDir(), "speech");
        if (!folder.exists() && !folder.mkdirs()) throw new IllegalStateException("cannot create model folder");
        String pack = "com.mhgu.xth.speechmodel";
        PackageManager packages = activity.getPackageManager();
        if (packages.checkSignatures(activity.getPackageName(), pack) != PackageManager.SIGNATURE_MATCH) {
            throw new IllegalStateException("请安装 MHGU Xth 语音模型包，然后重启游戏");
        }
        String apk = packages.getApplicationInfo(pack, 0).sourceDir;
        try (ZipFile archive = new ZipFile(apk)) {
            for (String tier : new String[]{"tiny", "base", "small"}) {
                String filename = "ggml-" + tier + "-q5_1.bin";
                ZipEntry entry = archive.getEntry("assets/asr/" + filename);
                if (entry == null) continue;
                File model = new File(folder, tier + "-" + entry.getCrc() + ".bin");
                if (model.isFile() && model.length() == entry.getSize()) return model;
                File temporary = File.createTempFile("model-", ".tmp", folder);
                try {
                    try (InputStream input = archive.getInputStream(entry);
                         FileOutputStream output = new FileOutputStream(temporary)) {
                        byte[] buffer = new byte[64 * 1024];
                        int count;
                        while ((count = input.read(buffer)) != -1) {
                            if (Thread.currentThread().isInterrupted()) throw new InterruptedException();
                            output.write(buffer, 0, count);
                        }
                        output.getFD().sync();
                    }
                    if (temporary.length() != entry.getSize() || !temporary.renameTo(model)) {
                        throw new IllegalStateException("语音模型读取失败");
                    }
                    return model;
                } finally {
                    if (temporary.exists()) temporary.delete();
                }
            }
        }
        throw new IllegalStateException("语音模型包里没有可用的模型");
    }

    private String captureAndTranscribe(Listener listener) throws Exception {
        int minimum = AudioRecord.getMinBufferSize(SAMPLE_RATE, AudioFormat.CHANNEL_IN_MONO,
                AudioFormat.ENCODING_PCM_16BIT);
        if (minimum <= 0) throw new IllegalStateException("microphone format is unavailable");
        AudioRecord active = new AudioRecord(MediaRecorder.AudioSource.VOICE_RECOGNITION, SAMPLE_RATE,
                AudioFormat.CHANNEL_IN_MONO, AudioFormat.ENCODING_PCM_16BIT,
                Math.max(minimum, FRAME_SAMPLES * 2) * 2);
        if (active.getState() != AudioRecord.STATE_INITIALIZED) {
            active.release();
            throw new IllegalStateException("microphone could not be opened");
        }
        recorder = active;
        active.startRecording();
        deliver(listener::onReady);

        short[] frame = new short[FRAME_SAMPLES];
        ByteArrayOutputStream audio = new ByteArrayOutputStream(SAMPLE_RATE * 4);
        long startedAt = SystemClock.elapsedRealtime();
        long lastSpeechAt = startedAt;
        boolean heardSpeech = false;
        double noiseFloor = 0;
        double peakRms = 0;
        int speechFrames = 0;
        byte[] encoded = new byte[FRAME_SAMPLES * 2];

        while (!cancelled) {
            int read = active.read(frame, 0, frame.length, AudioRecord.READ_BLOCKING);
            if (read < 0) throw new IllegalStateException("microphone read failed: " + read);
            if (read == 0) continue;

            double energy = 0.0;
            for (int i = 0; i < read; i++) {
                double sample = frame[i];
                energy += sample * sample;
                encoded[i * 2] = (byte) (frame[i] & 0xff);
                encoded[i * 2 + 1] = (byte) ((frame[i] >>> 8) & 0xff);
            }
            audio.write(encoded, 0, read * 2);

            long now = SystemClock.elapsedRealtime();
            double rms = Math.sqrt(energy / read);
            peakRms = Math.max(peakRms, rms);
            double threshold = Math.max(65, noiseFloor * 2.5);
            if (rms >= threshold) {
                if (++speechFrames >= 2) heardSpeech = true;
                if (heardSpeech) lastSpeechAt = now;
            } else {
                speechFrames = 0;
                noiseFloor = noiseFloor * .9 + rms * .1;
            }
            if (!heardSpeech && now - startedAt >= INITIAL_SILENCE_MS) break;
            if (heardSpeech && now - lastSpeechAt >= END_SILENCE_MS) break;
            if (now - startedAt >= MAX_UTTERANCE_MS) break;
        }

        active.stop();
        Log.i(TAG, "capture peakRms=" + (int)peakRms + " speech=" + heardSpeech
                + " samples=" + audio.size() / 2);
        if (cancelled) return "";
        if (!heardSpeech) return "";

        byte[] bytes = audio.toByteArray();
        short[] samples = new short[bytes.length / 2];
        for (int i = 0; i < samples.length; i++) {
            samples[i] = (short) ((bytes[i * 2] & 0xff) | (bytes[i * 2 + 1] << 8));
        }
        ensureModel();
        if (cancelled) return "";
        long decodeStart = SystemClock.elapsedRealtime();
        String result = transcribe(samples);
        Log.i(TAG, "decode ms=" + (SystemClock.elapsedRealtime() - decodeStart)
                + " chars=" + (result == null ? 0 : result.length()));
        return result;
    }

    private void deliver(Runnable callback) {
        main.post(() -> {
            if (!cancelled) callback.run();
        });
    }
}
