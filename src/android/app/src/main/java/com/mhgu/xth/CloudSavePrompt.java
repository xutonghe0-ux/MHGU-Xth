package com.mhgu.xth;

import android.app.AlertDialog;
import android.os.Handler;
import android.os.Looper;
import android.widget.Toast;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import io.github.mhsave.WebDavClient;

/** Save-completion driven: no timer or file watcher while the game is idle. */
final class CloudSavePrompt {
    private final GameActivity activity;
    private final Handler ui = new Handler(Looper.getMainLooper());
    private boolean resumed, closed, pending, uploading;
    private AlertDialog dialog;

    CloudSavePrompt(GameActivity activity) { this.activity = activity; }

    private String t(String en, String es, String zh) {
        int lang = RecompLanguage.from(activity);
        return lang == 2 ? zh : lang == 1 ? es : en;
    }

    void saved() {
        if (closed || CloudAccount.authenticated(activity) == null) return;
        pending = true;
        show();
    }

    void resume() { resumed = true; show(); }
    void pause() { resumed = false; }
    void close() {
        closed = true;
        ui.removeCallbacksAndMessages(null);
        if (dialog != null) dialog.dismiss();
    }

    private void show() {
        if (closed || !resumed || !pending || uploading || dialog != null
                || activity.isFinishing() || activity.isDestroyed()) return;
        if (CloudAccount.authenticated(activity) == null) { pending = false; return; }
        dialog = new com.mhgu.xth.HunterUi.Builder(activity)
                .setTitle(t("Cloud save", "Guardado en la nube", "云存档"))
                .setMessage(t("Game saved. Upload a cloud copy?", "Partida guardada. ¿Subir una copia a la nube?",
                        "游戏保存完成，是否保存一份云存档？"))
                .setPositiveButton(t("Yes", "Sí", "是"), (d, which) -> {
                    pending = false;
                    upload();
                })
                .setNegativeButton(t("No", "No", "否"), (d, which) -> pending = false)
                .setOnCancelListener(d -> pending = false)
                .create();
        dialog.setOnDismissListener(d -> { dialog = null; show(); });
        dialog.show();
    }

    private void upload() {
        final String[] account = CloudAccount.authenticated(activity);
        if (account == null || uploading) return;
        uploading = true;
        toast(t("Uploading cloud save…", "Subiendo partida…", "正在上传云存档…"));
        // Create a worker only after an explicit Yes, and release it after this upload.
        ExecutorService worker = Executors.newSingleThreadExecutor();
        worker.execute(() -> {
            boolean success = false;
            try {
                byte[] save = null;
                for (int attempt = 0; attempt < 10 && save == null; attempt++) {
                    save = GameActivity.nativeCloudSaveSnapshot();
                    if (save == null) Thread.sleep(200);
                }
                if (save == null) throw new java.io.IOException("save busy");
                CloudCore.uploadSnapshot(save, new WebDavClient(account[0], account[1]));
                success = true;
            } catch (Exception error) {
                // Do not log server responses or credentials. The local save is unchanged.
            } finally {
                final boolean uploaded = success;
                ui.post(() -> {
                    uploading = false;
                    if (closed) return;
                    toast(uploaded ? t("Cloud save uploaded.", "Partida subida.", "云存档保存成功。")
                            : t("Upload failed. Local save is safe; retry from Cloud saves.",
                                    "Falló la subida. La partida local está guardada; reintenta desde Nube.",
                                    "云存档上传失败，本地存档已保存，可到云存档页面重试。"));
                    show();
                });
                worker.shutdown();
            }
        });
    }

    private void toast(String message) { Toast.makeText(activity, message, Toast.LENGTH_LONG).show(); }
}
