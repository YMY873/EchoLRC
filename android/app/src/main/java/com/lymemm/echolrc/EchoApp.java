package com.lymemm.echolrc;

import android.app.Application;

/** EchoLRC 应用入口：不做任何联网初始化，不集成统计/广告 SDK。 */
public class EchoApp extends Application {
    @Override
    public void onCreate() {
        super.onCreate();
        NativeCore.init();
    }
}
