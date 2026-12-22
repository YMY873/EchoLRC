// EchoLRC 桌面端入口（Qt6 Widgets）
#include "mainwindow.h"

#include "echolrc/log.hpp"

#include <QApplication>
#include <QCommandLineParser>
#include <QFile>
#include <QFont>
#include <QMessageBox>
#include <QStyleFactory>
#include <QTextStream>
#include <QTimer>

#include <cstdio>

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("EchoLRC"));
    QApplication::setApplicationVersion(QString::fromLatin1(echolrc::kVersion));
    QApplication::setOrganizationName(QStringLiteral("lymemm"));
    QApplication::setOrganizationDomain(QStringLiteral("github.com"));
    // Fusion + 深色样式表：三端一致且不依赖系统主题
    QApplication::setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    QFont font(QStringLiteral("Microsoft YaHei UI"));
    font.setPointSize(9);
    QApplication::setFont(font);

    // 本地日志：优先桌面/EchoLRC-Logs/echolrc-YYYYMMDD.log；不可写时回退到程序目录或 TEMP 下 EchoLRC-Logs
    // （显式设置 ECHOLRC_LOG_DIR 时只使用该目录）
    if (echolrc::openDefaultLog("gui").empty()) {
        std::fprintf(stderr, "EchoLRC: 日志初始化失败: %s\n", echolrc::Logger::instance().lastError().c_str());
    } else {
        echolrc::logInfo("gui", std::string("启动 EchoLRC ") + echolrc::kVersion + "；日志文件: " +
                                    echolrc::Logger::instance().filePath());
    }

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("EchoLRC — 离线音频转文字与歌词生成"));
    parser.addHelpOption();
    parser.addVersionOption();
    QCommandLineOption screenshotOption(QStringList() << "screenshot", QStringLiteral("渲染一次主窗口并保存截图后退出（测试用）"), QStringLiteral("png"));
    parser.addOption(screenshotOption);
    QCommandLineOption audioOption(QStringList() << "audio", QStringLiteral("启动时载入指定音频并等待识别（测试用）"), QStringLiteral("file"));
    parser.addOption(audioOption);
    parser.process(app);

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
        QTimer::singleShot(900, &app, [&]() {
            window.grab().save(shot);
            app.quit();
        });
    }
    return app.exec();
}
