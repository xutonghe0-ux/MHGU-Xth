package com.mhgu.xth;

import android.app.Activity;
import android.content.Intent;
import android.content.ActivityNotFoundException;
import android.database.Cursor;
import android.net.Uri;
import android.provider.OpenableColumns;
import java.io.*;

/** An explicit external file selection; returned content stays under the provider's grant. */
final class MtFilePicker {
    static void open(Activity activity, int request) {
        Intent pick = new Intent(Intent.ACTION_GET_CONTENT);
        pick.setType("*/*");
        pick.addCategory(Intent.CATEGORY_OPENABLE);
        pick.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);
        pick.setPackage("bin.mt.plus");
        activity.startActivityForResult(pick, request);
    }
    static String name(Activity activity, Uri uri) throws IOException {
        String name = null;
        if ("content".equals(uri.getScheme())) {
            try (Cursor cursor = activity.getContentResolver().query(uri,
                    new String[]{OpenableColumns.DISPLAY_NAME}, null, null, null)) {
                if (cursor != null && cursor.moveToFirst()) name = cursor.getString(0);
            }
        } else if ("file".equals(uri.getScheme())) name = new File(uri.getPath()).getName();
        if (name == null || name.isEmpty() || name.equals(".") || name.equals("..") ||
                name.indexOf('/') >= 0 || name.indexOf('\\') >= 0 || name.indexOf(0) >= 0)
            throw new IOException("Invalid file name");
        return name;
    }
    static File stage(Activity activity, Uri uri, String name) throws IOException {
        File dir = new File(activity.getCacheDir(), "mt-import");
        if (!dir.isDirectory() && !dir.mkdirs()) throw new IOException("Cannot prepare import cache");
        File out = new File(dir, name);
        try (InputStream in = activity.getContentResolver().openInputStream(uri);
                OutputStream target = new FileOutputStream(out)) {
            if (in == null) throw new IOException("Cannot read selected file");
            byte[] buffer = new byte[65536];
            int count;
            while ((count = in.read(buffer)) != -1) target.write(buffer, 0, count);
        } catch (IOException | RuntimeException error) { out.delete(); throw error; }
        return out;
    }
}
