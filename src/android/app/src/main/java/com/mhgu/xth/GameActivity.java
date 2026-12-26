package com.mhgu.xth;

import android.Manifest;
import android.app.Dialog;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.ColorDrawable;
import android.os.Build;
import android.os.Bundle;
import android.os.Process;
import android.util.Log;
import android.util.TypedValue;
import android.view.Display;
import android.view.Gravity;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.View;
import android.view.Window;
import android.view.WindowManager;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.TextView;
import android.widget.Toast;

import org.libsdl.app.SDLActivity;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.io.OutputStream;
import java.util.Arrays;

/**
 * MHGU: la actividad de SDL que arranca el runtime (libmain.so, SDL_main en runtime/main.c).
 *
 * Los archivos del jugador van en la carpeta externa de la app (Android/data/com.mhgu.xth/files), o en la que el
 * jugador elija en Opciones del menú (FilesFolderActivity: ajustes, partida, mods, trucos, capturas y log.txt):
 *   data/exefs, data/romfs  la copia propia del juego, si no se eligió otra carpeta (GameFolderActivity); no se mueve
 *   mods/, cheats/          como en PC
 *   mhgurecomp.ini, log.txt, cache/, MHGURecomp/save/
 */
public class GameActivity extends SDLActivity {
    private static final int LOSSLESS_REQUEST=6441;
    private static native int nativeValidateLossless(String path);
    private static native void nativeLosslessImported();
    private boolean losslessImportPending;
    public void openLosslessImport() {
        runOnUiThread(() -> {
            if(losslessImportPending)return;
            Intent pick=new Intent(Intent.ACTION_OPEN_DOCUMENT).setType("*/*").addCategory(Intent.CATEGORY_OPENABLE);
            try {losslessImportPending=true;startActivityForResult(pick,LOSSLESS_REQUEST);}
            catch(RuntimeException e) {losslessImportPending=false;Toast.makeText(this,"无法打开文件选择器",Toast.LENGTH_LONG).show();}
        });
    }
    private void losslessResult(int result,Intent data) {
        if(result!=RESULT_OK||data==null||data.getData()==null){losslessImportPending=false;return;}
        android.net.Uri uri=data.getData();
        new Thread(() -> {
            File tmp=new File(getFilesDir(),"Lossless.dll.import");
            String message;
            try {
                try(InputStream in=getContentResolver().openInputStream(uri);FileOutputStream out=new FileOutputStream(tmp)) {
                    if(in==null)throw new java.io.IOException("open file");
                    byte[] b=new byte[65536];int n;long total=0;
                    while((n=in.read(b))!=-1) {total+=n;if(total>64L*1024*1024)throw new java.io.IOException("file too large");out.write(b,0,n);}
                    out.getFD().sync();
                }
                if(nativeValidateLossless(tmp.getAbsolutePath())!=0)throw new java.io.IOException("unsupported shader resources");
                if(!tmp.renameTo(new File(getFilesDir(),"Lossless.dll")))throw new java.io.IOException("publish file");
                nativeLosslessImported();message="Lossless.dll 导入成功，可开启 LSFG 插帧";
            }catch(Exception e){Log.w("Xth","Lossless import failed",e);message="导入失败，文件不兼容或无法读取，已保留原文件";}
            tmp.delete();final String m=message;runOnUiThread(() -> {losslessImportPending=false;Toast.makeText(this,m,Toast.LENGTH_LONG).show();});
        },"Xth-Lossless-import").start();
    }
    static View sdlView(){return mSurface;}
    static void hideFromAccessibility(Window w) {
        if (w != null) w.getDecorView().setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_NO_HIDE_DESCENDANTS);
    }
    private HubChat hubChat;
    private CloudSavePrompt cloudSavePrompt;
    private void unbufferedSticks() {
        if (Build.VERSION.SDK_INT < 30 || getWindow() == null) return;
        View v = getWindow().getDecorView();
        v.requestUnbufferedDispatch(InputDevice.SOURCE_CLASS_NONE);
        v.requestUnbufferedDispatch(InputDevice.SOURCE_CLASS_JOYSTICK);
    }

    private static final String TAG = "MHGU";
    public static final String EXTRA_LANGUAGE = "com.mhgu.xth.LANGUAGE";

    @Override
    protected String[] getLibraries() {
        return new String[] { "c++_shared", "SDL3", "mhguffmpeg", "main" };
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        RetiredPayload656.clean(this);
        prepareFiles();
        super.onCreate(savedInstanceState);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        if (Build.VERSION.SDK_INT >= 29)
            getWindow().getDecorView().addOnLayoutChangeListener((v,l,t,r,b,ol,ot,or,ob) -> {
                if ((rightEdgeWidth > 0 || leftEdgeWidth > 0) && (r-l != or-ol || b-t != ob-ot)) updateRightEdge();
            });
        cloudSavePrompt = new CloudSavePrompt(this);
        DualScreen.init(this);
        unbufferedSticks();
        pickRefreshRate();
    }

    @Override
    protected void onResume() {
        super.onResume();
        DualScreen.resumed(true);
        if (cloudSavePrompt != null) cloudSavePrompt.resume();
        if (mLayout != null && hubChat == null) hubChat = new HubChat(this, mLayout);
        if (hubChat != null) hubChat.resume();
        stopService(new Intent(this, OnlineSessionService.class));
        unbufferedSticks();
        pickRefreshRate();
    }

    @Override
    protected void onPause() {
        releaseVolume614();
        DualScreen.resumed(false);
        if (cloudSavePrompt != null) cloudSavePrompt.pause();
        if (hubChat != null) hubChat.pause();
        if (isMultiplayerActive()) {
            Intent service = new Intent(this, OnlineSessionService.class);
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) startForegroundService(service);
            else startService(service);
        }
        super.onPause();
    }

    @Override
    protected void onDestroy() {
        if (hubChat != null) hubChat.close();
        if (cloudSavePrompt != null) cloudSavePrompt.close();
        super.onDestroy();
    }

    private final boolean[] volumeHeld614 = new boolean[2];
    private static native boolean nativeVolume614(int index, boolean down);
    private static native boolean nativeVolumeEnabled616(int index);
    private void releaseVolume614() {
        for (int i=0;i<2;i++) if (volumeHeld614[i]) {
            nativeVolume614(i,false); volumeHeld614[i]=false;
        }
    }
    @Override public void onWindowFocusChanged(boolean focused) {
        if (!focused) releaseVolume614();
        super.onWindowFocusChanged(focused);
    }
    @Override public boolean dispatchKeyEvent(KeyEvent event) {
        int code=event.getKeyCode();
        int i=code==KeyEvent.KEYCODE_VOLUME_UP?0:code==KeyEvent.KEYCODE_VOLUME_DOWN?1:-1;
        if (i>=0) {
            if (event.getAction()==KeyEvent.ACTION_UP && volumeHeld614[i]) {
                nativeVolume614(i,false); volumeHeld614[i]=false; return true;
            }
            if (event.getAction()==KeyEvent.ACTION_DOWN) {
                if (volumeHeld614[i]) return true;
                if (event.getRepeatCount()==0 && nativeVolume614(i,true)) {
                    volumeHeld614[i]=true; return true;
                }
            }
            // Consume repeats and unmatched releases too, including after focus loss.
            // Only Off restores Android's volume behaviour.
            if (nativeVolumeEnabled616(i)) return true;
        }
        return super.dispatchKeyEvent(event);
    }

    @Override
    public boolean dispatchTouchEvent(MotionEvent event) {
        if (hubChat != null && hubChat.interceptActivityTouch(event)) return true;
        // Request individual moves for game swipes instead of a frame batch.
        if (event.getActionMasked() == MotionEvent.ACTION_DOWN
                && event.isFromSource(android.view.InputDevice.SOURCE_TOUCHSCREEN)) {
            getWindow().getDecorView().requestUnbufferedDispatch(event);
        }
        return super.dispatchTouchEvent(event);
    }

    @Override
    public void onRequestPermissionsResult(int request, String[] permissions, int[] results) {
        super.onRequestPermissionsResult(request, permissions, results);
        if (request == HubChat.MIC_REQUEST && hubChat != null)
            hubChat.permissionResult(results.length > 0 && results[0] == PackageManager.PERMISSION_GRANTED);
    }

    static boolean isMultiplayerActive() {
        try {
            return nativeIsMultiplayerActive();
        } catch (UnsatisfiedLinkError e) {
            return false;
        }
    }

    // Android limits gesture exclusions on each edge. Leave the corners available for Back.
    private int rightEdgeWidth, leftEdgeWidth;
    public void setRightEdgeInput(int percent) {
        if (Build.VERSION.SDK_INT < 29) return;
        runOnUiThread(() -> {
            rightEdgeWidth = percent & 65535; leftEdgeWidth = percent >>> 16;
            updateRightEdge();
        });
    }

    private void updateRightEdge() {
        if (Build.VERSION.SDK_INT < 29 || isFinishing() || isDestroyed()) return;
        android.view.View root = getWindow().getDecorView();
        int width = root.getWidth(), height = root.getHeight();
        if ((rightEdgeWidth <= 0 && leftEdgeWidth <= 0) || width <= 0 || height <= 0) {
            root.setSystemGestureExclusionRects(java.util.Collections.emptyList());
            return;
        }
        int half = Math.min(Math.round(height * .4f), Math.round(100 * getResources().getDisplayMetrics().density));
        java.util.ArrayList<android.graphics.Rect> zones = new java.util.ArrayList<>();
        int top=height/2-half, bottom=height/2+half;
        if(rightEdgeWidth>0) zones.add(new android.graphics.Rect(width-Math.min(width/2,Math.round(height*rightEdgeWidth/100f)),top,width,bottom));
        if(leftEdgeWidth>0) zones.add(new android.graphics.Rect(0,top,Math.min(width/2,Math.round(height*leftEdgeWidth/100f)),bottom));
        root.setSystemGestureExclusionRects(zones);
    }

    private static native boolean nativeIsMultiplayerActive();
    static native byte[] nativeCloudSaveSnapshot();

    // Invoked only after a successful system + system_backup save transaction.
    public static void onGameSaveCompleted() {
        SDLActivity current = mSingleton;
        if (!(current instanceof GameActivity)) return;
        GameActivity game = (GameActivity) current;
        game.runOnUiThread(() -> {
            if (game.cloudSavePrompt != null) game.cloudSavePrompt.saved();
        });
    }



    private static final int TOUCH_ICON_REQUEST = 0x5449;
    private boolean touchIconPending;
    private static native void nativeTouchIconResult(int status, String hash);

    private static final int TOUCH_LAYOUT_EXPORT_REQUEST = 0x544a;
    private static final int TOUCH_LAYOUT_IMPORT_REQUEST = 0x544b;
    private boolean touchLayoutPending;
    private static native byte[] nativeExportTouchLayout();
    private static native void nativeTouchLayoutResult(int status, byte[] data);

    public static void exportTouchLayout(int language) {
        SDLActivity activity = mSingleton;
        if (!(activity instanceof GameActivity)) return;
        GameActivity game = (GameActivity) activity;
        game.runOnUiThread(() -> game.chooseTouchLayoutFile(true));
    }

    public static void importTouchLayout(int language) {
        SDLActivity activity = mSingleton;
        if (!(activity instanceof GameActivity)) return;
        GameActivity game = (GameActivity) activity;
        game.runOnUiThread(() -> game.chooseTouchLayoutFile(false));
    }

    private void chooseTouchLayoutFile(boolean exporting) {
        if (touchLayoutPending) return;
        Intent pick = new Intent(exporting ? Intent.ACTION_CREATE_DOCUMENT : Intent.ACTION_OPEN_DOCUMENT);
        pick.addCategory(Intent.CATEGORY_OPENABLE);
        pick.setType("text/plain");
        if (exporting) pick.putExtra(Intent.EXTRA_TITLE, "MHGU-按键配置.txt");
        pick.addFlags(exporting ? Intent.FLAG_GRANT_WRITE_URI_PERMISSION : Intent.FLAG_GRANT_READ_URI_PERMISSION);
        touchLayoutPending = true;
        try {
            startActivityForResult(pick, exporting ? TOUCH_LAYOUT_EXPORT_REQUEST : TOUCH_LAYOUT_IMPORT_REQUEST);
        } catch (RuntimeException e) {
            touchLayoutPending = false;
            Log.w(TAG, "touch layout picker unavailable", e);
            nativeTouchLayoutResult(-2, null);
        }
    }

    public static void chooseTouchIcon(int language) {
        SDLActivity activity = mSingleton;
        if (!(activity instanceof GameActivity)) {
            nativeTouchIconResult(-2, null);
            return;
        }
        GameActivity game = (GameActivity) activity;
        game.runOnUiThread(() -> {
            if (game.touchIconPending) return;
            Intent pick = new Intent(Intent.ACTION_OPEN_DOCUMENT);
            pick.addCategory(Intent.CATEGORY_OPENABLE);
            pick.setType("image/*");
            pick.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);
            game.touchIconPending = true;
            try {
                game.startActivityForResult(pick, TOUCH_ICON_REQUEST);
            } catch (RuntimeException e) {
                game.touchIconPending = false;
                Log.w(TAG, "touch icon picker unavailable", e);
                nativeTouchIconResult(-2, null);
            }
        });
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        if(requestCode==LOSSLESS_REQUEST){losslessResult(resultCode,data);return;}
        if (requestCode == TOUCH_LAYOUT_EXPORT_REQUEST || requestCode == TOUCH_LAYOUT_IMPORT_REQUEST) {
            if (!touchLayoutPending) return;
            touchLayoutPending = false;
            if (resultCode != RESULT_OK || data == null || data.getData() == null) {
                nativeTouchLayoutResult(-1, null);
                return;
            }
            if (requestCode == TOUCH_LAYOUT_EXPORT_REQUEST) {
                byte[] bytes = nativeExportTouchLayout();
                if (bytes == null || bytes.length == 0) {
                    nativeTouchLayoutResult(-2, null);
                    return;
                }
                try (OutputStream output = getContentResolver().openOutputStream(data.getData(), "wt")) {
                    if (output == null) throw new java.io.IOException("Could not open the selected file");
                    output.write(bytes);
                    output.flush();
                    nativeTouchLayoutResult(2, null);
                    Toast.makeText(this, "按键配置已导出", Toast.LENGTH_SHORT).show();
                } catch (Exception e) {
                    Log.w(TAG, "touch layout export failed", e);
                    nativeTouchLayoutResult(-2, null);
                }
            } else {
                try (InputStream input = getContentResolver().openInputStream(data.getData());
                     ByteArrayOutputStream output = new ByteArrayOutputStream()) {
                    if (input == null) throw new java.io.IOException("Could not open the selected file");
                    byte[] buffer = new byte[8192];
                    int count;
                    while ((count = input.read(buffer)) != -1) {
                        if (output.size() + count > 65536) throw new java.io.IOException("Layout file is too large");
                        output.write(buffer, 0, count);
                    }
                    nativeTouchLayoutResult(1, output.toByteArray());
                } catch (Exception e) {
                    Log.w(TAG, "touch layout import read failed", e);
                    nativeTouchLayoutResult(-2, null);
                }
            }
            return;
        }
        if (requestCode != TOUCH_ICON_REQUEST) {
            super.onActivityResult(requestCode, resultCode, data);
            return;
        }
        if (!touchIconPending) return;
        if (resultCode != RESULT_OK || data == null || data.getData() == null) {
            touchIconPending = false;
            nativeTouchIconResult(-1, null);
            return;
        }
        android.net.Uri image = data.getData();
        File root = FilesFolder.get(this);
        new Thread(() -> {
            String hash = null;
            try {
                hash = TouchIconImport.importImage(getContentResolver(), image, root);
            } catch (Exception | OutOfMemoryError e) {
                Log.w(TAG, "touch icon import failed", e);
            }
            final String imported = hash;
            runOnUiThread(() -> {
                touchIconPending = false;
                nativeTouchIconResult(imported == null ? -2 : 1, imported);
            });
        }, "touch-icon-import").start();
    }

    /**
     * "Guardar y reiniciar" del menú de opciones (runtime/ui.c restart_application, por JNI desde el hilo de SDL):
     * PhoenixActivity, en su propio proceso, espera a que este termine (el código nativo hace exit(0) al volver de acá,
     * y su atexit guarda la caché de pipelines) y lanza la app de nuevo. Si no se puede, una excepción: el menú dice
     * entonces que el reinicio falló y el juego sigue.
     */
    public static void restartApp() {
        SDLActivity activity = mSingleton;
        if (activity == null) throw new IllegalStateException("restartApp: no activity");
        Intent intent = new Intent(activity, PhoenixActivity.class);
        intent.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
        intent.putExtra(PhoenixActivity.EXTRA_PID, Process.myPid());
        activity.startActivity(intent);
        Log.i(TAG, "restart: PhoenixActivity, pid " + Process.myPid());
    }

    /** Los carteles del programa (SDL_ShowMessageBox) con los colores de las ventanas del juego. */
    @Override
    protected void messageboxCreateAndShow(Bundle args) {
        final int wine = Color.rgb(64, 55, 44), cream = Color.rgb(248, 236, 209), gold = Color.rgb(255, 223, 129);
        final int bronze = Color.rgb(28, 23, 19), edge = Color.rgb(235, 201, 118);
        final Dialog dialog = new Dialog(this);
        dialog.requestWindowFeature(Window.FEATURE_NO_TITLE);
        dialog.setCancelable(false);
        dialog.setOnDismissListener(d -> {
            synchronized (messageboxSelection) {
                messageboxSelection.notify();
            }
        });

        LinearLayout box = new LinearLayout(this);
        box.setOrientation(LinearLayout.VERTICAL);
        box.setPadding(dp(24), dp(16), dp(24), dp(18));
        box.setBackground(HunterUi.plate(this, wine, true));

        TextView title = new TextView(this);
        title.setText(args.getString("title"));
        title.setTextColor(gold);
        title.setTextSize(TypedValue.COMPLEX_UNIT_SP, 19);
        title.setTypeface(Typeface.DEFAULT_BOLD);
        title.setGravity(Gravity.CENTER);
        box.addView(title);
        View rule = new View(this);
        rule.setBackgroundColor(edge);
        LinearLayout.LayoutParams ruleSize = new LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, dp(1));
        ruleSize.setMargins(0, dp(10), 0, dp(14));
        box.addView(rule, ruleSize);
        TextView message = new TextView(this);
        message.setText(args.getString("message"));
        message.setTextColor(cream);
        message.setTextSize(TypedValue.COMPLEX_UNIT_SP, 15);
        message.setGravity(Gravity.CENTER);
        box.addView(message);

        LinearLayout row = new LinearLayout(this);
        row.setGravity(Gravity.CENTER);
        row.setPadding(0, dp(16), 0, 0);
        int[] ids = args.getIntArray("buttonIds");
        String[] texts = args.getStringArray("buttonTexts");
        Button first = null;
        for (int i = 0; i < texts.length; i++) {
            final int id = ids[i];
            Button button = new Button(this);
            button.setText(texts[i]);
            button.setAllCaps(false);
            button.setTextColor(cream);
            button.setBackground(HunterUi.plate(this, bronze, false));
            button.setOnClickListener(v -> {
                messageboxSelection[0] = id;
                dialog.dismiss();
            });
            LinearLayout.LayoutParams size = new LinearLayout.LayoutParams(dp(120), dp(44));
            size.setMargins(dp(6), 0, dp(6), 0);
            row.addView(button, size);
            if (first == null) first = button;
        }
        box.addView(row);
        final Button main = first;
        dialog.setOnKeyListener((d, key, event) -> {  // (un joystick: A o B)
            if (main == null || (key != KeyEvent.KEYCODE_BUTTON_A && key != KeyEvent.KEYCODE_BUTTON_B
                    && key != KeyEvent.KEYCODE_ENTER && key != KeyEvent.KEYCODE_ESCAPE)) return false;
            if (event.getAction() == KeyEvent.ACTION_UP) main.performClick();
            return true;
        });
        dialog.setContentView(box);
        Window window = dialog.getWindow();
        if (window != null) {
            window.setBackgroundDrawable(new ColorDrawable(Color.TRANSPARENT));
            window.setLayout((int) (getResources().getDisplayMetrics().widthPixels * .52f), WindowManager.LayoutParams.WRAP_CONTENT);
        }
        dialog.show();
    }

    private int dp(int v) {
        return (int) TypedValue.applyDimension(TypedValue.COMPLEX_UNIT_DIP, v, getResources().getDisplayMetrics());
    }

    /** Ajustes -> Licencias (runtime/ui.c show_licenses, por JNI desde el hilo de SDL). */
    public static void showLicenses(int language) {
        SDLActivity activity = mSingleton;
        if (activity != null) activity.startActivity(new Intent(activity, LicensesActivity.class).putExtra(EXTRA_LANGUAGE, language));
    }

    public static void showChangelog(int language) {
        SDLActivity activity = mSingleton;
        if (activity != null) activity.startActivity(new Intent(activity, LicensesActivity.class)
                .putExtra(EXTRA_LANGUAGE, language).putExtra(LicensesActivity.EXTRA_CHANGELOG, true));
    }

    /** Ajustes -> Importar partida. */
    public static void showSaveImport(int language) {
        SDLActivity activity = mSingleton;
        if (activity != null) activity.startActivity(new Intent(activity, SaveImportActivity.class).putExtra(EXTRA_LANGUAGE, language));
    }

    /** Ajustes -> Exportar partida. */
    /** Ajustes -> Gráficos -> Driver de GPU. */
    public static void showDrivers(int language) {
        SDLActivity activity = mSingleton;
        if (activity != null) activity.startActivity(new Intent(activity, DriverActivity.class).putExtra(EXTRA_LANGUAGE, language));
    }

    /** Ajustes -> Trucos / Mods: el importador (ImportActivity). */
    public static void importCheats(int language) { startImport(ImportActivity.CHEATS, language); }
    public static void importMod(int language) { startImport(ImportActivity.MOD, language); }
    public static void importDlc(int language) { startImport(ImportActivity.DLC, language); }
    private static void startImport(int kind, int language) {
        SDLActivity activity = mSingleton;
        if (activity != null) activity.startActivity(new Intent(activity, ImportActivity.class)
                .putExtra(ImportActivity.KIND, kind).putExtra(EXTRA_LANGUAGE, language));
    }

    public static void showSaveExport(int language) {
        SDLActivity activity = mSingleton;
        if (activity != null) activity.startActivity(new Intent(activity, SaveExportActivity.class).putExtra(EXTRA_LANGUAGE, language));
    }

    /** Ajustes -> Compartir registro. */
    public static void showShareLog(int language) {
        SDLActivity activity = mSingleton;
        if (activity != null) activity.startActivity(new Intent(activity, LogShareActivity.class).putExtra(EXTRA_LANGUAGE, language));
    }

    /** El juego se cierra por un error (runtime/platform/android.c): la pantalla para compartir el registro, en su proceso. */
    public static void crashReport(int language) {
        SDLActivity activity = mSingleton;
        if (activity == null) throw new IllegalStateException("crashReport: no activity");
        Intent intent = new Intent(activity, LogShareActivity.class);
        intent.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
        intent.putExtra(LogShareActivity.EXTRA_CRASH, true);
        intent.putExtra(EXTRA_LANGUAGE, language);
        activity.startActivity(intent);
    }

    /** LAN (runtime/net/ldn.c): sin este permiso, muchos teléfonos descartan por Wi-Fi los paquetes de búsqueda de sala. */
    public static void lanSearch(boolean on) {
        SDLActivity activity = mSingleton;
        if (activity == null) return;
        try {
            synchronized (GameActivity.class) {
                if (lanLock == null) {
                    android.net.wifi.WifiManager wifi = (android.net.wifi.WifiManager) activity.getApplicationContext().getSystemService(WIFI_SERVICE);
                    if (wifi == null) return;
                    lanLock = wifi.createMulticastLock("mhgu-lan");
                    lanLock.setReferenceCounted(false);
                }
                if (on) lanLock.acquire();
                else if (lanLock.isHeld()) lanLock.release();
                Log.i(TAG, "LAN: Wi-Fi broadcasts " + (on ? "on" : "off"));
            }
        } catch (RuntimeException e) {
            Log.w(TAG, "LAN: " + e);
        }
    }
    private static android.net.wifi.WifiManager.MulticastLock lanLock;

    /** Ajustes -> Opciones del menú: la carpeta de archivos de la app (runtime/ui.c chooseFilesFolder). */
    public static void chooseFilesFolder(int language) {
        SDLActivity activity = mSingleton;
        if (activity != null) activity.startActivity(new Intent(activity, FilesFolderActivity.class)
                .putExtra(GameActivity.EXTRA_LANGUAGE, language));
    }

    /** Ajustes -> Opciones del menú: volver a la carpeta propia de la app (runtime/ui.c useAppFilesFolder). */
    public static void useAppFilesFolder(int language) {
        SDLActivity activity = mSingleton;
        if (activity != null) activity.startActivity(new Intent(activity, FilesFolderActivity.class)
                .putExtra(FilesFolderActivity.EXTRA_MODE, FilesFolderActivity.MODE_BACK)
                .putExtra(GameActivity.EXTRA_LANGUAGE, language));
    }

    /** Ajustes -> Carpeta del juego. */
    public static void showGameFolder(int language) {
        SDLActivity activity = mSingleton;
        if (activity != null) {
            Intent intent = new Intent(activity, GameFolderActivity.class);
            intent.putExtra(GameFolderActivity.EXTRA_CHANGE, true);
            intent.putExtra(EXTRA_LANGUAGE, language);
            activity.startActivity(intent);
        }
    }

    private static volatile float frameCap;  // (el límite de FPS de los ajustes; 0: aún no se sabe, o sin límite)

    /** El límite de FPS cambió (runtime/ui.c): la pantalla lo sigue. */
    public static void setFrameCap(float fps) {
        frameCap = fps;
        SDLActivity activity = mSingleton;
        if (activity instanceof GameActivity) activity.runOnUiThread(((GameActivity) activity)::pickRefreshRate);
    }

    /**
     * La tasa de refresco más baja que alcanza para el límite de FPS, nunca menos de 60: una pantalla a 120 Hz con el juego
     * a 60 gasta batería y calienta el teléfono sin mostrar nada más. Sin límite conocido, la más alta.
     */
    private static native void nativeScreenRefresh(float hz);
    private void reportScreenRefresh() {
        if(isFinishing() || isDestroyed())return;
        try {
            Display d=Build.VERSION.SDK_INT>=30 ? getDisplay() : getWindowManager().getDefaultDisplay();
            if(d!=null)nativeScreenRefresh(d.getMode().getRefreshRate());
        } catch(Exception e) {Log.w("Xth","display refresh unavailable",e);}
    }
    private void pickRefreshRate() {
        try {
            Display display = Build.VERSION.SDK_INT >= 30 ? getDisplay() : getWindowManager().getDefaultDisplay();
            if (display == null) return;
            Display.Mode current = display.getMode(), best = null, fastest = current;
            float want = frameCap > 0 ? Math.max(frameCap, 60) - .5f : Float.MAX_VALUE;
            for (Display.Mode m : display.getSupportedModes()) {
                if (m.getPhysicalWidth() != current.getPhysicalWidth() || m.getPhysicalHeight() != current.getPhysicalHeight()) continue;
                if (m.getRefreshRate() > fastest.getRefreshRate()) fastest = m;
                if (m.getRefreshRate() >= want && (best == null || m.getRefreshRate() < best.getRefreshRate())) best = m;
            }
            if (best == null) best = fastest;
            WindowManager.LayoutParams lp = getWindow().getAttributes();
            lp.preferredDisplayModeId = best.getModeId();
            lp.preferredRefreshRate = best.getRefreshRate();
            getWindow().setAttributes(lp);
            if(Build.VERSION.SDK_INT>=30 && mSurface!=null) {
                android.view.Surface surface=mSurface.getHolder().getSurface();
                if(surface!=null && surface.isValid())surface.setFrameRate(best.getRefreshRate(),android.view.Surface.FRAME_RATE_COMPATIBILITY_FIXED_SOURCE);
            }
            reportScreenRefresh();
            getWindow().getDecorView().postDelayed(this::reportScreenRefresh,300);
            getWindow().getDecorView().postDelayed(this::reportScreenRefresh,1000);
            Log.i("Xth", "display mode " + best.getPhysicalWidth() + "x" + best.getPhysicalHeight() + " @ " + best.getRefreshRate());
        } catch (Exception e) {
            Log.w(TAG, "refresh rate: " + e);
        }
    }

    /** Crea las carpetas del jugador y copia lo que el APK trae para ellas (la lista de pipelines). */
    public static void showCloud(int language) {
        GameActivity activity = (GameActivity) getContext();
        if (activity != null) activity.runOnUiThread(() -> activity.startActivity(new Intent(activity, CloudActivity.class).putExtra(EXTRA_LANGUAGE, language)));
    }

    private void prepareFiles() {
        SaveLayout.prepare(this);
        CloudCore.applyPending(this);
        SaveImportActivity.applyPending(this);  // (before the game: Ajustes -> Importar partida)
        File app = getExternalFilesDir(null);
        if (app == null) app = getFilesDir();
        new File(app, "data").mkdirs();  // (los archivos del juego: no se mueven con la carpeta de archivos)
        File home = FilesFolder.get(this);  // (la elegida por el jugador, o la propia de la app)
        HbgInstall657.prepare(this,home);
        // A factory reset includes launcher child-page credentials/preferences too.
        // Keep folder selection and save data; native consumes the same marker later.
        if (new File(home, ".format_pending").isFile()) {
            getSharedPreferences("hub_chat", MODE_PRIVATE).edit().clear().commit();
        }

        new File(home, "mods").mkdirs();
        File storageGame599 = ImportActivity.readGameFolder(app);
        if (storageGame599 == null) {
            boolean useAppData = new File(app, "data/exefs/main").canRead()
                    && !new File(home, "data/exefs/main").canRead();
            storageGame599 = new File(useAppData ? app : home, "data");
        }
        ModFiles.ensureStorage( new File(storageGame599, "mods").isDirectory()
                ? storageGame599 : home);
        new File(home, "cheats").mkdirs();
        copyAsset("pipelines.list", new File(home, "pipelines.list"));
        copyAsset("cjk.ttf", new File(home, "cjk.ttf"));
        // Public source edition does not distribute optional Forge binary assets.
        // los trucos opcionales del port (comer / beber más rápido): la primera vez, apagados (cheats/_off.txt: el
        // runtime enciende todo truco que encuentra salvo los listados ahí; la pestaña Trucos lo reescribe)
        // (una sola vez: si el jugador lo borra o lo renombra con '_', no vuelve)
        android.content.SharedPreferences prefs = getSharedPreferences("mhgu", MODE_PRIVATE);
        if (!prefs.getBoolean("cheats_eat_installed", false)) {
            File eat = new File(home, "cheats/comer_rapido.txt");
            if (copyAsset("cheats/comer_rapido.txt", eat)) {
                try (OutputStream o = new FileOutputStream(new File(home, "cheats/_off.txt"), true)) {
                    o.write(("\ncomer_rapido.txt\tComer rapido siempre (beber x1.7, carne x1.8)\n"
                            + "comer_rapido.txt\tBeber muy rapido (x2.5)\n").getBytes("UTF-8"));
                    prefs.edit().putBoolean("cheats_eat_installed", true).apply();
                } catch (Exception e) {
                    Log.w(TAG, "cheats/_off.txt: " + e);
                }
            }
        }
    }

    private void prepareForgeAssets() {
        // Built-in defaults live outside the player's mods; their RomFS files still take precedence.
        String root = "forge-v2.0.0/romfs/nativeNX/forge/";
        for (String name : new String[] {"config.ini", "fonts/Roboto-Medium.ttf",
                "shaders/imgui_vert.vsh", "shaders/imgui_frag.fsh", "shaders/compiled/imgui.fbin"}) {
            String asset = root + name;
            File target = new File(getFilesDir(), asset);
            target.getParentFile().mkdirs();
            copyAsset(asset, target);
        }
    }

    private boolean copyAsset(String name, File to) {  // (false: it could not be copied)
        try (InputStream in = getAssets().open(name)) {
            ByteArrayOutputStream data = new ByteArrayOutputStream();
            byte[] buf = new byte[1 << 16];
            int n;
            while ((n = in.read(buf)) > 0) data.write(buf, 0, n);
            byte[] want = data.toByteArray();
            if (to.exists() && to.length() == want.length) {  // (length alone cannot see same-size stale content)
                byte[] have = new byte[want.length];
                try (InputStream old = new FileInputStream(to)) {
                    int off = 0;
                    while (off < have.length && (n = old.read(have, off, have.length - off)) > 0) off += n;
                    if (off == have.length && Arrays.equals(have, want)) return true;
                }
            }
            try (OutputStream out = new FileOutputStream(to)) {
                out.write(want);
            }
            return true;
        } catch (Exception e) {
            Log.w(TAG, "asset " + name + ": " + e);
            return false;
        }
    }
}
