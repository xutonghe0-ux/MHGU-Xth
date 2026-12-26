package com.mhgu.xth;

import android.content.Context;
import android.util.Log;
import java.io.IOException;
import java.nio.file.FileVisitResult;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.SimpleFileVisitor;
import java.nio.file.attribute.BasicFileAttributes;

/** Retire only the former app-owned neural resource cache. Never follow links. */
final class RetiredPayload656 {
    static void clean(Context context) {
        final Path root=context.getNoBackupFilesDir().toPath().resolve("fsr4");
        new Thread(() -> {
            try {
                remove(root);
            } catch (IOException | SecurityException e) {
                Log.w("Xth", "Retired resource cache cleanup deferred", e);
            }
        }, "Xth-retired-cache").start();
    }
    static void remove(Path root) throws IOException {
        if (!Files.exists(root, java.nio.file.LinkOption.NOFOLLOW_LINKS)) return;
        Files.walkFileTree(root, new SimpleFileVisitor<Path>() {
            @Override public FileVisitResult visitFile(Path file, BasicFileAttributes attributes) throws IOException {
                Files.delete(file);
                return FileVisitResult.CONTINUE;
            }
            @Override public FileVisitResult postVisitDirectory(Path directory, IOException error) throws IOException {
                if (error != null) throw error;
                Files.delete(directory);
                return FileVisitResult.CONTINUE;
            }
        });
    }
}
