package com.mhgu.xth;

import java.io.BufferedReader;
import java.io.InputStream;
import java.io.InputStreamReader;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.nio.charset.StandardCharsets;

/**
 * Small HTTP bridge for the yuzu/eden public-room lobby (runtime/net/yuzu_room.c calls httpGet/httpPost/
 * httpDelete from a native background thread). Java owns HttpURLConnection so TLS/redirects stay on the
 * system stack; native only parses the returned JSON. GET/POST return the response body or null on failure;
 * DELETE returns true on a 2xx status. Never throws out to native.
 */
public final class HttpBridge {
    private static final int CONNECT_TIMEOUT_MS = 8000;
    private static final int READ_TIMEOUT_MS = 8000;

    private HttpBridge() {}

    private static String readBody(InputStream in) {
        if (in == null) return null;
        try {
            BufferedReader br = new BufferedReader(new InputStreamReader(in, StandardCharsets.UTF_8));
            StringBuilder sb = new StringBuilder();
            String line;
            while ((line = br.readLine()) != null) sb.append(line).append('\n');
            br.close();
            return sb.toString();
        } catch (Throwable t) {
            return null;
        }
    }

    /** GET url, return the response body as a UTF-8 string, or null on failure. */
    public static String httpGet(String url) {
        if (url == null || url.length() == 0) return null;
        HttpURLConnection conn = null;
        try {
            URL u = new URL(url);
            conn = (HttpURLConnection) u.openConnection();
            conn.setRequestMethod("GET");
            conn.setConnectTimeout(CONNECT_TIMEOUT_MS);
            conn.setReadTimeout(READ_TIMEOUT_MS);
            conn.setRequestProperty("Accept", "application/json");
            conn.setRequestProperty("api-version", "1");
            int code = conn.getResponseCode();
            if (code < 200 || code >= 300) {
                android.util.Log.w("XthLobby", "GET failed with HTTP " + code);
                return null;
            }
            return readBody(conn.getInputStream());
        } catch (Throwable t) {
            return null;
        } finally {
            if (conn != null) conn.disconnect();
        }
    }

    /** POST a JSON body to url, return the response body as a UTF-8 string, or null on failure. */
    public static String httpPost(String url, String body) {
        if (url == null || url.length() == 0) return null;
        HttpURLConnection conn = null;
        try {
            URL u = new URL(url);
            conn = (HttpURLConnection) u.openConnection();
            conn.setRequestMethod("POST");
            conn.setConnectTimeout(CONNECT_TIMEOUT_MS);
            conn.setReadTimeout(READ_TIMEOUT_MS);
            conn.setRequestProperty("Accept", "application/json");
            conn.setRequestProperty("Content-Type", "application/json");
            conn.setRequestProperty("api-version", "1");
            conn.setDoOutput(true);
            if (body != null && body.length() > 0) {
                OutputStream os = conn.getOutputStream();
                os.write(body.getBytes(StandardCharsets.UTF_8));
                os.flush();
                os.close();
            }
            int code = conn.getResponseCode();
            if (code < 200 || code >= 300) return null;  // 404/401/5xx: native treats it as failure and re-registers
            return readBody(conn.getInputStream());
        } catch (Throwable t) {
            return null;
        } finally {
            if (conn != null) conn.disconnect();
        }
    }

    /** DELETE url; return true on a 2xx status, false otherwise. */
    public static boolean httpDelete(String url) {
        if (url == null || url.length() == 0) return false;
        HttpURLConnection conn = null;
        try {
            URL u = new URL(url);
            conn = (HttpURLConnection) u.openConnection();
            conn.setRequestMethod("DELETE");
            conn.setConnectTimeout(CONNECT_TIMEOUT_MS);
            conn.setReadTimeout(READ_TIMEOUT_MS);
            conn.setRequestProperty("Accept", "application/json");
            conn.setRequestProperty("api-version", "1");
            int code = conn.getResponseCode();
            return code >= 200 && code < 300;
        } catch (Throwable t) {
            return false;
        } finally {
            if (conn != null) conn.disconnect();
        }
    }
}
