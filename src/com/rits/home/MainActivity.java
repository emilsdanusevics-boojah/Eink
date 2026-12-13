package com.rits.home;

import android.app.Activity;
import android.content.Intent;
import android.content.res.Configuration;
import android.graphics.Color;
import android.net.Uri;
import android.nfc.NdefMessage;
import android.nfc.NdefRecord;
import android.nfc.NfcAdapter;
import android.nfc.Tag;
import android.nfc.tech.Ndef;
import android.nfc.tech.NdefFormatable;
import android.os.Parcelable;
import android.os.Bundle;
import android.view.View;
import android.view.Window;
import android.webkit.JavascriptInterface;
import android.webkit.ValueCallback;
import android.webkit.WebChromeClient;
import android.webkit.WebSettings;
import android.webkit.WebView;
import android.webkit.WebViewClient;

import org.json.JSONArray;
import org.json.JSONObject;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.Inet4Address;
import java.net.InetAddress;
import java.net.NetworkInterface;
import java.net.URL;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.concurrent.TimeUnit;

/**
 * One WebView with the app's own page (assets/app/index.html). The Display and TV tabs embed the
 * pages those devices already serve; the budget lives on this phone, in the app's private files.
 * The page talks to the devices through the "Native" bridge (plain HTTP on the home network).
 */
public class MainActivity extends Activity {
    private static final int PICK_FILES = 1;
    private static final int SAVE_FILE = 2;

    private WebView web;
    private ValueCallback<Uri[]> pendingChooser;
    private String pendingSaveText;
    private int pendingSaveId;
    private final ExecutorService pool = Executors.newFixedThreadPool(6);
    private boolean started;          // visible: a sticker read now came in while the app was open
    private int writeId = -1;         // a "write sticker" waiting for a tag (nativeDone id)
    private String writeUri;

    @Override
    protected void onCreate(Bundle saved) {
        super.onCreate(saved);
        boolean dark = isDark();
        Window win = getWindow();
        int bar = dark ? Color.rgb(0x16, 0x15, 0x13) : Color.rgb(0xf4, 0xf1, 0xea);
        win.setStatusBarColor(bar);
        win.setNavigationBarColor(bar);
        if (!dark) {
            win.getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_LIGHT_STATUS_BAR | 0x10 /* LIGHT_NAVIGATION_BAR */);
        }

        web = new WebView(this);
        web.setBackgroundColor(bar);
        WebSettings s = web.getSettings();
        s.setJavaScriptEnabled(true);
        s.setDomStorageEnabled(true);
        s.setAllowFileAccess(true);
        s.setMediaPlaybackRequiresUserGesture(true);
        s.setMixedContentMode(WebSettings.MIXED_CONTENT_ALWAYS_ALLOW);
        web.addJavascriptInterface(new Bridge(), "Native");
        web.setWebViewClient(new WebViewClient() {
            @Override
            @SuppressWarnings("deprecation")
            public boolean shouldOverrideUrlLoading(WebView view, String url) {
                // Only the top page comes here (not the embedded device pages): links out open in the browser.
                if (!url.startsWith("file:")) {
                    try {
                        startActivity(new Intent(Intent.ACTION_VIEW, Uri.parse(url)));
                    } catch (Exception ignored) {
                        // no app for that link
                    }
                    return true;
                }
                return false;
            }
        });
        web.setWebChromeClient(new WebChromeClient() {
            @Override
            public boolean onShowFileChooser(WebView view, ValueCallback<Uri[]> callback, FileChooserParams params) {
                if (pendingChooser != null) {
                    pendingChooser.onReceiveValue(null);
                }
                pendingChooser = callback;
                Intent i = new Intent(Intent.ACTION_GET_CONTENT);
                i.addCategory(Intent.CATEGORY_OPENABLE);
                i.setType("*/*");
                if (params.getMode() == FileChooserParams.MODE_OPEN_MULTIPLE) {
                    i.putExtra(Intent.EXTRA_ALLOW_MULTIPLE, true);
                }
                try {
                    startActivityForResult(Intent.createChooser(i, "Choose a file"), PICK_FILES);
                } catch (Exception e) {
                    pendingChooser = null;
                    return false;
                }
                return true;
            }
        });
        setContentView(web);
        web.loadUrl("file:///android_asset/app/index.html" + (dark ? "#dark" : ""));
        if (!handleTap(getIntent(), true)) {
            handleShared(getIntent());
        }
    }

    @Override
    protected void onStart() {
        super.onStart();
        started = true;
    }

    @Override
    protected void onStop() {
        super.onStop();
        started = false;
    }

    @Override
    protected void onPause() {
        super.onPause();
        stopWriting("cancelled");  // reader mode only works in the foreground
    }

    private boolean isDark() {
        return (getResources().getConfiguration().uiMode & Configuration.UI_MODE_NIGHT_MASK) == Configuration.UI_MODE_NIGHT_YES;
    }

    @Override
    protected void onNewIntent(Intent intent) {
        super.onNewIntent(intent);
        if (!handleTap(intent, !started)) {
            handleShared(intent);
        }
    }

    /** A sticker holding rits://tap/<action>: the page sends it to the display. */
    private boolean handleTap(Intent intent, boolean background) {
        if (intent == null) {
            return false;
        }
        Uri u = intent.getData();
        if (u == null && NfcAdapter.ACTION_NDEF_DISCOVERED.equals(intent.getAction())) {
            Parcelable[] msgs = intent.getParcelableArrayExtra(NfcAdapter.EXTRA_NDEF_MESSAGES);
            if (msgs != null && msgs.length > 0) {
                for (NdefRecord r : ((NdefMessage) msgs[0]).getRecords()) {
                    if (r.toUri() != null) {
                        u = r.toUri();
                        break;
                    }
                }
            }
        }
        if (u == null || !"rits".equals(u.getScheme()) || !"tap".equals(u.getHost())) {
            return false;
        }
        String path = u.getPath() == null ? "" : u.getPath().replaceAll("^/+", "");
        setIntent(new Intent());  // don't repeat it when the activity is recreated
        callPage("window.handleTap && handleTap(" + JSONObject.quote(path) + "," + background + ")");
        return true;
    }

    /** Runs a page function that returns true once it has taken the call; retries while the page loads. */
    private void callPage(final String js) {
        pool.execute(new Runnable() {
            public void run() {
                try {
                    for (int i = 0; i < 24; i++) {
                        final boolean[] done = {false};
                        runOnUiThread(new Runnable() {
                            public void run() {
                                web.evaluateJavascript("(" + js + ") ? 1 : 0", new ValueCallback<String>() {
                                    public void onReceiveValue(String v) {
                                        done[0] = "1".equals(v);
                                    }
                                });
                            }
                        });
                        Thread.sleep(250);
                        if (done[0]) {
                            return;
                        }
                        Thread.sleep(250);
                    }
                } catch (InterruptedException ignored) {
                    // give up
                }
            }
        });
    }

    private void stopWriting(String why) {
        if (writeId < 0) {
            return;
        }
        int id = writeId;
        writeId = -1;
        NfcAdapter nfc = NfcAdapter.getDefaultAdapter(this);
        if (nfc != null) {
            nfc.disableReaderMode(this);
        }
        done(id, 0, why);
    }

    /** Writes writeUri to the tag; on the NFC thread. */
    private void writeToTag(Tag tag) {
        final int id = writeId;
        if (id < 0) {
            return;
        }
        String error = null;
        try {
            NdefMessage msg = new NdefMessage(new NdefRecord[] {NdefRecord.createUri(writeUri)});
            Ndef ndef = Ndef.get(tag);
            if (ndef != null) {
                ndef.connect();
                if (!ndef.isWritable()) {
                    error = "This sticker is locked and can't be written.";
                } else if (ndef.getMaxSize() < msg.toByteArray().length) {
                    error = "This sticker is too small.";
                } else {
                    ndef.writeNdefMessage(msg);
                }
                ndef.close();
            } else {
                NdefFormatable f = NdefFormatable.get(tag);
                if (f == null) {
                    error = "This sticker isn't a type the phone can write.";
                } else {
                    f.connect();
                    f.format(msg);
                    f.close();
                }
            }
        } catch (Exception e) {
            error = "Lost the sticker: hold it still against the phone and try again.";
        }
        final String err = error;
        runOnUiThread(new Runnable() {
            public void run() {
                if (writeId != id) {
                    return;
                }
                writeId = -1;
                NfcAdapter nfc = NfcAdapter.getDefaultAdapter(MainActivity.this);
                if (nfc != null) {
                    nfc.disableReaderMode(MainActivity.this);
                }
                done(id, err == null ? 200 : 0, err == null ? "written" : err);
            }
        });
    }

    // A statement shared from another app: hand its text to the page's importer.
    private void handleShared(Intent intent) {
        if (intent == null) {
            return;
        }
        Uri uri = null;
        if (Intent.ACTION_SEND.equals(intent.getAction())) {
            uri = intent.getParcelableExtra(Intent.EXTRA_STREAM);
        } else if (Intent.ACTION_VIEW.equals(intent.getAction())) {
            uri = intent.getData();
        }
        if (uri == null || "rits".equals(uri.getScheme())) {
            return;
        }
        final Uri u = uri;
        pool.execute(new Runnable() {
            public void run() {
                try {
                    byte[] data = readAll(getContentResolver().openInputStream(u));
                    String name = u.getLastPathSegment() == null ? "statement" : u.getLastPathSegment();
                    final String js = "window.importShared && importShared(" + JSONObject.quote(name) + ","
                            + JSONObject.quote(android.util.Base64.encodeToString(data, android.util.Base64.NO_WRAP)) + ")";
                    // the page may still be loading: try for a few seconds
                    for (int i = 0; i < 20; i++) {
                        Thread.sleep(500);
                        final boolean[] done = {false};
                        runOnUiThread(new Runnable() {
                            public void run() {
                                web.evaluateJavascript(js + " ? 1 : 0", new ValueCallback<String>() {
                                    public void onReceiveValue(String v) {
                                        done[0] = "1".equals(v);
                                    }
                                });
                            }
                        });
                        Thread.sleep(300);
                        if (done[0]) {
                            break;
                        }
                    }
                } catch (Exception ignored) {
                    // unreadable file: nothing to import
                }
            }
        });
    }

    @Override
    protected void onActivityResult(int request, int result, Intent data) {
        if (request == PICK_FILES && pendingChooser != null) {
            Uri[] uris = null;
            if (result == RESULT_OK && data != null) {
                if (data.getClipData() != null) {
                    uris = new Uri[data.getClipData().getItemCount()];
                    for (int i = 0; i < uris.length; i++) {
                        uris[i] = data.getClipData().getItemAt(i).getUri();
                    }
                } else if (data.getData() != null) {
                    uris = new Uri[] {data.getData()};
                }
            }
            pendingChooser.onReceiveValue(uris);
            pendingChooser = null;
        } else if (request == SAVE_FILE) {
            boolean ok = false;
            if (result == RESULT_OK && data != null && data.getData() != null && pendingSaveText != null) {
                try {
                    OutputStream out = getContentResolver().openOutputStream(data.getData());
                    out.write(pendingSaveText.getBytes("UTF-8"));
                    out.close();
                    ok = true;
                } catch (Exception ignored) {
                    ok = false;
                }
            }
            pendingSaveText = null;
            done(pendingSaveId, ok ? 200 : 0, ok ? "saved" : "cancelled");
        }
    }

    @Override
    public void onBackPressed() {
        web.evaluateJavascript("window.goBack ? goBack() : false", new ValueCallback<String>() {
            public void onReceiveValue(String handled) {
                if (!"true".equals(handled)) {
                    MainActivity.super.onBackPressed();
                }
            }
        });
    }

    @Override
    protected void onResume() {
        super.onResume();
        if (web != null) {
            web.evaluateJavascript("window.onAppResume && onAppResume()", null);
        }
    }

    private void done(final int id, final int status, final String body) {
        runOnUiThread(new Runnable() {
            public void run() {
                web.evaluateJavascript("window.nativeDone(" + id + "," + status + "," + JSONObject.quote(body) + ")", null);
            }
        });
    }

    static byte[] readAll(InputStream in) throws Exception {
        ByteArrayOutputStream out = new ByteArrayOutputStream();
        byte[] buf = new byte[16384];
        int n;
        while ((n = in.read(buf)) > 0) {
            out.write(buf, 0, n);
        }
        in.close();
        return out.toByteArray();
    }

    /** One HTTP request; returns {status, body}. */
    static Object[] http(String method, String url, String body, String type, int connectMs, int readMs) {
        HttpURLConnection c = null;
        try {
            c = (HttpURLConnection) new URL(url).openConnection();
            c.setConnectTimeout(connectMs);
            c.setReadTimeout(readMs);
            c.setRequestMethod(method);
            c.setUseCaches(false);
            if (body != null && !method.equals("GET")) {
                c.setDoOutput(true);
                c.setRequestProperty("Content-Type", type == null || type.isEmpty() ? "application/json" : type);
                byte[] b = body.getBytes("UTF-8");
                c.setFixedLengthStreamingMode(b.length);
                OutputStream o = c.getOutputStream();
                o.write(b);
                o.close();
            }
            int status = c.getResponseCode();
            InputStream in = status >= 400 ? c.getErrorStream() : c.getInputStream();
            String text = in == null ? "" : new String(readAll(in), "UTF-8");
            return new Object[] {status, text};
        } catch (Exception e) {
            return new Object[] {0, e.getClass().getSimpleName() + ": " + e.getMessage()};
        } finally {
            if (c != null) {
                c.disconnect();
            }
        }
    }

    private File store(String key) {
        return new File(getFilesDir(), key.replaceAll("[^a-zA-Z0-9_-]", "_") + ".json");
    }

    private class Bridge {
        /** Async HTTP: the answer arrives as window.nativeDone(id, status, body). Status 0 = no connection. */
        @JavascriptInterface
        public void request(final int id, final String method, final String url, final String body, final String type) {
            pool.execute(new Runnable() {
                public void run() {
                    Object[] r = http(method, url, body, type, 4000, 30000);
                    done(id, (Integer) r[0], (String) r[1]);
                }
            });
        }

        /** Looks for the e-ink display (port 80) and the TV launcher (port 8765) on this Wi-Fi network. */
        @JavascriptInterface
        public void scan(final int id) {
            pool.execute(new Runnable() {
                public void run() {
                    final List<String> displays = Collections.synchronizedList(new ArrayList<String>());
                    final List<String> tvs = Collections.synchronizedList(new ArrayList<String>());
                    String prefix = localPrefix();
                    if (prefix != null) {
                        ExecutorService scan = Executors.newFixedThreadPool(48);
                        for (int i = 1; i < 255; i++) {
                            final String ip = prefix + i;
                            scan.execute(new Runnable() {
                                public void run() {
                                    Object[] d = http("GET", "http://" + ip + "/api/state", null, null, 700, 3000);
                                    if ((Integer) d[0] == 200 && ((String) d[1]).contains("\"renders\"")) {
                                        displays.add(ip);
                                    }
                                    Object[] t = http("GET", "http://" + ip + ":8765/api/state", null, null, 700, 5000);
                                    if ((Integer) t[0] == 200 && ((String) t[1]).contains("\"launchers\"")) {
                                        tvs.add(ip + ":8765");
                                    }
                                }
                            });
                        }
                        scan.shutdown();
                        try {
                            scan.awaitTermination(40, TimeUnit.SECONDS);
                        } catch (InterruptedException ignored) {
                            // report what we have
                        }
                    }
                    try {
                        JSONObject o = new JSONObject();
                        o.put("network", prefix == null ? "" : prefix + "x");
                        o.put("displays", new JSONArray(displays));
                        o.put("tvs", new JSONArray(tvs));
                        done(id, prefix == null ? 0 : 200, o.toString());
                    } catch (Exception e) {
                        done(id, 0, "scan failed");
                    }
                }
            });
        }

        @JavascriptInterface
        public String load(String key) {
            try {
                File f = store(key);
                return f.isFile() ? new String(readAll(new FileInputStream(f)), "UTF-8") : "";
            } catch (Exception e) {
                return "";
            }
        }

        /** Writes to a temporary file first, so a crash can't leave half a budget. */
        @JavascriptInterface
        public boolean save(String key, String value) {
            try {
                File f = store(key), tmp = new File(f.getPath() + ".tmp");
                FileOutputStream out = new FileOutputStream(tmp);
                out.write(value.getBytes("UTF-8"));
                out.getFD().sync();
                out.close();
                return tmp.renameTo(f);
            } catch (Exception e) {
                return false;
            }
        }

        /** Asks where to save a file (a backup), then writes it. Answer via nativeDone. */
        @JavascriptInterface
        public void saveAs(final int id, final String name, final String mime, final String text) {
            runOnUiThread(new Runnable() {
                public void run() {
                    pendingSaveText = text;
                    pendingSaveId = id;
                    Intent i = new Intent(Intent.ACTION_CREATE_DOCUMENT);
                    i.addCategory(Intent.CATEGORY_OPENABLE);
                    i.setType(mime);
                    i.putExtra(Intent.EXTRA_TITLE, name);
                    try {
                        startActivityForResult(i, SAVE_FILE);
                    } catch (Exception e) {
                        done(id, 0, "no file app");
                    }
                }
            });
        }

        /** "on", "off" (switched off in Android settings) or "none" (no NFC in this phone). */
        @JavascriptInterface
        public String nfcState() {
            NfcAdapter nfc = NfcAdapter.getDefaultAdapter(MainActivity.this);
            return nfc == null ? "none" : nfc.isEnabled() ? "on" : "off";
        }

        /** Waits for a sticker and writes the link to it. Answer via nativeDone (200 = written). */
        @JavascriptInterface
        public void writeTag(final int id, final String uri) {
            runOnUiThread(new Runnable() {
                public void run() {
                    stopWriting("cancelled");
                    NfcAdapter nfc = NfcAdapter.getDefaultAdapter(MainActivity.this);
                    if (nfc == null || !nfc.isEnabled()) {
                        done(id, 0, nfc == null ? "This phone has no NFC." : "NFC is off: switch it on in Android settings.");
                        return;
                    }
                    writeId = id;
                    writeUri = uri;
                    nfc.enableReaderMode(MainActivity.this, new NfcAdapter.ReaderCallback() {
                        public void onTagDiscovered(Tag tag) {
                            writeToTag(tag);
                        }
                    }, NfcAdapter.FLAG_READER_NFC_A | NfcAdapter.FLAG_READER_NFC_B | NfcAdapter.FLAG_READER_NFC_F | NfcAdapter.FLAG_READER_NFC_V, null);
                }
            });
        }

        @JavascriptInterface
        public void cancelWrite() {
            runOnUiThread(new Runnable() {
                public void run() {
                    stopWriting("cancelled");
                }
            });
        }

        /** Background check of the display every 30 minutes (battery low, not answering). */
        @JavascriptInterface
        public void scheduleAlerts(boolean on) {
            AlertJob.schedule(MainActivity.this, on);
            if (on) {
                pool.execute(new Runnable() {
                    public void run() {
                        try {
                            AlertJob.check(MainActivity.this);  // remember the display's address and night pause now
                        } catch (Exception ignored) {
                            // next time
                        }
                    }
                });
            }
        }

        /** "on", or "ask" when Android 13+ still needs the user's permission to notify. */
        @JavascriptInterface
        public String notifyState() {
            if (android.os.Build.VERSION.SDK_INT >= 33
                    && checkSelfPermission("android.permission.POST_NOTIFICATIONS") != android.content.pm.PackageManager.PERMISSION_GRANTED) {
                return "ask";
            }
            return "on";
        }

        @JavascriptInterface
        public void askNotifications() {
            if (android.os.Build.VERSION.SDK_INT >= 33) {
                runOnUiThread(new Runnable() {
                    public void run() {
                        requestPermissions(new String[] {"android.permission.POST_NOTIFICATIONS"}, 3);
                    }
                });
            }
        }

        @JavascriptInterface
        public void testAlert() {
            AlertJob.notify(MainActivity.this, AlertJob.N_TEST, "Test from Rīts", "Battery and display warnings will look like this.");
        }

        /** After a sticker opened the app from outside: go back to whatever was on screen. */
        @JavascriptInterface
        public void finishTap() {
            runOnUiThread(new Runnable() {
                public void run() {
                    moveTaskToBack(true);
                }
            });
        }

        @JavascriptInterface
        public void openUrl(String url) {
            startActivity(new Intent(Intent.ACTION_VIEW, Uri.parse(url)));
        }
    }

    /** "192.168.1." for the Wi-Fi network this phone is on, or null. */
    static String localPrefix() {
        try {
            String fallback = null;
            for (NetworkInterface nif : Collections.list(NetworkInterface.getNetworkInterfaces())) {
                if (!nif.isUp() || nif.isLoopback()) {
                    continue;
                }
                for (InetAddress a : Collections.list(nif.getInetAddresses())) {
                    if (a instanceof Inet4Address && a.isSiteLocalAddress()) {
                        String ip = a.getHostAddress();
                        String p = ip.substring(0, ip.lastIndexOf('.') + 1);
                        if (nif.getName().startsWith("wlan")) {
                            return p;
                        }
                        if (fallback == null) {
                            fallback = p;
                        }
                    }
                }
            }
            return fallback;
        } catch (Exception e) {
            return null;
        }
    }
}
