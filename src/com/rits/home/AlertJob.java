package com.rits.home;

import android.app.Notification;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.app.job.JobInfo;
import android.app.job.JobParameters;
import android.app.job.JobScheduler;
import android.app.job.JobService;
import android.content.ComponentName;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.os.Build;

import org.json.JSONObject;

import java.io.File;
import java.io.FileInputStream;
import java.text.SimpleDateFormat;
import java.util.Calendar;
import java.util.Date;
import java.util.Locale;

/**
 * Every 30 minutes, in the background: asks the e-ink display how it is. Notifies when its battery
 * is low, or when it has stopped answering while this phone is on the same Wi-Fi (a power bank
 * that ran out, or lost Wi-Fi). Quiet while the display sleeps through its night pause.
 */
public class AlertJob extends JobService {
    static final int JOB_ID = 8765;
    static final int N_BATTERY = 1, N_OFFLINE = 2, N_TEST = 3;
    private static final long MIN = 60 * 1000L;

    static void schedule(Context c, boolean on) {
        JobScheduler js = (JobScheduler) c.getSystemService(Context.JOB_SCHEDULER_SERVICE);
        if (!on) {
            js.cancel(JOB_ID);
            return;
        }
        for (JobInfo j : js.getAllPendingJobs()) {
            if (j.getId() == JOB_ID) {
                return;
            }
        }
        js.schedule(new JobInfo.Builder(JOB_ID, new ComponentName(c, AlertJob.class))
                .setPeriodic(30 * MIN)
                .setRequiredNetworkType(JobInfo.NETWORK_TYPE_ANY)
                .setPersisted(true)
                .build());
    }

    @Override
    public boolean onStartJob(final JobParameters params) {
        new Thread(new Runnable() {
            public void run() {
                try {
                    check(AlertJob.this);
                } catch (Exception ignored) {
                    // try again next time
                }
                jobFinished(params, false);
            }
        }).start();
        return true;
    }

    @Override
    public boolean onStopJob(JobParameters params) {
        return true;
    }

    /** The app's saved devices (assets/app/index.html stores them as "devices"). */
    static JSONObject devices(Context c) {
        try {
            File f = new File(c.getFilesDir(), "devices.json");
            return f.isFile() ? new JSONObject(new String(MainActivity.readAll(new FileInputStream(f)), "UTF-8")) : new JSONObject();
        } catch (Exception e) {
            return new JSONObject();
        }
    }

    static void check(Context c) throws Exception {
        JSONObject dev = devices(c);
        String addr = dev.optString("display", "").replaceAll("^https?://", "").replaceAll("/+$", "");
        if (addr.isEmpty() || !dev.optBoolean("alerts", true)) {
            return;
        }
        SharedPreferences p = c.getSharedPreferences("alerts", Context.MODE_PRIVATE);
        long now = System.currentTimeMillis();
        Object[] r = MainActivity.http("GET", "http://" + addr + "/api/state", null, null, 5000, 10000);
        if ((Integer) r[0] == 200) {
            JSONObject st = new JSONObject((String) r[1]);
            JSONObject cfg = st.optJSONObject("settings");
            SharedPreferences.Editor e = p.edit().putLong("okAt", now).putInt("fails", 0).putBoolean("offlineSent", false)
                    .putString("ip", st.optString("ip", ""));
            if (cfg != null) {
                e.putInt("quietFrom", cfg.optInt("quietFrom")).putInt("quietTo", cfg.optInt("quietTo"))
                        .putBoolean("sleeps", cfg.optBoolean("sleepWhenQuiet"));
            }
            JSONObject b = st.optJSONObject("battery");
            if (b != null && b.optBoolean("ok") && b.optBoolean("low")) {
                if (now - p.getLong("lowSentAt", 0) > 12 * 60 * MIN) {
                    notify(c, N_BATTERY, "Display battery " + b.optInt("percent") + "%",
                            "The e-ink display's battery is low. Charge it soon; when it's nearly empty the display switches off.");
                    e.putLong("lowSentAt", now);
                }
            } else if (b != null && b.optBoolean("ok")) {
                e.putLong("lowSentAt", 0);  // charged again: the next low battery notifies straight away
            }
            e.apply();
            return;
        }
        // No answer. Only meaningful at home, on the display's network, and when it isn't asleep on purpose.
        long okAt = p.getLong("okAt", 0);
        String ip = p.getString("ip", ""), prefix = MainActivity.localPrefix();
        if (okAt == 0 || p.getBoolean("offlineSent", false) || prefix == null || !ip.startsWith(prefix)) {
            return;
        }
        if (p.getBoolean("sleeps", false) && inWindow(Calendar.getInstance().get(Calendar.HOUR_OF_DAY), p.getInt("quietFrom", 0), p.getInt("quietTo", 0))) {
            return;
        }
        int fails = p.getInt("fails", 0) + 1;
        p.edit().putInt("fails", fails).apply();
        if (fails >= 2 && now - okAt > 45 * MIN) {
            String since = new SimpleDateFormat("HH:mm", Locale.getDefault()).format(new Date(okAt));
            notify(c, N_OFFLINE, "The display isn't answering",
                    "Not since " + since + ". Its battery or power bank may be empty, or it has lost Wi-Fi.");
            p.edit().putBoolean("offlineSent", true).apply();
        }
    }

    static boolean inWindow(int h, int from, int to) {
        if (from == to) {
            return false;
        }
        return from < to ? h >= from && h < to : h >= from || h < to;
    }

    static void notify(Context c, int id, String title, String text) {
        NotificationManager nm = (NotificationManager) c.getSystemService(Context.NOTIFICATION_SERVICE);
        Notification.Builder b = new Notification.Builder(c)
                .setSmallIcon(android.R.drawable.ic_lock_idle_low_battery)
                .setContentTitle(title)
                .setContentText(text)
                .setStyle(new Notification.BigTextStyle().bigText(text))
                .setAutoCancel(true)
                .setContentIntent(PendingIntent.getActivity(c, 0, new Intent(c, MainActivity.class),
                        PendingIntent.FLAG_IMMUTABLE | PendingIntent.FLAG_UPDATE_CURRENT));
        if (Build.VERSION.SDK_INT >= 26) {
            // Notification channels are newer than the SDK this builds against: reach them by name.
            try {
                Class<?> ch = Class.forName("android.app.NotificationChannel");
                Object channel = ch.getConstructor(String.class, CharSequence.class, int.class)
                        .newInstance("display", "E-ink display", 3 /* IMPORTANCE_DEFAULT */);
                NotificationManager.class.getMethod("createNotificationChannel", ch).invoke(nm, channel);
                Notification.Builder.class.getMethod("setChannelId", String.class).invoke(b, "display");
            } catch (Exception ignored) {
                // shown without a channel
            }
        }
        nm.notify(id, b.build());
    }
}
