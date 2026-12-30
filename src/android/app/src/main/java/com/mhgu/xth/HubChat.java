package com.mhgu.xth;

import android.Manifest;
import android.app.AlertDialog;
import android.content.SharedPreferences;
import android.graphics.drawable.Drawable;
import android.media.AudioAttributes;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.os.SystemClock;
import android.os.VibrationEffect;
import android.os.Vibrator;
import android.util.Log;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import android.view.WindowManager;
import android.view.animation.AlphaAnimation;
import android.widget.EditText;
import android.widget.ImageButton;
import android.widget.RelativeLayout;
import android.widget.Toast;
import java.io.InputStream;
import java.nio.charset.StandardCharsets;

final class HubChat {
    static final int MIC_REQUEST = 0x4843;
    private static final int DOUBLE_TAP_MS = 300;
    private static final int HOLD_MS = 1500;
    private static final String TAG = "HubChat";
    private final GameActivity activity;
    private final ViewGroup parent;
    private final ImageButton icon;
    private final int iconSize;
    private final SharedPreferences prefs;
    private final Handler handler = new Handler(Looper.getMainLooper());
    private final OfflineSpeechInput speechInput;
    private boolean resumed, pressed, dragReady, dragging, waitingPermission, preloadRequested;
    private long lastTap;
    private final Runnable holdReady = this::onHoldReady;
    private void onHoldReady() {
        if (!pressed || !resumed) return;
        dragReady = true;
        clearTap();
        vibrateForDrag();
        note("long press ready for drag");
    }
    private void vibrateForDrag() {
        try {
            Vibrator vibrator = activity.getSystemService(Vibrator.class);
            if (vibrator != null && vibrator.hasVibrator()) {
                AudioAttributes attributes = new AudioAttributes.Builder()
                        .setUsage(AudioAttributes.USAGE_MEDIA)
                        .setContentType(AudioAttributes.CONTENT_TYPE_SONIFICATION)
                        .build();
                int strength = Haptics.scaledAmplitude(180);
                if (strength == 0) return;
                vibrator.vibrate(VibrationEffect.createOneShot(70, strength), attributes);
                note("media-channel vibration requested");
            } else {
                note("device vibrator unavailable");
            }
        } catch (RuntimeException error) {
            Log.w(TAG, "drag vibration failed", error);
            note("vibration failed");
        }
    }
    boolean interceptActivityTouch(MotionEvent event) {
        int action = event.getActionMasked();
        if (activityTouchActive) {
            touch(event);
            if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_CANCEL)
                activityTouchActive = false;
            return true;
        }
        if (action != MotionEvent.ACTION_DOWN || icon.getVisibility() != View.VISIBLE) return false;
        int[] location = new int[2];
        icon.getLocationOnScreen(location);
        float x = event.getRawX(), y = event.getRawY();
        if (x < location[0] || x >= location[0] + icon.getWidth() ||
            y < location[1] || y >= location[1] + icon.getHeight()) return false;
        activityTouchActive = true;
        note("activity touch captured");
        touch(event);
        return true;
    }

    private static void note(String message) {
        Log.i(TAG, message);
        trace(message);
    }

    private final Runnable refresh = this::refresh;
    private AlertDialog dialog;
    private float downRawX, downRawY, originX, originY;
    private long pressedAt;
    private boolean activityTouchActive;
    private Boolean lastShown;

    private static native boolean available();
    private static native boolean speechEnabled();
    private static native int displayState();
    private static native boolean submit(byte[] text);
    private static native void trace(String message);

    HubChat(GameActivity activity, ViewGroup parent) {
        this.activity = activity;
        this.parent = parent;
        speechInput = new OfflineSpeechInput(activity);
        prefs = activity.getSharedPreferences("hub_chat", 0);
        icon = new ImageButton(activity);
        icon.setContentDescription("集会所聊天");
        icon.setBackgroundColor(0x00000000);
        icon.setScaleType(android.widget.ImageView.ScaleType.FIT_CENTER);
        try (InputStream stream = activity.getAssets().open("hub_chat.png")) {
            icon.setImageDrawable(Drawable.createFromStream(stream, null));
        } catch (java.io.IOException error) {
            icon.setImageResource(android.R.drawable.ic_dialog_email);
        }
        iconSize = (int)(52 * activity.getResources().getDisplayMetrics().density);
        icon.setElevation(8 * activity.getResources().getDisplayMetrics().density);
        parent.addView(icon, new RelativeLayout.LayoutParams(iconSize, iconSize));
        icon.bringToFront();
        icon.setVisibility(View.INVISIBLE);
        parent.addOnLayoutChangeListener((v, l, t, r, b, ol, ot, or, ob) -> {
            if (!dragging && (r-l != or-ol || b-t != ob-ot)) restorePosition();
        });
        icon.setOnTouchListener((v, event) -> touch(event));
        restorePosition();
    }

    private void restorePosition() {
        if (parent.getWidth() == 0 || parent.getHeight() == 0) return;
        place(prefs.getFloat("x", .86f) * Math.max(0, parent.getWidth()-iconSize),
              prefs.getFloat("y", .2f) * Math.max(0, parent.getHeight()-iconSize));
    }

    private void place(float x, float y) {
        icon.setTranslationX(Math.max(0, Math.min(parent.getWidth()-iconSize, x)));
        icon.setTranslationY(Math.max(0, Math.min(parent.getHeight()-iconSize, y)));
    }

    void resume() {
        resumed = true;
        handler.removeCallbacks(refresh);
        refresh();
    }

    void pause() {
        resumed = false;
        handler.removeCallbacks(refresh);
        clearTap();
        handler.removeCallbacks(holdReady);
        pressed = false;
        dragReady = false;
        stopVoice();
        if (dialog != null) dialog.dismiss();
        dragging = false;
        icon.setVisibility(View.INVISIBLE);
    }

    private void refresh() {
        if (!resumed) return;
        boolean enabled = speechEnabled();
        speechInput.setEnabled(enabled);
        if (!enabled) {
            preloadRequested = false;
            clearTap();
            handler.removeCallbacks(holdReady);
            pressed = dragReady = dragging = false;
            icon.clearAnimation();
            icon.setVisibility(View.INVISIBLE);
            if (dialog != null) dialog.dismiss();
            handler.postDelayed(refresh, 250);
            return;
        }
        int areaState = displayState();
        boolean inHub = areaState == 1;
        if (inHub && !preloadRequested) {
            preloadRequested = true;
            speechInput.preload();
        }
        boolean show = inHub;
        icon.setVisibility(show ? View.VISIBLE : View.INVISIBLE);
        if (show && parent.indexOfChild(icon) != parent.getChildCount() - 1)
            parent.bringChildToFront(icon);
        if (lastShown == null || lastShown != show) {
            lastShown = show;
            if (show) {
                icon.requestLayout();
                icon.invalidate();
                parent.invalidate();
            }
            note("chat icon " + (show ? "shown" : "hidden") + " state=" + areaState);
        }
        if (!show) {
            handler.removeCallbacks(holdReady);
            pressed = dragReady = dragging = false;
            clearTap();
            stopVoice();
            if (dialog != null) dialog.dismiss();
        }
        handler.postDelayed(refresh, 250);
    }

    private void clearTap() {
        lastTap = 0;
    }

    private boolean touch(MotionEvent event) {
        switch (event.getActionMasked()) {
        case MotionEvent.ACTION_DOWN:
            downRawX = event.getRawX();
            downRawY = event.getRawY();
            originX = icon.getTranslationX();
            originY = icon.getTranslationY();
            pressedAt = SystemClock.uptimeMillis();
            pressed = true;
            dragReady = false;
            dragging = false;
            handler.removeCallbacks(holdReady);
            handler.postDelayed(holdReady, HOLD_MS);
            note("touch down at " + downRawX + "," + downRawY);
            return true;
        case MotionEvent.ACTION_MOVE:
            if (dragReady || SystemClock.uptimeMillis()-pressedAt >= HOLD_MS) {
                if (!dragReady) {
                    dragReady = true;
                    clearTap();
                    vibrateForDrag();
                }
                dragging = true;
                clearTap();
                place(originX + event.getRawX() - downRawX,
                      originY + event.getRawY() - downRawY);
                icon.setVisibility(View.VISIBLE);
                icon.bringToFront();
                icon.invalidate();
                parent.invalidate();
            }
            return true;
        case MotionEvent.ACTION_UP:
        case MotionEvent.ACTION_CANCEL:
            handler.removeCallbacks(holdReady);
            pressed = false;
            if (dragReady || dragging) {
                note("touch drag ended at " + icon.getTranslationX() + "," + icon.getTranslationY());
                dragging = false;
                dragReady = false;
                float x = icon.getTranslationX()/Math.max(1, parent.getWidth()-iconSize);
                float y = icon.getTranslationY()/Math.max(1, parent.getHeight()-iconSize);
                prefs.edit().putFloat("x", x).putFloat("y", y).apply();
                icon.setVisibility(View.VISIBLE);
                icon.bringToFront();
                handler.removeCallbacks(refresh);
                refresh();
            } else if (event.getActionMasked() == MotionEvent.ACTION_UP &&
                       SystemClock.uptimeMillis()-pressedAt < HOLD_MS &&
                       Math.hypot(event.getRawX()-downRawX,event.getRawY()-downRawY) < 24) {
                long now = SystemClock.uptimeMillis();
                if (lastTap != 0 && now - lastTap <= DOUBLE_TAP_MS) {
                    clearTap();
                    openTyping();
                } else {
                    startVoice();
                    lastTap = now;
                }
            }
            return true;
        default:
            return true;
        }
    }

    private void openTyping() {
        stopVoice();
        if (!available() || dialog != null) return;
        EditText field = new EditText(activity);
        field.setSingleLine(true);
        field.setHint("输入聊天消息");
        field.setImeOptions(android.view.inputmethod.EditorInfo.IME_ACTION_SEND
                | android.view.inputmethod.EditorInfo.IME_FLAG_NO_FULLSCREEN
                | android.view.inputmethod.EditorInfo.IME_FLAG_NO_EXTRACT_UI);
        Runnable submitText = () -> { if (send(field.getText().toString())) dialog.dismiss(); };
        dialog = new com.mhgu.xth.HunterUi.Builder(activity).setTitle("集会所聊天").setView(field)
                .setNegativeButton("取消", null).setPositiveButton("发送", null).create();
        dialog.setOnDismissListener(d -> dialog = null);
        dialog.show();
        android.view.Window window = dialog.getWindow();
        field.setTextColor(0xfff8ecd1);
        field.setHintTextColor(0xffceb996);
        window.clearFlags(WindowManager.LayoutParams.FLAG_DIM_BEHIND);
        WindowManager.LayoutParams attributes = window.getAttributes();
        attributes.alpha = 0.72f;
        window.setAttributes(attributes);
        window.setGravity(android.view.Gravity.TOP | android.view.Gravity.RIGHT);
        window.setLayout(Math.max(1, activity.getWindow().getDecorView().getWidth() / 2),
                WindowManager.LayoutParams.WRAP_CONTENT);
        dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v -> submitText.run());
        field.setOnEditorActionListener((v, action, event) -> {
            if (action != android.view.inputmethod.EditorInfo.IME_ACTION_SEND) return false;
            submitText.run();
            return true;
        });
        field.requestFocus();
        window.setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_STATE_ALWAYS_VISIBLE
                | WindowManager.LayoutParams.SOFT_INPUT_ADJUST_NOTHING);
    }

    void permissionResult(boolean granted) {
        if (!waitingPermission) return;
        waitingPermission = false;
        if (granted && resumed) startVoice();
        else if (!granted) toast("需要麦克风权限才能语音输入");
    }

    private void startVoice() {
        clearTap();
        note("built-in offline speech requested");
        if (!speechInput.hasModelPackage()) {
            toast("请到网盘下载语音转文本模型");
            return;
        }
        if (!resumed || !available() || dialog != null) {
            toast("当前场景暂不可语音聊天");
            return;
        }
        if (speechInput.isRunning()) {
            toast("正在识别上一条语音");
            return;
        }
        if (activity.checkSelfPermission(Manifest.permission.RECORD_AUDIO)
                != android.content.pm.PackageManager.PERMISSION_GRANTED) {
            waitingPermission = true;
            activity.requestPermissions(new String[]{Manifest.permission.RECORD_AUDIO}, MIC_REQUEST);
            return;
        }
        AlphaAnimation blink = new AlphaAnimation(1f, .28f);
        blink.setDuration(320);
        blink.setRepeatMode(AlphaAnimation.REVERSE);
        blink.setRepeatCount(AlphaAnimation.INFINITE);
        icon.startAnimation(blink);
        speechInput.start(new OfflineSpeechInput.Listener() {
            @Override public void onReady() {
                note("offline microphone capture started");

            }

            @Override public void onResult(String text) {
                icon.clearAnimation();
                if (text == null || text.trim().isEmpty() || text.trim().matches("[（(\\[【][^）)\\]】]*[）)\\]】]")) {
                    note("offline recognizer returned no text");
                    toast("没有识别到语音，请重试");
                    return;
                }
                note("offline recognition chars=" + text.length());
                send(text);
            }

            @Override public void onFailure(String reason) {
                icon.clearAnimation();
                note("offline speech failed: " + reason);
                toast("内置语音识别失败，请重试");
            }
        });
    }

    private void stopVoice() {
        speechInput.stop();
        icon.clearAnimation();
    }

    void close() {
        speechInput.close();
    }

    private boolean send(String input) {
        String text = input.trim();
        if (text.isEmpty()) return false;
        byte[] bytes = text.getBytes(StandardCharsets.UTF_8);
        if (bytes.length >= 512) {
            toast("消息太长，请缩短后发送");
            return false;
        }
        if (submit(bytes)) {
            note("message queued chars=" + text.length());
            return true;
        }
        note("native chat queue rejected message");
        toast("聊天暂不可用，请稍后重试");
        return false;
    }

    private void toast(String message) {
        Toast.makeText(activity, message, Toast.LENGTH_SHORT).show();
    }
}
