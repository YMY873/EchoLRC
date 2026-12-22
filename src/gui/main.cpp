// EchoLRC 桌面端入口（Qt6 Widgets）
#include "mainwindow.h"
#include "ui.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QFile>
#include <QPalette>
#include <QStyle>
#include <QFont>
#include <QMessageBox>
#include <QSettings>
#include <memory>
#include <QStyleHints>
#include <QGuiApplication>
#include <QWindow>
#include <QSessionManager>
#include <QStyleFactory>
#include <QTextStream>
#include <QTimer>
#include <QProcessEnvironment>

#include <cstdio>

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    // ---------- Linux Wayland 适配 ----------
    // 1) 桌面文件基名（Wayland app_id 需与 echoLRC.desktop 的 StartupWMClass / 文件名一致，任务栏/多显示器才能正确归组）
    QGuiApplication::setDesktopFileName(QStringLiteral("echolrc"));
    // 2) Wayland 会话下客户端窗口装饰由 xdg-decoration 协议协商，Qt 6 默认启用；不强制设置
    //    QT_QPA_PLATFORM。若用户在原生 Wayland 下遇到输入法/组合键问题可设置 ECHOLRC_QT_PLATFORM=xcb
    //    回退到 XWayland（xcb）；我们只读取一次并给出提示，不改写用户已经显式设置的 QT_QPA_PLATFORM。
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM")) {
        const QString fallback = qEnvironmentVariable("ECHOLRC_QT_PLATFORM");
        if (fallback == QLatin1String("xcb") || fallback == QLatin1String("wayland")) qputenv("QT_QPA_PLATFORM", fallback.toUtf8());
    }
    // 3) 分数缩放（Wayland 常见 125%/150%）：要读清进程启动时环境变量，若未设置则 Qt 默认按整数/小数取整；
    //    这里仅设置取整策略为 PassThrough，让 Qt 使用 Wayland compositor 提供的逻辑 DPI。
    QGuiApplication::setHighDpiScaleFactorRoundingPolicy(Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);
    // 4) 窗口类名（x11/xcb 与部分 Wayland compositor 通过 WM_CLASS 归组）
    QApplication::setApplicationName(QStringLiteral("EchoLRC"));
    QApplication::setApplicationDisplayName(QStringLiteral("EchoLRC"));
    QApplication::setApplicationVersion(QString::fromLatin1(echolrc::kVersion));
    QApplication::setOrganizationName(QStringLiteral("lymemm"));
    QApplication::setOrganizationDomain(QStringLiteral("github.com"));
    // Fusion 风格：不随各发行版桌面主题变形；配色/语言完全由应用内设置决定（保存于 QSettings: ui/language, ui/theme）
    QApplication::setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    {
        // 启动时按已保存偏好初始化调色板与 QSS（MainWindow 构造时会再次同步主题）
        const std::unique_ptr<QSettings> _settings(ui::appSettings());
        const QSettings &settings = *_settings;
        const QString envTheme = qEnvironmentVariable("ECHOLRC_UI_THEME");
        const QString theme = envTheme.isEmpty() ? settings.value(QStringLiteral("ui/theme"), QStringLiteral("dark")).toString() : envTheme;
        bool darkMode = true;
        if (theme == QLatin1String("light")) darkMode = false;
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
        else if (theme == QLatin1String("auto")) darkMode = QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark;
#else
        else if (theme == QLatin1String("auto")) darkMode = QApplication::palette().color(QPalette::Window).lightness() < 128;
#endif
        ui::setDark(darkMode);
        const QString envLang = qEnvironmentVariable("ECHOLRC_UI_LANG");
        ui::setEnglish(envLang.isEmpty() ? settings.value(QStringLiteral("ui/language"), QStringLiteral("zh")).toString() == QLatin1String("en") : envLang == QLatin1String("en"));
        QApplication::setPalette(ui::palette());
        app.setStyleSheet(ui::styleSheet());
    }
#ifndef Q_OS_LINUX
    {
        QFont font(QStringLiteral("Microsoft YaHei UI"));
        font.setPointSize(9);
        QApplication::setFont(font);
    }
#else
    // Linux 发行版字体各异：交给 fontconfig / Qt 选择可用中文字体，避免强制指定不存在的字体
    {
        QFont font = QApplication::font();
        font.setPointSize(10);
        QApplication::setFont(font);
    }
#endif

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("EchoLRC — offline audio transcription & lyrics generator"));
    parser.addHelpOption();
    parser.addVersionOption();
    QCommandLineOption screenshotOption(QStringList() << "screenshot", QStringLiteral("Render the main window to a PNG and exit (for tests)"), QStringLiteral("png"));
    parser.addOption(screenshotOption);
    QCommandLineOption audioOption(QStringList() << "audio", QStringLiteral("Load an audio file at startup (for tests)"), QStringLiteral("file"));
    parser.addOption(audioOption);
    QCommandLineOption themeOption(QStringLiteral("ui-theme"), QStringLiteral("界面主题：dark | light（仅本次运行覆盖）"), QStringLiteral("theme"));
    parser.addOption(themeOption);
    QCommandLineOption langOption(QStringLiteral("ui-lang"), QStringLiteral("界面语言：zh | en（仅本次运行覆盖）"), QStringLiteral("lang"));
    parser.addOption(langOption);
    parser.process(app);
    const QString cliTheme = parser.value(themeOption);
    const QString cliLang = parser.value(langOption);
    if (cliLang == QLatin1String("en") || cliLang == QLatin1String("zh")) qputenv("ECHOLRC_UI_LANG", cliLang.toUtf8());
    if (cliTheme == QLatin1String("light")) qputenv("ECHOLRC_UI_THEME", "light");
    else if (cliTheme == QLatin1String("dark")) qputenv("ECHOLRC_UI_THEME", "dark");

    if (!qEnvironmentVariableIsEmpty("ECHOLRC_DEBUG_UI")) {
        std::fprintf(stderr, "[EchoLRC] Qt platform=%s desktop=%s\n", QGuiApplication::platformName().toUtf8().constData(), QGuiApplication::desktopFileName().toUtf8().constData());
    }
    MainWindow window;
    window.show();

    const QString audio = parser.value(audioOption);
    if (!audio.isEmpty()) {
        window.loadAudioForTest(audio);
    }

    const QString shot = parser.value(screenshotOption);
    if (!shot.isEmpty()) {
        window.prepareScreenshotForTest();
        // 等待事件循环完成布局与渲染
        const int shotDelay = qEnvironmentVariableIntValue("ECHOLRC_UI_SHOT_DELAY");
        QTimer::singleShot(shotDelay > 0 ? shotDelay : 900, &app, [&]() {
            window.grab().save(shot);
            window.close();  // 触发 closeEvent：保存停靠布局与窗口几何（测试恢复用）
            app.quit();
        });
    }
    return app.exec();
}
