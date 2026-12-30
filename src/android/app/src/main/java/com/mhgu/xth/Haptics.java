package com.mhgu.xth;

import android.content.Context;
import android.media.AudioAttributes;
import android.os.Build;
import android.os.VibrationAttributes;
import android.os.VibrationEffect;
import android.os.Vibrator;
import android.os.VibratorManager;

import org.libsdl.app.SDLActivity;

/**
 * La vibración del teléfono (runtime/haptics.c, por JNI desde el hilo principal de SDL): un clic al tocar los botones
 * táctiles y la vibración del juego (rugidos, golpes) como pulsos que el código nativo renueva mientras dura.
 *
 * Uso "multimedia" (VibrationAttributes.USAGE_MEDIA en API 33+, que la documentación da para juegos; antes
 * AudioAttributes.USAGE_GAME), no "táctil": apagar la vibración al tocar la pantalla (Samsung: "Interacciones
 * táctiles") no la apaga, y la intensidad que manda es la de multimedia. El ahorro de batería de Android sí la apaga.
 *
 * Todo es barato y nada lanza excepciones: si algo falla, no vibra.
 */
public final class Haptics {
    private static Vibrator vibrator;           // null: no hay (o todavía no se buscó)
    private static boolean looked, amplitude;   // amplitude: el motor acepta una intensidad (1..255)
    private static VibrationAttributes vattrs;  // API 33+
    private static AudioAttributes aattrs;      // API 29..32
    static native int scaledAmplitude(int value);

    private Haptics() {}

    /** 0 sin vibrador, 1 solo encendido / apagado, 2 con control de intensidad (la primera llamada lo busca) */
    public static int caps() {
        try {
            return vibrator() == null ? 0 : amplitude ? 2 : 1;
        } catch (Throwable t) {
            return 0;
        }
    }

    /** el clic de una tecla: corto y seco */
    public static void tap() {
        try {
            rumble(scaledAmplitude(70), 5);
        } catch (Throwable t) {
            // (sin vibración)
        }
    }

    private static int scaled(int amplitude, int percent) {
        return Math.min(255, Math.max(1, (amplitude * percent + 50) / 100));
    }

    public static void tigrexRoar(int percent) {
        try {
            Vibrator v = vibrator();
            if (v == null) return;
            play(v, amplitude
                    ? VibrationEffect.createWaveform(new long[]{80,251,20,20,40,40}, new int[]{scaled(100, percent),0,scaled(50, percent),0,scaled(80, percent),scaled(110, percent)}, -1)
                    : VibrationEffect.createWaveform(new long[]{0,80,251,20,20,80}, -1));
        } catch (Throwable ignored) {}
    }

    public static void doubleStrike(int percent) {
        try {
            Vibrator v = vibrator();
            if (v == null) return;
            long[] timing = {0, 60, 412, 100};
            play(v, amplitude
                    ? VibrationEffect.createWaveform(timing, new int[]{0, scaled(200, percent), 0, scaled(255, percent)}, -1)
                    : VibrationEffect.createWaveform(timing, -1));
        } catch (Throwable ignored) {
            // Vibration may be unavailable while the activity is suspended.
        }
    }

    /** un pulso de ms milisegundos a esa intensidad (1..255; sin control de intensidad, la del teléfono) */
    public static void rumble(int amp, int ms) {
        try {
            Vibrator v = vibrator();
            if (v == null || ms <= 0) return;
            int scaled = amp;
            if (scaled == 0) return;
            int a = amplitude ? scaled : VibrationEffect.DEFAULT_AMPLITUDE;
            play(v, VibrationEffect.createOneShot(ms, a));
        } catch (Throwable t) {
            // (sin vibración)
        }
    }

    /** corta lo que esté vibrando */
    public static void stop() {
        try {
            Vibrator v = vibrator();
            if (v != null) v.cancel();
        } catch (Throwable t) {
            // (nada que cortar)
        }
    }

    @SuppressWarnings("deprecation")  // (vibrate con AudioAttributes: lo único que hay antes de API 33)
    private static void play(Vibrator v, VibrationEffect e) {
        if (vattrs != null && Build.VERSION.SDK_INT >= 33) v.vibrate(e, vattrs);
        else v.vibrate(e, aattrs);
    }

    @SuppressWarnings("deprecation")  // (VIBRATOR_SERVICE: lo único que hay antes de API 31)
    private static Vibrator vibrator() {
        if (looked) return vibrator;
        Context ctx = SDLActivity.getContext();
        if (ctx == null) return null;  // (todavía sin actividad: se busca en la próxima llamada)
        looked = true;
        try {
            Context app = ctx.getApplicationContext();  // (no retiene la actividad)
            if (app == null) app = ctx;
            Vibrator v;
            if (Build.VERSION.SDK_INT >= 31) {
                VibratorManager vm = (VibratorManager) app.getSystemService(Context.VIBRATOR_MANAGER_SERVICE);
                v = vm != null ? vm.getDefaultVibrator() : null;
            } else {
                v = (Vibrator) app.getSystemService(Context.VIBRATOR_SERVICE);
            }
            if (v == null || !v.hasVibrator()) return null;
            amplitude = v.hasAmplitudeControl();
            if (Build.VERSION.SDK_INT >= 33) {
                vattrs = VibrationAttributes.createForUsage(VibrationAttributes.USAGE_MEDIA);
            } else {
                aattrs = new AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_GAME)
                        .setContentType(AudioAttributes.CONTENT_TYPE_SONIFICATION).build();
            }

            vibrator = v;
        } catch (Throwable t) {
            vibrator = null;
        }
        return vibrator;
    }
}
