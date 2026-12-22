package com.lymemm.echolrc;

import android.content.ContentResolver;
import android.content.ContentUris;
import android.content.ContentValues;
import android.content.Context;
import android.database.Cursor;
import android.net.Uri;
import android.os.Build;
import android.os.Environment;
import android.provider.MediaStore;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.charset.StandardCharsets;
import java.text.SimpleDateFormat;
import java.util.ArrayList;
import java.util.Date;
import java.util.List;
import java.util.Locale;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

/**
 * 三端本地日志组件的 Android 端：接收 JNI 转发的核心日志与 Java 层事件，
 * 写出到「Download/EchoLRC-Logs/echolrc-YYYY-MM-DD.log」。
 *
 * <p>先写入应用私有目录 {@code logs/echolrc-日期.log}，再由单线程后台任务把这些文件写出到
 * Download。Android 10+ 通过 MediaStore 写入：当天文件不存在时新建，已存在时读旧内容后整文件重写为
 * 「旧内容＋本次内容」，无需存储权限；Android 8/9
 * 直接写公共 Download，若因缺少存储权限而失败，日志保留在私有目录等待重试。
 * 整个组件不申请新权限、不使用网络。</p>
 */
public final class AppLog {
    /** 用户可见的日志目录（相对公共存储根）。 */
    public static final String DIRECTORY_LABEL = "Download/EchoLRC-Logs";
    private static final String DIRECTORY_NAME = "EchoLRC-Logs";
    private static final String FILE_HEADER = "# EchoLRC android log | dir=" + DIRECTORY_LABEL + " | utf-8\n";
    private static final long MAX_PENDING_BYTES_PER_FILE = 2L * 1024 * 1024;
    private static final Object LOCK = new Object();
    private static File pendingDir;
    private static Context appContext;
    /** 是否允许写日志：默认关闭，只有用户在设置中显式开启才开启（SharedPreferences: echolrc_settings/logging_enabled）。 */
    private static volatile boolean enabled = false;
    private static volatile boolean toggling = false;
    private static final ExecutorService SYNC = Executors.newSingleThreadExecutor(r -> {
        Thread t = new Thread(r, "echolrc-log-sync");
        t.setDaemon(true);
        return t;
    });

    private AppLog() {}

    /** 在 Application.onCreate 中调用一次：准备私有待写出目录。 */
    public static void init(Context context) {
        synchronized (LOCK) {
            if (context != null) appContext = context.getApplicationContext();
            if (pendingDir != null) return;
            pendingDir = new File(context.getApplicationContext().getFilesDir(), "logs");
            if (!pendingDir.exists()) pendingDir.mkdirs();
        }
    }

    /** 初始化：读取持久化的日志开关（默认关闭）。 */
    public static void initWithPrefs(Context context) {
        init(context);
        enabled = context.getApplicationContext().getSharedPreferences("echolrc_settings", Context.MODE_PRIVATE)
                .getBoolean("logging_enabled", false);
        if (enabled) syncToDownload(context);
    }

    public static boolean isEnabled() { return enabled; }

    /** 设置页调用：开启/关闭本地日志。关闭后立即停止写入并取消尚未执行的写出任务。 */
    public static void setEnabled(Context context, boolean value) {
        enabled = value;
        if (context != null) init(context);
        if (appContext != null) {
            appContext.getSharedPreferences("echolrc_settings", Context.MODE_PRIVATE).edit()
                    .putBoolean("logging_enabled", value).apply();
        }
        if (value && context != null) {
            syncToDownload(context);
        }
    }

    public static void debug(String category, String message) { appendLine(0, category, message); }
    public static void info(String category, String message) { appendLine(1, category, message); }
    public static void warn(String category, String message) { appendLine(2, category, message); }
    public static void error(String category, String message) { appendLine(3, category, message); }

    /** 供 C++ Logger sink 通过 JNI 调用：level 0=DEBUG, 1=INFO, 2=WARN, 3=ERROR。 */
    public static void appendNative(int level, String category, String message) {
        appendLine(level, category, message);
    }

    private static String levelName(int level) {
        switch (level) {
            case 0: return "DEBUG";
            case 2: return "WARN";
            case 3: return "ERROR";
            default: return "INFO";
        }
    }

    private static void appendLine(int level, String category, String message) {
        if (!enabled) return;
        Date now = new Date();
        String day = new SimpleDateFormat("yyyy-MM-dd", Locale.US).format(now);
        String line = new SimpleDateFormat("yyyy-MM-dd HH:mm:ss.SSS", Locale.US).format(now)
                + " [pid " + android.os.Process.myPid() + "] [android] [" + levelName(level) + "] ["
                + (category == null || category.isEmpty() ? "app" : category) + "] "
                + (message == null ? "" : message.replace("\r\n", "\n").replace('\r', '\n').replace("\n", "\n    "));
        synchronized (LOCK) {
            if (pendingDir == null) return;
            File target = new File(pendingDir, "echolrc-" + day + ".log");
            try (FileOutputStream out = new FileOutputStream(target, true)) {
                out.write((line + "\n").getBytes(StandardCharsets.UTF_8));
            } catch (Exception ignored) {
                // 私有目录写入失败时只能跳过本条；日志不得影响业务线程
                return;
            }
            if (target.length() > MAX_PENDING_BYTES_PER_FILE) {
                trimPendingLocked(target, (int) (MAX_PENDING_BYTES_PER_FILE / 2));
            }
        }
    }

    /** 待写出日志过大时只保留最新一半（按 UTF-8 字符边界截断），避免无限增长。 */
    private static void trimPendingLocked(File file, int keepBytes) {
        try {
            byte[] all = readFileBytes(file);
            int start = Math.max(0, all.length - keepBytes);
            while (start < all.length && (all[start] & 0xC0) == 0x80) start++;
            try (FileOutputStream out = new FileOutputStream(file, false)) {
                out.write(all, start, all.length - start);
            }
        } catch (Exception ignored) {
        }
    }

    /** 异步把私有日志追加到 Download/EchoLRC-Logs；可重复调用。 */
    public static void syncToDownload(Context context) {
        try {
            if (!enabled || context == null) return;
            final Context app = context.getApplicationContext();
            if (pendingDir == null) init(app);
            SYNC.execute(() -> syncNow(app));
        } catch (Exception ignored) {
        }
    }

    /**
     * 写出一轮：按日期顺序读取私有日志文件，追加成功后从私有文件中扣除已写出的字节。
     * 写出期间新追加的日志留在私有文件里，下一轮再写出。
     */
    private static boolean syncNow(Context context) {
        if (!enabled) return false;
        File dir;
        synchronized (LOCK) {
            dir = pendingDir;
        }
        if (dir == null) return false;
        File[] files = dir.listFiles((d, name) -> name.startsWith("echolrc-") && name.endsWith(".log"));
        if (files == null) return true;
        List<File> ordered = new ArrayList<>();
        for (File f : files) {
            if (f.isFile() && f.length() > 0) ordered.add(f);
            else if (f.isFile()) f.delete();
        }
        ordered.sort((a, b) -> a.getName().compareTo(b.getName()));
        boolean allOk = true;
        for (File f : ordered) {
            for (int round = 0; round < 4 && f.exists(); round++) {
                byte[] data;
                try {
                    data = readFileBytes(f);
                } catch (Exception e) {
                    allOk = false;
                    break;
                }
                if (data.length == 0) {
                    f.delete();
                    break;
                }
                boolean ok;
                try {
                    ok = Build.VERSION.SDK_INT >= Build.VERSION_CODES.Q
                            ? Api29.appendToDownloads(context, f.getName(), data)
                            : writeLegacy(f.getName(), data);
                } catch (Exception e) {
                    ok = false;
                }
                if (!ok) {
                    allOk = false;
                    break;
                }
                synchronized (LOCK) {
                    try {
                        byte[] current = readFileBytes(f);
                        if (current.length <= data.length) {
                            f.delete();
                        } else {
                            try (FileOutputStream out = new FileOutputStream(f, false)) {
                                out.write(current, data.length, current.length - data.length);
                            }
                        }
                    } catch (Exception e) {
                        allOk = false;
                    }
                }
            }
        }
        return allOk;
    }

    /** Android 10+：单独成类，避免旧系统类校验加载 API 29 才有的 MediaStore.Downloads。 */
    private static final class Api29 {
        private Api29() {}

        static boolean appendToDownloads(Context context, String fileName, byte[] incoming) {
            ContentResolver resolver = context.getContentResolver();
            Uri collection = MediaStore.Downloads.EXTERNAL_CONTENT_URI;
            String relativePath = Environment.DIRECTORY_DOWNLOADS + "/" + DIRECTORY_NAME + "/";
            Uri existing = findOwnLog(resolver, collection, fileName, relativePath);
            if (existing != null) {
                // 读出本应用当天已有的公共日志，整文件重写为「旧内容 + 本次内容」。
                // 不依赖各厂商 ROM 对追加模式的支持；只有本类的单线程 SYNC 会写该文件。
                try {
                    byte[] old;
                    try (InputStream in = resolver.openInputStream(existing)) {
                        old = in == null ? null : readAll(in);
                    }
                    if (old == null) return false;
                    try (OutputStream out = resolver.openOutputStream(existing, "wt")) {
                        if (out == null) return false;
                        if (old.length == 0) out.write(FILE_HEADER.getBytes(StandardCharsets.UTF_8));
                        out.write(old);
                        out.write(incoming);
                        return true;
                    }
                } catch (Exception e) {
                    return false;  // 保留私有日志，等待下次同步
                }
            }
            ContentValues values = new ContentValues();
            values.put(MediaStore.Downloads.DISPLAY_NAME, fileName);
            values.put(MediaStore.Downloads.MIME_TYPE, "text/plain");
            values.put(MediaStore.Downloads.RELATIVE_PATH, relativePath);
            Uri created = null;
            try {
                created = resolver.insert(collection, values);
                if (created == null) return false;
                try (OutputStream out = resolver.openOutputStream(created, "w")) {
                    if (out == null) throw new IOException("openOutputStream returned null");
                    out.write(FILE_HEADER.getBytes(StandardCharsets.UTF_8));
                    out.write(incoming);
                }
                return true;
            } catch (Exception e) {
                if (created != null) {
                    try {
                        resolver.delete(created, null, null);
                    } catch (Exception ignored) {
                    }
                }
                return false;
            }
        }

        private static Uri findOwnLog(ContentResolver resolver, Uri collection, String fileName, String relativePath) {
            try (Cursor c = resolver.query(collection, new String[]{MediaStore.Downloads._ID},
                    MediaStore.Downloads.DISPLAY_NAME + "=? AND " + MediaStore.Downloads.RELATIVE_PATH + "=?",
                    new String[]{fileName, relativePath}, null)) {
                if (c != null && c.moveToFirst()) return ContentUris.withAppendedId(collection, c.getLong(0));
            } catch (Exception ignored) {
                // 查询失败时按“不存在”处理，由 insert 创建新文件
            }
            return null;
        }
    }

    /** Android 8/9：写公共 Download 需要 WRITE_EXTERNAL_STORAGE；本应用不申请该权限，失败则留待重试。 */
    @SuppressWarnings("deprecation")
    private static boolean writeLegacy(String fileName, byte[] incoming) {
        File dir = new File(Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_DOWNLOADS), DIRECTORY_NAME);
        if (!dir.exists() && !dir.mkdirs()) return false;
        File file = new File(dir, fileName);
        boolean created = !file.exists() || file.length() == 0;
        try (FileOutputStream out = new FileOutputStream(file, true)) {
            if (created) out.write(FILE_HEADER.getBytes(StandardCharsets.UTF_8));
            out.write(incoming);
            return true;
        } catch (Exception e) {
            return false;
        }
    }

    private static byte[] readFileBytes(File file) throws IOException {
        try (InputStream in = new java.io.FileInputStream(file)) {
            return readAll(in);
        }
    }

    private static byte[] readAll(InputStream in) throws IOException {
        ByteArrayOutputStream out = new ByteArrayOutputStream();
        byte[] buf = new byte[65536];
        int n;
        while ((n = in.read(buf)) > 0) out.write(buf, 0, n);
        return out.toByteArray();
    }
}
