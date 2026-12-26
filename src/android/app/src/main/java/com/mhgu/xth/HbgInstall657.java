package com.mhgu.xth;

import android.content.Context;
import android.content.pm.PackageInfo;
import android.util.Log;
import java.io.File;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.StandardCopyOption;

/** Native code consumes this installation identity after configuration is loaded. */
final class HbgInstall657 {
    static void prepare(Context context, File home) {
        try {
            PackageInfo info=context.getPackageManager().getPackageInfo(context.getPackageName(),0);
            String token="Xth-0.2.8/"+info.getLongVersionCode()+"/"+info.firstInstallTime+"/"+info.lastUpdateTime;
            writeToken(home.toPath(),token);
        } catch(Exception error) {
            Log.w("Xth","HBG installation identity could not be saved",error);
        }
    }
    static void writeToken(Path home,String token) throws IOException {
        Path directory=home.resolve("touch_layouts");
        Files.createDirectories(directory);
        Path path=directory.resolve("xth657.install");
        byte[] bytes=token.getBytes(StandardCharsets.UTF_8);
        if(Files.isRegularFile(path) && java.util.Arrays.equals(Files.readAllBytes(path),bytes))return;
        Path staged=directory.resolve("xth657.install.pending");
        Files.write(staged,bytes);
        Files.move(staged,path,StandardCopyOption.ATOMIC_MOVE,StandardCopyOption.REPLACE_EXISTING);
    }
}
