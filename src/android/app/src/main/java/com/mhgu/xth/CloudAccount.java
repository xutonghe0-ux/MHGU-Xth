package com.mhgu.xth;

import android.content.Context;
import android.content.SharedPreferences;
import android.util.AtomicFile;
import java.io.DataInputStream;
import java.io.DataOutputStream;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;

/** Synchronously persisted private credentials, never exported with game files or logs. */
final class CloudAccount {
    private static final int MAGIC = 0x434c4431;

    static SharedPreferences prefs(Context context) {
        return context.getSharedPreferences("mhgu-cloud", Context.MODE_PRIVATE);
    }

    private static AtomicFile file(Context context) {
        return new AtomicFile(new File(context.getFilesDir(), "cloud-account.bin"));
    }

    static synchronized String[] load(Context context) {
        AtomicFile account = file(context);
        try (DataInputStream in = new DataInputStream(account.openRead())) {
            if (in.readInt() == MAGIC) {
                String user = in.readUTF(), password = in.readUTF();
                if (!user.isEmpty() && !password.isEmpty()) return new String[] {user, password};
            }
        } catch (IOException ignored) { /* Migrate previously saved preferences below. */ }
        SharedPreferences p = prefs(context);
        String user = p.getString("user", ""), password = p.getString("password", "");
        if (user.isEmpty() || password.isEmpty()) return null;
        enableSavePrompt(context, user, password);
        return new String[] {user, password};
    }

    static synchronized boolean enableSavePrompt(Context context, String user, String password) {
        user = user.trim();
        // Lifecycle callbacks with empty/unfinished fields must not erase a saved account.
        if (user.isEmpty() || password.isEmpty()) return false;
        AtomicFile account = file(context);
        FileOutputStream stream = null;
        try {
            stream = account.startWrite();
            DataOutputStream out = new DataOutputStream(stream);
            out.writeInt(MAGIC);
            out.writeUTF(user);
            out.writeUTF(password);
            out.flush();
            account.finishWrite(stream);
        } catch (IOException error) {
            if (stream != null) account.failWrite(stream);
            return false;
        }
        // Compatibility mirror; the atomic private file remains authoritative.
        prefs(context).edit().putString("user", user).putString("password", password).commit();
        return true;
    }

    static synchronized void authenticated(Context context, String user, String password) {
        String[] saved = load(context);
        // A stale network completion must not overwrite an account changed meanwhile.
        if (saved != null && saved[0].equals(user) && saved[1].equals(password))
            enableSavePrompt(context, user, password);
    }

    static String[] authenticated(Context context) {
        // Saved credentials are sufficient; restarting never requires another login/test.
        return load(context);
    }
}
