package com.lymemm.echolrc;

import android.app.Application;

/** EchoLRC 应用入口：不做任何联网初始化，不集成统计/广告 SDK。 */
public class EchoApp extends Application {
    @Override
    public void onCreate() {
        super.onCreate();
        AppLog.initWithPrefs(this);   // 日志默认关闭：仅当用户在设置中开启后才写出
        Prefs.applyTheme(this);       // 应用保存的深/浅/跟随系统偏好
        NativeCore.init();
    }
}
