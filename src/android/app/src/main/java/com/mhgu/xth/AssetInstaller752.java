package com.mhgu.xth;

import java.io.BufferedReader;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.InputStreamReader;
import java.nio.charset.StandardCharsets;
import java.nio.file.AtomicMoveNotSupportedException;
import java.nio.file.Files;
import java.nio.file.StandardCopyOption;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;
import java.util.HashMap;
import java.util.Map;

/** Verifies app-owned defaults without expanding the APK copy on every launch. */
final class AssetInstaller752 {
    interface Source { InputStream open(String name) throws IOException; }
    private static final class Entry {
        final long size;
        final String sha256;
        Entry(long size, String sha256) { this.size = size; this.sha256 = sha256; }
    }
    private final Source source;
    private final Map<String, Entry> entries;
    private final byte[] buffer = new byte[65536];
    private final byte[] compare = new byte[65536];
    private long apkBytes, targetBytes;
    private int reused, copied, fallback;

    private AssetInstaller752(Source source, Map<String, Entry> entries) {
        this.source = source;
        this.entries = entries;
    }
    static AssetInstaller752 withoutManifest(Source source) {
        return new AssetInstaller752(source, new HashMap<>());
    }
    static AssetInstaller752 load(Source source, InputStream manifest) throws IOException {
        Map<String, Entry> entries = new HashMap<>();
        try (BufferedReader reader = new BufferedReader(new InputStreamReader(manifest, StandardCharsets.UTF_8))) {
            if (!"MHGU-LAUNCH-ASSETS-752\t1".equals(reader.readLine())) throw new IOException("Invalid launch asset manifest");
            for (String line; (line = reader.readLine()) != null;) {
                if (line.isEmpty()) continue;
                String[] parts = line.split("\t", -1);
                if (entries.size() >= 256 || parts.length != 3 || parts[0].isEmpty()
                        || !parts[2].matches("[0-9a-f]{64}")) throw new IOException("Invalid launch asset entry");
                long length;
                try { length = Long.parseLong(parts[1]); }
                catch (NumberFormatException e) { throw new IOException("Invalid launch asset length", e); }
                if (length < 0 || entries.put(parts[0], new Entry(length, parts[2])) != null)
                    throw new IOException("Duplicate or invalid launch asset entry");
            }
        }
        return new AssetInstaller752(source, entries);
    }
    private static MessageDigest digest() throws IOException {
        try { return MessageDigest.getInstance("SHA-256"); }
        catch (NoSuchAlgorithmException e) { throw new IOException("SHA-256 unavailable", e); }
    }
    private static String hex(byte[] bytes) {
        char[] text = new char[bytes.length * 2];
        final char[] digits = "0123456789abcdef".toCharArray();
        for (int i = 0; i < bytes.length; ++i) { text[i * 2] = digits[(bytes[i] & 255) >>> 4]; text[i * 2 + 1] = digits[bytes[i] & 15]; }
        return new String(text);
    }
    private boolean matches(File target, Entry entry) throws IOException {
        if (!target.isFile() || target.length() != entry.size) return false;
        MessageDigest md = digest();
        try (InputStream in = new FileInputStream(target)) {
            long count = 0;
            for (int n; (n = in.read(buffer)) != -1;) { if (n == 0) continue; count += n; targetBytes += n; md.update(buffer, 0, n); }
            return count == entry.size && hex(md.digest()).equals(entry.sha256);
        }
    }
    private static int chunk(InputStream in, byte[] bytes) throws IOException {
        int at = 0;
        while (at < bytes.length) {
            int n = in.read(bytes, at, bytes.length - at);
            if (n < 0) break;
            if (n == 0) { int one = in.read(); if (one < 0) break; bytes[at++] = (byte)one; }
            else at += n;
        }
        return at;
    }
    // Missing/invalid manifest keeps exact byte comparison, using fixed buffers instead of whole-file arrays.
    private boolean sameWithoutManifest(String name, File target) throws IOException {
        if (!target.isFile()) return false;
        try (InputStream wanted = source.open(name); InputStream have = new FileInputStream(target)) {
            for (;;) {
                int a = chunk(wanted, buffer), b = chunk(have, compare);
                apkBytes += a; targetBytes += b;
                if (a != b) return false;
                for (int i = 0; i < a; ++i) if (buffer[i] != compare[i]) return false;
                if (a == 0) return true;
            }
        }
    }
    synchronized void ensure(String name, File target) throws IOException {
        Entry entry = entries.get(name);
        if (entry == null) ++fallback;
        boolean same = false;
        try { same = entry == null ? sameWithoutManifest(name, target) : matches(target, entry); }
        catch (IOException ignored) { /* An unreadable target may still be replaceable. */ }
        if (same) { ++reused; return; }
        File parent = target.getAbsoluteFile().getParentFile();
        if (parent == null || (!parent.isDirectory() && !parent.mkdirs())) throw new IOException("Cannot create asset directory");
        File temporary = File.createTempFile(".xth-asset752-", ".tmp", parent);
        try {
            MessageDigest md = entry == null ? null : digest();
            long count = 0;
            try (InputStream in = source.open(name); FileOutputStream out = new FileOutputStream(temporary)) {
                for (int n; (n = in.read(buffer)) != -1;) {
                    if (n == 0) continue;
                    apkBytes += n;
                    if (entry != null && n > entry.size - count) throw new IOException("Asset exceeds manifest length: " + name);
                    out.write(buffer, 0, n); count += n;
                    if (md != null) md.update(buffer, 0, n);
                }
            }
            if (entry != null && (count != entry.size || !hex(md.digest()).equals(entry.sha256)))
                throw new IOException("Asset does not match manifest: " + name);
            try { Files.move(temporary.toPath(), target.toPath(), StandardCopyOption.ATOMIC_MOVE, StandardCopyOption.REPLACE_EXISTING); }
            catch (AtomicMoveNotSupportedException e) {
                if (!temporary.renameTo(target)) throw new IOException("Cannot publish asset: " + name, e);
            }
            ++copied;
        } finally { if (temporary.exists()) temporary.delete(); }
    }
    synchronized String summary() {
        return "reused=" + reused + " copied=" + copied + " fallback=" + fallback
                + " apk_bytes=" + apkBytes + " target_bytes=" + targetBytes;
    }
}
