package com.lymemm.echolrc;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.app.Service;
import android.content.Context;
import android.content.Intent;
import android.os.Build;
import android.os.IBinder;
import android.util.Log;

import androidx.core.app.NotificationCompat;

import org.json.JSONArray;
import org.json.JSONObject;

import java.io.File;
import java.util.ArrayList;
import java.util.List;
import java.util.concurrent.atomic.AtomicBoolean;

/**
 * 前台服务：批量识别在常驻通知下执行，规避 Android 后台杀进程限制。
 * 零网络：不创建任何网络连接，仅读写用户选择的本地音频与私有目录。
 */
public class RecognizeService extends Service {
    public static final String ACTION_START = "com.lymemm.echolrc.action.START";
    public static final String ACTION_STATE = "com.lymemm.echolrc.event.STATE";
    private static final String CHANNEL_ID = "echolrc_recognize";
    private static final int NOTIFY_ID = 0xEC01;
    private static final String TAG = "EchoLRC";

    /** 全局任务表锁：保护 tasks、nextId、options、paused。 */
    private static final Object GLOBAL = new Object();
    private static final List<TaskModel> tasks = new ArrayList<>();
    private static final AtomicBoolean running = new AtomicBoolean(false);
    private static volatile boolean paused = false;
    private static volatile boolean cancelRequested = false;
    private static long nextId = 1;
    private static boolean loaded = false;
    private static Thread worker;
    private static TaskOptions options = new TaskOptions();

    public static final class TaskOptions {
        public String language = "auto";
        public String modelPath = "";
        public String engine = "whisper.cpp";
        public int threads = 0;
        public int maxChars = 0;
        public double offset = 0;
        public boolean embedMp3 = false;
        public boolean embedUslt = false;
        public boolean embedSylt = true;   // v0.5.0 默认勾选 SYLT
        public boolean backup = true;
        public String formats = "lrc,txt";
    }

    public static void setOptions(TaskOptions o) {
        synchronized (GLOBAL) {
            options = o != null ? o : new TaskOptions();
        }
    }

    public static TaskOptions getOptions() {
        synchronized (GLOBAL) {
            TaskOptions c = new TaskOptions();
            c.language = options.language;
            c.modelPath = options.modelPath;
            c.engine = options.engine;
            c.threads = options.threads;
            c.maxChars = options.maxChars;
            c.offset = options.offset;
            c.embedMp3 = options.embedMp3;
            c.embedUslt = options.embedUslt;
            c.embedSylt = options.embedSylt;
            c.backup = options.backup;
            c.formats = options.formats;
            return c;
        }
    }

    private static File taskFile(Context ctx) {
        return new File(ctx.getFilesDir(), "tasks.json");
    }

    private static void ensureLoaded(Context ctx) {
        synchronized (GLOBAL) {
            if (loaded) return;
            tasks.clear();
            tasks.addAll(TaskModel.loadAll(taskFile(ctx)));
            nextId = 1;
            for (TaskModel t : tasks) nextId = Math.max(nextId, t.id + 1);
            loaded = true;
        }
    }

    private static void persistLocked(Context ctx) {
        synchronized (GLOBAL) {
            TaskModel.saveAll(taskFile(ctx), tasks);
        }
    }

    public static long addTask(Context ctx, String displayName, String uriOrPath) {
        ensureLoaded(ctx);
        TaskModel t = new TaskModel();
        synchronized (GLOBAL) {
            t.id = nextId++;
            t.displayName = displayName == null ? "audio" : displayName;
            t.title = LrcUtils.sanitizeFileName(t.displayName);
            t.sourceUri = uriOrPath == null ? "" : uriOrPath;
            t.state = TaskModel.STATE_PENDING;
            t.message = "等待识别";
            t.formats = options.formats;
            t.embedMp3 = options.embedMp3;
            t.embedUslt = options.embedUslt;
            t.embedSylt = options.embedSylt;
            t.backup = options.backup;
            t.language = options.language;
            t.isMp3 = t.displayName.toLowerCase().endsWith(".mp3");
            tasks.add(t);
            persistLocked(ctx);
        }
        broadcast(ctx);
        return t.id;
    }

    public static void start(Context ctx) {
        Intent i = new Intent(ctx, RecognizeService.class).setAction(ACTION_START);
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) ctx.startForegroundService(i);
        else ctx.startService(i);
    }

    public static void pauseService(Context ctx) {
        paused = true;
        broadcast(ctx);
    }

    public static void resumeService(Context ctx) {
        paused = false;
        broadcast(ctx);
        start(ctx);
    }

    public static void cancelAll(Context ctx) {
        ensureLoaded(ctx);
        cancelRequested = true;
        synchronized (GLOBAL) {
            for (TaskModel t : tasks) {
                synchronized (t.lock) {
                    if (TaskModel.STATE_PENDING.equals(t.state)) {
                        t.state = TaskModel.STATE_CANCELLED;
                        t.message = "已取消";
                    }
                }
            }
            persistLocked(ctx);
        }
        broadcast(ctx);
    }

    public static void clearFinished(Context ctx) {
        ensureLoaded(ctx);
        synchronized (GLOBAL) {
            for (int i = tasks.size() - 1; i >= 0; i--) {
                TaskModel t = tasks.get(i);
                synchronized (t.lock) {
                    if (TaskModel.STATE_DONE.equals(t.state) || TaskModel.STATE_FAILED.equals(t.state)
                            || TaskModel.STATE_CANCELLED.equals(t.state)) {
                        tasks.remove(i);
                    }
                }
            }
            persistLocked(ctx);
        }
        broadcast(ctx);
    }

    /** v0.5.0：把所有失败/取消的任务重新置为待处理（用户点击“开始识别”时调用）。 */
    public static void retryFailed(Context ctx) {
        ensureLoaded(ctx);
        boolean changed = false;
        synchronized (GLOBAL) {
            for (TaskModel t : tasks) {
                synchronized (t.lock) {
                    if (TaskModel.STATE_FAILED.equals(t.state) || TaskModel.STATE_CANCELLED.equals(t.state)) {
                        t.state = TaskModel.STATE_PENDING;
                        t.error = "";
                        t.progress = 0;
                        t.message = "等待重试";
                        changed = true;
                    }
                }
            }
            if (changed) persistLocked(ctx);
        }
        if (changed) broadcast(ctx);
    }

    public static boolean removeTask(Context ctx, long id) {
        ensureLoaded(ctx);
        boolean changed = false;
        synchronized (GLOBAL) {
            for (int i = 0; i < tasks.size(); i++) {
                TaskModel t = tasks.get(i);
                synchronized (t.lock) {
                    if (t.id == id && !TaskModel.STATE_RUNNING.equals(t.state)) {
                        tasks.remove(i);
                        changed = true;
                        break;
                    }
                }
            }
            if (changed) persistLocked(ctx);
        }
        if (changed) broadcast(ctx);
        return changed;
    }

    /** 返回任务的独立快照副本（深拷贝关键字段），供列表/详情渲染。 */
    public static List<TaskModel> snapshot(Context ctx) {
        ensureLoaded(ctx);
        List<TaskModel> copy = new ArrayList<>();
        synchronized (GLOBAL) {
            for (TaskModel src : tasks) {
                TaskModel t = new TaskModel();
                synchronized (src.lock) {
                    t.id = src.id;
                    t.displayName = src.displayName;
                    t.sourceUri = src.sourceUri;
                    t.audioPath = src.audioPath;
                    t.outputDir = src.outputDir;
                    t.state = src.state;
                    t.progress = src.progress;
                    t.message = src.message;
                    t.error = src.error;
                    t.lrcText = src.lrcText;
                    t.title = src.title;
                    t.duration = src.duration;
                    t.language = src.language;
                    t.engine = src.engine;
                    t.formats = src.formats;
                    t.embedMp3 = src.embedMp3;
                    t.embedUslt = src.embedUslt;
                    t.embedSylt = src.embedSylt;
                    t.backup = src.backup;
                    t.mp3Path = src.mp3Path;
                    t.mp3Uri = src.mp3Uri;
                    t.embedResult = src.embedResult;
                    t.isMp3 = src.isMp3;
                }
                copy.add(t);
            }
        }
        return copy;
    }

    /** 查找任务的只读快照（不是内部对象本身）。 */
    public static TaskModel findTask(Context ctx, long id) {
        for (TaskModel t : snapshot(ctx)) if (t.id == id) return t;
        return null;
    }

    private static TaskModel internalTask(long id) {
        for (TaskModel t : tasks) if (t.id == id) return t;
        return null;
    }

    public static boolean isRunning() {
        return running.get();
    }

    public static boolean isPaused() {
        return paused;
    }

    /** 将修改后的 LRC 写回任务，并重新导出其他格式。 */
    public static boolean updateLrcAndExport(Context ctx, long id, String lrcText) {
        ensureLoaded(ctx);
        TaskModel t;
        synchronized (GLOBAL) {
            t = internalTask(id);
        }
        if (t == null) return false;
        TaskOptions o = getOptions();
        JSONObject result = NativeCore.parseJson(NativeCore.exportFormats(lrcText, t.title, t.outputDir, o.formats, 0));
        boolean ok = result.optBoolean("ok", false);
        String embedError = "";
        final boolean embedAny = o.embedUslt || o.embedSylt;
        if (ok && embedAny && t.isMp3) {
            String mp3 = t.mp3Path;
            if (mp3 != null && !mp3.isEmpty()) {
                JSONObject r = NativeCore.parseJson(NativeCore.writeMp3LyricsEx(mp3, lrcText, o.backup, o.embedUslt, o.embedSylt));
                if (r.optBoolean("ok", false)) embedError = "";
                else { embedError = r.optString("error", "未知错误"); ok = false; }
            }
        }
        synchronized (t.lock) {
            t.lrcText = lrcText;
            t.title = firstTitle(lrcText, t.title);
            t.formats = o.formats;
            t.embedMp3 = embedAny;
            t.embedUslt = o.embedUslt;
            t.embedSylt = o.embedSylt;
            t.backup = o.backup;
            t.embedResult = embedError;
        }
        persistLocked(ctx);
        broadcast(ctx);
        return ok;
    }

    public static String embedErrorOf(Context ctx, long id) {
        TaskModel t = findTask(ctx, id);
        return t == null ? "" : t.embedResult;
    }

    private static String firstTitle(String lrc, String fallback) {
        if (lrc != null) {
            for (String line : lrc.split("\n")) {
                String l = line.trim();
                if (l.startsWith("[ti:") && l.endsWith("]")) return l.substring(4, l.length() - 1);
            }
        }
        return fallback;
    }

    private static void broadcast(Context ctx) {
        Intent i = new Intent(ACTION_STATE).setPackage(ctx.getPackageName());
        ctx.sendBroadcast(i);
    }

    private void broadcastFromService() {
        broadcast(this);
    }

    private void persist() {
        persistLocked(this);
    }

    @Override
    public void onCreate() {
        super.onCreate();
        ensureLoaded(this);
        createChannel();
        AppLog.info("service", "RecognizeService 创建");
    }

    private void createChannel() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
            NotificationManager nm = getSystemService(NotificationManager.class);
            NotificationChannel ch = new NotificationChannel(CHANNEL_ID, "离线识别进度", NotificationManager.IMPORTANCE_LOW);
            ch.setDescription("批量识别时的前台服务通知");
            nm.createNotificationChannel(ch);
        }
    }

    private Notification buildNotification(String text) {
        Intent open = new Intent(this, MainActivity.class);
        PendingIntent pi = PendingIntent.getActivity(this, 0, open,
                PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_IMMUTABLE);
        return new NotificationCompat.Builder(this, CHANNEL_ID)
                .setSmallIcon(R.drawable.ic_stat_echo)
                .setContentTitle("EchoLRC 离线识别")
                .setContentText(text)
                .setContentIntent(pi)
                .setOngoing(true)
                .setOnlyAlertOnce(true)
                .build();
    }

    private void updateNotification(String text) {
        NotificationManager nm = getSystemService(NotificationManager.class);
        nm.notify(NOTIFY_ID, buildNotification(text));
    }

    @Override
    public int onStartCommand(Intent intent, int flags, int startId) {
        startForeground(NOTIFY_ID, buildNotification("准备离线识别…"));
        synchronized (GLOBAL) {
            if (!running.get()) cancelRequested = false;
        }
        if (!running.get()) {
            running.set(true);
            worker = new Thread(this::workLoop, "echolrc-worker");
            worker.start();
        }
        return START_STICKY;
    }

    @Override
    public IBinder onBind(Intent intent) {
        return null;
    }

    private void workLoop() {
        try {
            while (!cancelRequested) {
                if (paused) {
                    updateNotification("已暂停 · 回到应用点击继续");
                    synchronized (GLOBAL) {
                        while (paused && !cancelRequested) {
                            try {
                                GLOBAL.wait(400);
                            } catch (InterruptedException e) {
                                break;
                            }
                        }
                    }
                    continue;
                }
                TaskModel task = null;
                TaskOptions opts;
                synchronized (GLOBAL) {
                    for (TaskModel t : tasks) {
                        synchronized (t.lock) {
                            if (TaskModel.STATE_PENDING.equals(t.state)) {
                                t.state = TaskModel.STATE_RUNNING;
                                t.message = "准备音频…";
                                t.progress = 1;
                                task = t;
                                break;
                            }
                        }
                    }
                    opts = options;
                }
                if (task == null) break;
                if (cancelRequested) {
                    synchronized (task.lock) {
                        task.state = TaskModel.STATE_CANCELLED;
                        task.message = "已取消";
                    }
                    break;
                }
                broadcastFromService();
                try {
                    process(task, opts);
                } catch (Throwable error) {
                    fail(task, "识别过程异常：" + error.getMessage());
                }
                persist();
                broadcastFromService();
            }
        } finally {
            synchronized (GLOBAL) {
                for (TaskModel t : tasks) {
                    synchronized (t.lock) {
                        if (TaskModel.STATE_RUNNING.equals(t.state)) {
                            t.state = TaskModel.STATE_FAILED;
                            t.message = "识别已中断";
                            t.error = "任务未完成（服务停止或被系统中断），可重新开始识别。";
                        }
                    }
                }
            }
            persist();
            running.set(false);
            cancelRequested = false;
            broadcastFromService();
            updateNotification("空闲");
            stopForeground(STOP_FOREGROUND_DETACH);
            stopSelf();
        }
    }

    private String copyToPrivate(String uriOrPath, File dest) {
        try (java.io.InputStream rawIn = uriOrPath.startsWith("content://")
                ? getContentResolver().openInputStream(android.net.Uri.parse(uriOrPath))
                : new java.io.FileInputStream(uriOrPath);
             java.io.OutputStream out = new java.io.FileOutputStream(dest)) {
            if (rawIn == null) return null;
            byte[] buf = new byte[1024 * 1024];
            int n;
            while ((n = rawIn.read(buf)) > 0) out.write(buf, 0, n);
            return dest.getAbsolutePath();
        } catch (Exception e) {
            Log.w(TAG, "copy audio failed", e);
            return null;
        }
    }

    private void process(TaskModel task, TaskOptions opts) {
        String ext = task.displayName.contains(".")
                ? task.displayName.substring(task.displayName.lastIndexOf('.') + 1).toLowerCase() : "audio";
        File dir = new File(getFilesDir(), "work/" + task.id);
        if (!dir.exists()) dir.mkdirs();
        File source = new File(dir, "source." + ext);
        task.outputDir = new File(getFilesDir(), "output/" + task.id).getAbsolutePath();
        new File(task.outputDir).mkdirs();

        String input = copyToPrivate(task.sourceUri, source);
        if (input == null) {
            fail(task, "无法读取音频文件（请重新选择文件，确认应用有访问权限）");
            return;
        }
        task.audioPath = input;
        if (task.isMp3) {
            task.mp3Path = input;
            task.mp3Uri = task.sourceUri;
        }
        setProgress(task, 5, "解码音频（libffmpeg）…");
        File wav = new File(dir, "standard.wav");
        String convErr = MediaBridge.convertToWav(input, wav.getAbsolutePath());
        if (!convErr.isEmpty()) {
            fail(task, convErr);
            return;
        }
        task.duration = WavInfo.durationSeconds(wav);
        if (task.title == null || task.title.isEmpty()) task.title = LrcUtils.sanitizeFileName(task.displayName);
        setProgress(task, 8, "加载本地模型…");

        final TaskModel taskRef = task;
        NativeCore.ProgressListener listener = (percent, message) -> {
            int mapped = 10 + (int) (Math.max(0, Math.min(85, percent)) * 0.87);
            setProgress(taskRef, mapped, message);
        };
        String result = NativeCore.transcribeWavV2(wav.getAbsolutePath(), opts.modelPath, opts.engine, opts.language,
                opts.threads, false, opts.maxChars, opts.offset, listener);
        JSONObject r = NativeCore.parseJson(result);
        if (!r.optBoolean("ok", false)) {
            fail(task, r.optString("error", "识别失败"));
            return;
        }
        JSONArray arr = r.optJSONArray("segments");
        List<LrcUtils.Segment> segs = LrcUtils.fromJson(arr);
        if (segs.isEmpty()) {
            fail(task, "没有识别到语音内容（可能音频为静音或模型不匹配）");
            return;
        }
        task.language = r.optString("language", opts.language);
        task.engine = r.optString("engine", "whisper.cpp");
        task.lrcText = LrcUtils.toLrc(segs, task.title);
        task.formats = opts.formats;
        task.embedMp3 = opts.embedUslt || opts.embedSylt;
        task.embedUslt = opts.embedUslt;
        task.embedSylt = opts.embedSylt;
        task.backup = opts.backup;
        synchronized (task.lock) {
            task.state = TaskModel.STATE_DONE;
            task.progress = 100;
        }
        persist();
        setProgress(task, 93, "写入歌词与字幕文件…");
        persist();
        JSONObject exp = NativeCore.parseJson(NativeCore.exportFormats(task.lrcText, task.title, task.outputDir, opts.formats, 0));
        if (!exp.optBoolean("ok", false)) {
            fail(task, "导出失败：" + exp.optString("error", ""));
            return;
        }
        task.embedResult = "";
        if (opts.embedUslt || opts.embedSylt) {
            if (task.isMp3 && task.mp3Path != null && !task.mp3Path.isEmpty()) {
                String tags = (opts.embedUslt ? "USLT" : "") + (opts.embedUslt && opts.embedSylt ? "+" : "") + (opts.embedSylt ? "SYLT" : "");
                setProgress(task, 96, "写入 MP3 ID3v2 歌词标签（" + tags + "）…");
                JSONObject emb = NativeCore.parseJson(NativeCore.writeMp3LyricsEx(task.mp3Path, task.lrcText, opts.backup, opts.embedUslt, opts.embedSylt));
                if (emb.optBoolean("ok", false)) {
                    task.embedResult = "MP3 内嵌歌词：已写入 " + tags + "（私有目录副本；点击“导出到文件夹”可保存带标签的 MP3）";
                } else {
                    task.embedResult = "MP3 内嵌失败：" + emb.optString("error", "");
                }
            } else {
                task.embedResult = "MP3 内嵌歌词仅支持 MP3 文件（当前：" + task.displayName + "），已跳过。";
            }
        }
        AppLog.info("service", "任务 #" + task.id + " 完成: " + task.displayName);
        AppLog.syncToDownload(this);
        task.message = "完成";
        task.state = TaskModel.STATE_DONE;
        task.progress = 100;
        task.error = "";
    }

    private void setProgress(TaskModel task, int progress, String message) {
        synchronized (task.lock) {
            task.progress = progress;
            task.message = message == null ? "" : message;
        }
        persist();
        broadcastFromService();
        updateNotification(task.displayName + " · " + progress + "% · " + task.message);
    }

    private void fail(TaskModel task, String error) {
        AppLog.error("service", "任务 #" + task.id + " 失败: " + task.displayName + "；" + error);
        synchronized (task.lock) {
            task.state = TaskModel.STATE_FAILED;
            task.error = error == null ? "未知错误" : error;
            task.message = "失败：" + task.error;
            task.progress = 0;
        }
    }
}
