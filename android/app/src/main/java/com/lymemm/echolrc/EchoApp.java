package com.lymemm.echolrc;

import android.app.Application;

/** EchoLRC 应用入口：不做任何联网初始化，不集成统计/广告 SDK。 */
public class EchoApp extends Application {
    @Override
    public void onCreate() {
        super.onCreate();
        AppLog.init(this);
        NativeCore.init();
        NativeCore.setLogSink();
        AppLog.info("app", "EchoLRC 启动；Android 日志目录 " + AppLog.DIRECTORY_LABEL
                + "（写入失败时暂存应用私有 logs/pending.log，稍后自动重试）");
        AppLog.syncToDownload(this);
    }
}
