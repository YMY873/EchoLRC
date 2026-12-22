// EchoLRC 桌面端主窗口实现
#include "mainwindow.h"

#include "timelineview.h"
#include "ui.h"
#include "echolrc/log.hpp"
#include "controls.h"
#include "flowlayout.h"

#include <QAbstractItemView>
#include <QApplication>
#include <QCoreApplication>
#include <QIcon>
#include <QLinearGradient>
#include <QPainter>
#include <QPixmap>
#include <QAudioOutput>
#include <QCheckBox>
#include <QCloseEvent>
#include <QComboBox>
#include <QDesktopServices>
#include <QDir>
#include <QDoubleSpinBox>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontDatabase>
#include <QFrame>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QMimeData>
#include <QProgressBar>
#include <QProgressDialog>
#include <QPushButton>
#include <QRegularExpression>
#include <QScrollArea>
#include <QSlider>
#include <QSpinBox>
#include <QSplitter>
#include <QStatusBar>
#include <QTableWidget>
#include <QTimer>
#include <QToolButton>
#include <QSettings>
#include <QStyle>
#include <QSignalBlocker>
#include <QUrl>
#include <QVBoxLayout>
#include <QTimer>
#include <QWhatsThis>
#include <QActionGroup>
#include <QAction>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <vector>

using namespace echolrc;
namespace fs = std::filesystem;

// ---------------------------------------------------------------- 图标与样式
namespace {

QIcon makeAppIcon() {
    QPixmap pix(128, 128);
    pix.fill(Qt::transparent);
    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing);
    QLinearGradient g(0, 0, 128, 128);
    g.setColorAt(0.0, ui::color(ui::Tone::Accent));
    g.setColorAt(1.0, ui::color(ui::Tone::AccentPressed));
    p.setBrush(g);
    p.setPen(Qt::NoPen);
    p.drawRoundedRect(QRectF(4, 4, 120, 120), 30, 30);
    QPen pen(QColor("#FFFFFF"), 8, Qt::SolidLine, Qt::RoundCap);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);
    for (int i = 0; i < 5; ++i) {
        int x = 34 + i * 15;
        int h = (i == 2) ? 46 : (i == 1 || i == 3) ? 32 : 18;
        p.drawLine(x, 64 - h / 2, x, 64 + h / 2);
    }
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(255, 196, 87));
    p.drawEllipse(QPointF(94, 94), 13, 13);
    p.setPen(QPen(ui::color(ui::Tone::BorderStrong), 4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.drawLine(QPointF(94, 87), QPointF(94, 94));
    p.drawLine(QPointF(94, 94), QPointF(100, 98));
    return QIcon(pix);
}

QString statusText(TaskState s) {
    switch (s) {
        case TaskState::Pending: return ui::tr("待处理");
        case TaskState::Running: return ui::tr("识别中");
        case TaskState::Done: return ui::tr("已完成");
        case TaskState::Failed: return ui::tr("失败");
        case TaskState::Cancelled: return ui::tr("已取消");
        case TaskState::Paused: return ui::tr("已暂停");
    }
    return {};
}

QString formatTime(double seconds) {
    if (seconds < 0) seconds = 0;
    const int ms = static_cast<int>(std::llround(seconds * 1000.0));
    return QString("%1:%2.%3")
        .arg(ms / 60000, 2, 10, QChar('0'))
        .arg((ms / 1000) % 60, 2, 10, QChar('0'))
        .arg(ms % 1000, 3, 10, QChar('0'));
}


QString engineDescriptionEn(const std::string &id) {
    if (id == "whisper.cpp") return QStringLiteral("MIT. Fully local C/C++ inference on CPU (optional Vulkan/CUDA acceleration); Windows / Linux / Android, sentence-level timestamps.");
    if (id == "sherpa-onnx") return QStringLiteral("Apache-2.0 / MIT. Built-in sherpa-onnx offline inference via the C API (dlopen). Supports SenseVoiceSmall, Paraformer and Whisper ONNX models on Windows / Linux / Android.");
    if (id == "faster-whisper") return QStringLiteral("Desktop only (Windows / Linux). CPU int8 (or GPU). Bundled embedded Python 3.12 with faster-whisper 1.2.1 / CTranslate2 4.9.4 / PyAV 15.1.0 and an adapter; not available on Android.");
    return QString();
}

QString unavailableReasonEn(const std::string &id) {
    if (id == "faster-whisper") return QStringLiteral("No usable faster-whisper runtime (Android has none; on desktops the embedded Python runtime is missing). It will not download anything.");
    return QStringLiteral("Engine is not available in this build.");
}

QString recommendationEn() {
    auto rec = recommendForDevice();
    const QString tiers = rec.suggestedTiers.empty() ? QStringLiteral("tiny / base")
        : (rec.suggestedTiers.size() > 1 && rec.suggestedTiers[0] == "light"
               ? QStringLiteral("tiny / base for quick preview, small / medium for balanced quality")
               : QString::fromStdString(rec.suggestedTiers[0]));
    return QStringLiteral("Suggested tiers: ") + tiers +
           QStringLiteral(". Device summary: ") + QString::fromStdString(rec.deviceSummary) + QStringLiteral(".");
}

QString diagnosticsTextEn() {
    auto d = diagnostics();
    auto rec = recommendForDevice();
    return QStringLiteral("Version: %1\nPlatform: %2\nLogical CPU threads: %3\nwhisper.cpp inference: %4\nTagLib: %5\nFFmpeg: %6\nModel folder: %7\n"
                          "\nDevice advice: %8\n%9\n\nPrivacy: no network requests; transcription, export and tag writing are all local.")
        .arg(QString::fromStdString(d.version), QString::fromStdString(d.platform))
        .arg(d.cpuThreads)
        .arg(d.whisperEnabled ? QStringLiteral("Enabled") : QStringLiteral("Disabled"))
        .arg(d.taglibEnabled ? QStringLiteral("Enabled") : QStringLiteral("Disabled"))
        .arg(QString::fromStdString(d.ffmpegPath.empty() ? std::string("not found") : d.ffmpegPath))
        .arg(QString::fromStdString(defaultBundledModelsDir()), QString::fromStdString(rec.deviceSummary), QString::fromStdString(rec.tierHint));
}

}  // namespace

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent) {
    setWindowTitle(ui::tr("EchoLRC · 离线音频转文字与歌词生成"));
    setWindowIcon(makeAppIcon());
    setMinimumSize(860, 560);
    resize(1420, 880);
    setAcceptDrops(true);
    {
        // 恢复界面偏好（在构建控件前读取，供语言下拉框/主题下拉框初始化）
        const QSettings settings(QStringLiteral("lymemm"), QStringLiteral("EchoLRC"));
        uiTheme_ = settings.value(QStringLiteral("ui/theme"), QStringLiteral("dark")).toString();
        if (uiTheme_ != QLatin1String("dark") && uiTheme_ != QLatin1String("light") && uiTheme_ != QLatin1String("auto")) uiTheme_ = QStringLiteral("dark");
        const QString envLang = qEnvironmentVariable("ECHOLRC_UI_LANG");
        if (envLang == QLatin1String("en") || envLang == QLatin1String("zh")) ui::setEnglish(envLang == QLatin1String("en"));
        else ui::setEnglish(settings.value(QStringLiteral("ui/language"), QStringLiteral("zh")).toString() == QLatin1String("en"));
        const QString envTheme = qEnvironmentVariable("ECHOLRC_UI_THEME");
        if (envTheme == QLatin1String("dark") || envTheme == QLatin1String("light")) {
            uiTheme_ = envTheme;
            ui::setDark(uiTheme_ != QLatin1String("light"));
        } else if (uiTheme_ == QLatin1String("auto")) {
            const QColor w = palette().color(QPalette::Window);
            ui::setDark(w.lightness() < 128);
        } else ui::setDark(uiTheme_ != QLatin1String("light"));
        pendingStartupTheme_ = true;
    }

    player_ = std::make_unique<QMediaPlayer>(this);
    audioOutput_ = std::make_unique<QAudioOutput>(this);
    player_->setAudioOutput(audioOutput_.get());
    audioOutput_->setVolume(0.8f);

    {
        const Config startupCfg = loadConfig(defaultConfigPath());
        if (startupCfg.logging) openDefaultLog("gui"); else Logger::instance().close();
    }
    buildUi();
    buildMenu();
    restoreLayoutState();
    applyConfigToUi();
    syncOptionsToQueue();
    queue_.setListener([this](const QueueSnapshot &snap) {
        // 工作线程回调 → 主线程（QueuedConnection 由 QMetaObject 保证）
        QMetaObject::invokeMethod(
            this, [this, snap]() { applySnapshot(snap); }, Qt::QueuedConnection);
    });
    connect(player_.get(), &QMediaPlayer::positionChanged, this, &MainWindow::onPlayerPosition);
    connect(player_.get(), &QMediaPlayer::durationChanged, this, &MainWindow::onPlayerDuration);
    updateTransport();
    if (pendingStartupTheme_) applyTheme(uiTheme_);
    statusBar()->showMessage(ui::tr("就绪 · 完全离线运行，不上传任何音频或文本"));
}

MainWindow::~MainWindow() {
    if (player_) player_->stop();
    queue_.clear(true);
}

void MainWindow::buildMenu() {
    QMenu *file = menuBar()->addMenu(ui::tr("文件(&F)"));
    file->addAction(ui::tr("添加音频文件…"), this, &MainWindow::onAddFiles, QKeySequence("Ctrl+O"));
    file->addAction(ui::tr("添加文件夹…"), this, &MainWindow::onAddFolder, QKeySequence("Ctrl+Shift+O"));
    file->addAction(ui::tr("导入 LRC 继续校对…"), this, &MainWindow::onLoadLrc);
    file->addSeparator();
    file->addAction(ui::tr("从本地导入模型…"), this, &MainWindow::onImportModel);
    file->addAction(ui::tr("导入解压后的模型文件夹…"), this, &MainWindow::onImportModelFolder);
    file->addAction(ui::tr("导出当前结果到文件夹…"), this, &MainWindow::onExportToDir);
    file->addAction(ui::tr("重新导出当前文件…"), this, &MainWindow::onExportFile);
    file->addSeparator();
    file->addAction(ui::tr("退出"), this, &QWidget::close, QKeySequence("Ctrl+Q"));

    QMenu *edit = menuBar()->addMenu(ui::tr("编辑(&E)"));
    edit->addAction(ui::tr("合并所选句与下一句"), this, &MainWindow::onMerge, QKeySequence("Ctrl+M"));
    edit->addAction(ui::tr("拆分所选句（按时间中点）"), this, &MainWindow::onSplit, QKeySequence("Ctrl+K"));
    edit->addAction(ui::tr("时间轴整体 -0.5 秒"), this, [this]() { onShift(-0.5); });
    edit->addAction(ui::tr("时间轴整体 +0.5 秒"), this, [this]() { onShift(0.5); });

    // 窗口(&W)：各面板可折叠/隐藏（显示/隐藏开关），并可恢复默认布局
    QMenu *windowMenu = menuBar()->addMenu(ui::tr("窗口(&W)"));
    auto addPanelAction = [&](const char *labelZh, int panelIndex) {
        QAction *act = windowMenu->addAction(ui::tr(labelZh));
        act->setCheckable(true);
        act->setShortcut(QKeySequence(QStringLiteral("Ctrl+Alt+%1").arg(panelIndex + 1)));
        connect(act, &QAction::triggered, this, [this, panelIndex](bool checked) { onPanelToggle(panelIndex, checked); });
        return act;
    };
    panelActionQueue_ = addPanelAction("任务队列", 0);
    panelActionSettings_ = addPanelAction("识别参数", 1);
    panelActionTransport_ = addPanelAction("播放器", 2);
    panelActionTimeline_ = addPanelAction("时间轴可视化", 3);
    panelActionEditor_ = addPanelAction("歌词与时间轴校对", 4);
    windowMenu->addSeparator();
    panelActionResetLayout_ = windowMenu->addAction(ui::tr("恢复默认布局"));
    connect(panelActionResetLayout_, &QAction::triggered, this, &MainWindow::resetLayout);

    QMenu *settings = menuBar()->addMenu(ui::tr("设置(&S)"));
    QMenu *langMenu = settings->addMenu(ui::tr("界面语言"));
    QActionGroup *langGroup = new QActionGroup(this);
    QAction *zhAct = langMenu->addAction(QStringLiteral("简体中文"));
    zhAct->setCheckable(true); zhAct->setData(QStringLiteral("zh")); langGroup->addAction(zhAct);
    QAction *enAct = langMenu->addAction(QStringLiteral("English"));
    enAct->setCheckable(true); enAct->setData(QStringLiteral("en")); langGroup->addAction(enAct);
    zhAct->setChecked(!ui::english()); enAct->setChecked(ui::english());
    connect(langGroup, &QActionGroup::triggered, this, [this](QAction *a) { setUiLanguage(a->data().toString()); });
    QMenu *themeMenu = settings->addMenu(ui::tr("外观主题"));
    QActionGroup *themeGroup = new QActionGroup(this);
    for (const auto &pair : {std::make_pair(ui::tr("深色"), QStringLiteral("dark")), std::make_pair(ui::tr("浅色"), QStringLiteral("light")), std::make_pair(ui::tr("跟随系统"), QStringLiteral("auto"))}) {
        QAction *a = themeMenu->addAction(pair.first);
        a->setCheckable(true); a->setData(pair.second); themeGroup->addAction(a);
        a->setChecked(pair.second == uiTheme_);
        connect(a, &QAction::triggered, this, [this, d = pair.second]() { applyTheme(d); });
    }
    settings->addSeparator();
    {
        const Config cfg = loadConfig(defaultConfigPath());
        logAction_ = settings->addAction(ui::tr("写入本地日志（默认关闭）"));
        logAction_->setCheckable(true);
        logAction_->setChecked(cfg.logging);
        logAction_->setToolTip(ui::english() ? QStringLiteral("When enabled, writes daily diagnostic logs to the desktop EchoLRC-Logs folder. Off by default; the app stays completely local.")
                                             : QStringLiteral("开启后才会在桌面 EchoLRC-Logs 目录按天写入诊断日志；默认关闭，日志仅保存在本机。"));
        connect(logAction_, &QAction::toggled, this, &MainWindow::onToggleLogging);
    }

    QMenu *help = menuBar()->addMenu(ui::tr("帮助(&H)"));
    help->addAction(ui::tr("环境诊断…"), this, &MainWindow::onDiagnostics);
    help->addAction(ui::tr("关于 EchoLRC…"), this, &MainWindow::onAbout);
    syncPanelActions();
}

namespace {

QToolButton *makeHeaderButton(const QString &glyph, const QString &tooltip, const QString &objectName) {
    auto *b = new QToolButton();
    b->setObjectName(objectName);
    b->setText(glyph);
    b->setToolTip(tooltip);
    b->setAutoRaise(true);
    b->setCursor(Qt::PointingHandCursor);
    b->setFocusPolicy(Qt::TabFocus);
    b->setFixedSize(24, 24);
    return b;
}

QFrame *makeDivider() {
    auto *d = new QFrame();
    d->setObjectName("divider");
    d->setFrameShape(QFrame::NoFrame);
    d->setFixedHeight(1);
    return d;
}

// 紧凑字段标签（表单左侧）
QLabel *makeFieldLabel(const QString &text) {
    auto *l = new QLabel(text);
    l->setObjectName("fieldLabel");
    l->setMinimumWidth(60);
    l->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    return l;
}

}  // namespace

void MainWindow::buildUi() {
    auto *central = new QWidget(this);
    central->setObjectName("centralWidget");
    auto *root = new QVBoxLayout(central);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // 说明：不再绘制品牌大顶栏——工程软件只需菜单栏 + 工作区。语言/外观/日志都在「设置」菜单中。
    auto *body = new QWidget();
    auto *bodyLay = new QVBoxLayout(body);
    bodyLay->setContentsMargins(10, 8, 10, 6);
    bodyLay->setSpacing(0);

    // ---------- 主水平分割：任务队列 | 右侧面板组 ----------
    auto *mainSplit = new QSplitter(Qt::Horizontal);
    mainSplit_ = mainSplit;
    mainSplit->setHandleWidth(8);
    mainSplit->setChildrenCollapsible(true);
    mainSplit->setObjectName("mainSplit");

    // ---------- 左侧：任务队列（工具窗口样式） ----------
    auto *leftCard = new QFrame();
    leftCard->setObjectName("card");
    leftCard->setMinimumWidth(250);
    leftCard->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
    auto *leftLay = new QVBoxLayout(leftCard);
    leftLay->setContentsMargins(0, 0, 0, 0);
    leftLay->setSpacing(0);

    auto *queueHeader = new QFrame();
    queueHeader->setObjectName("panelHeader");
    auto *queueHeaderLay = new QHBoxLayout(queueHeader);
    queueHeaderLay->setContentsMargins(12, 8, 8, 6);
    queueHeaderLay->setSpacing(6);
    auto *queueTitle = new QLabel(ui::tr("任务队列"));
    queueTitle->setObjectName("sectionTitle");
    queueSummary_ = new ElidedLabel(ui::tr("0 个任务"));
    queueSummary_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    queueSummary_->setObjectName("muted");
    queueHeaderLay->addWidget(queueTitle);
    queueHeaderLay->addWidget(queueSummary_, 1);
    auto *queueFoldBtn = makeHeaderButton(QStringLiteral("▾"), ui::tr("隐藏任务队列"), QStringLiteral("headerButton"));
    connect(queueFoldBtn, &QToolButton::clicked, this, [this]() { onPanelToggle(0, false); });
    queueHeaderLay->addWidget(queueFoldBtn);
    leftLay->addWidget(queueHeader);

    // 工具条：自适应流式布局（宽度不足时折行，不再互相挤压）
    auto *toolRow = new QHBoxLayout();
    toolRow->setContentsMargins(10, 6, 10, 6);
    toolRow->setSpacing(6);
    auto *addFilesBtn = new QPushButton(ui::tr("＋ 音频文件"));
    addFilesBtn->setObjectName("primaryCompact");
    auto *addFolderBtn = new QPushButton(ui::tr("▤ 文件夹"));
    addFolderBtn->setObjectName("toolButton");
    auto *importBtnTop = new QPushButton(ui::tr("导入模型…"));
    importBtnTop->setObjectName("toolButton");
    addFilesBtn->setToolTip(ui::tr("添加 MP3 / WAV / FLAC / M4A 文件，也可以直接拖入窗口"));
    addFolderBtn->setToolTip(ui::tr("递归添加文件夹内所有支持的音频"));
    connect(addFilesBtn, &QPushButton::clicked, this, &MainWindow::onAddFiles);
    connect(addFolderBtn, &QPushButton::clicked, this, &MainWindow::onAddFolder);
    connect(importBtnTop, &QPushButton::clicked, this, &MainWindow::onImportModel);
    toolRow->addWidget(addFilesBtn);
    toolRow->addWidget(addFolderBtn);
    toolRow->addWidget(importBtnTop);
    toolRow->addStretch(1);
    leftLay->addLayout(toolRow);

    taskList_ = new QListWidget();
    taskList_->setSelectionMode(QAbstractItemView::SingleSelection);
    taskList_->setMinimumWidth(220);
    taskList_->setToolTip(ui::tr("选中任务后可在右侧校对歌词时间轴与文本"));
    taskList_->setFrameShape(QFrame::NoFrame);
    taskList_->setFont(QApplication::font());
    connect(taskList_, &QListWidget::itemSelectionChanged, this, [this]() {
        uint64_t id = selectedTaskId();
        if (id) loadTaskIntoEditor(id);
    });
    {
        auto *listWrap = new QVBoxLayout();
        listWrap->setContentsMargins(8, 0, 8, 8);
        listWrap->addWidget(taskList_, 1);
        leftLay->addLayout(listWrap, 1);
    }

    auto *footer = new QFrame();
    footer->setObjectName("queueFooter");
    auto *footLay = new QVBoxLayout(footer);
    footLay->setContentsMargins(10, 2, 10, 10);
    footLay->setSpacing(8);
    auto *progressRow = new QHBoxLayout();
    progressRow->setSpacing(8);
    currentProgress_ = new QProgressBar();
    currentProgress_->setRange(0, 100);
    currentProgress_->setValue(0);
    currentProgress_->setFormat("%p%");
    currentProgress_->setTextVisible(true);
    progressRow->addWidget(currentProgress_, 1);
    footLay->addLayout(progressRow);

    auto *ctrlOuter = new QWidget();
    auto *ctrlRow = new FlowLayout(ctrlOuter, 6, 6);
    startButton_ = new QPushButton(ui::tr("▶ 开始识别"));
    startButton_->setObjectName("primaryCompact");
    startButton_->setToolTip(ui::tr("开始处理队列。首次识别前请确认已选择本地模型"));
    pauseButton_ = new QPushButton(ui::tr("暂停"));
    pauseButton_->setObjectName("toolButton");
    pauseButton_->setToolTip(ui::tr("暂停后不再领取新任务；再次点击继续"));
    auto *clearBtn = new QPushButton(ui::tr("清空"));
    clearBtn->setObjectName("toolButton");
    auto *removeBtn = new QPushButton(ui::tr("移除"));
    removeBtn->setObjectName("toolButton");
    connect(startButton_, &QPushButton::clicked, this, &MainWindow::onStart);
    connect(pauseButton_, &QPushButton::clicked, this, &MainWindow::onPauseResume);
    connect(clearBtn, &QPushButton::clicked, this, &MainWindow::onClear);
    connect(removeBtn, &QPushButton::clicked, this, &MainWindow::onRemoveTask);
    ctrlRow->addWidget(startButton_);
    ctrlRow->addWidget(pauseButton_);
    ctrlRow->addWidget(removeBtn);
    ctrlRow->addWidget(clearBtn);
    footLay->addWidget(ctrlOuter);

    auto *tip = new QLabel(ui::tr("歌词为 AI 初稿，建议人工校对后再发布。原文件写入歌词前会自动备份（*.bak）。"));
    tip->setWordWrap(true);
    tip->setObjectName("muted");
    footLay->addWidget(tip);
    leftLay->addWidget(footer);

    // ---------- 右侧：垂直分割的四个面板（识别参数 / 播放器 / 时间轴 / 歌词校对） ----------
    auto *right = new QSplitter(Qt::Vertical);
    right_ = right;
    right->setObjectName("rightSplit");
    right->setHandleWidth(8);
    right->setChildrenCollapsible(true);
    right->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    auto makePanelHeader = [this](const QString &title, const QString &hint, int panelIndex, QLabel **titleOut, QLabel **hintOut) {
        auto *hdr = new QFrame();
        hdr->setObjectName("panelHeader");
        auto *hl = new QHBoxLayout(hdr);
        hl->setContentsMargins(12, 8, 8, 6);
        hl->setSpacing(8);
        auto *chev = makeHeaderButton(QStringLiteral("▾"), ui::tr("折叠/隐藏此面板（可在「窗口」菜单重新显示）"), QStringLiteral("headerButton"));
        connect(chev, &QToolButton::clicked, this, [this, panelIndex]() { onPanelToggle(panelIndex, !panelVisible(panelIndex)); });
        auto *t = new QLabel(title);
        t->setObjectName("sectionTitle");
        auto *h = new QLabel(hint);
        h->setObjectName("muted");
        h->setWordWrap(true);
        h->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        hl->addWidget(chev);
        hl->addWidget(t);
        hl->addWidget(h, 1);
        if (titleOut) *titleOut = t;
        if (hintOut) *hintOut = h;
        return hdr;
    };

    // ----- 1) 识别参数面板 -----
    auto *settingsBox = new QFrame();
    settingsBox->setObjectName("card");
    settingsBox->setMinimumHeight(64);
    auto *settingsLay = new QVBoxLayout(settingsBox);
    settingsLay->setContentsMargins(0, 0, 0, 0);
    settingsLay->setSpacing(0);
    settingsLay->addWidget(makePanelHeader(ui::tr("识别参数"), QString(), 1, nullptr, nullptr));
    auto *settingsBody = new QWidget();
    auto *settingsBodyLay = new QVBoxLayout(settingsBody);
    settingsBodyLay->setContentsMargins(12, 0, 12, 12);
    settingsBodyLay->setSpacing(8);

    auto makeCombo = [](AppComboBox *&combo) {
        combo = new AppComboBox();
    };
    engineCombo_ = new AppComboBox();
    for (const auto &e : listEngines()) {
        QString name = QString::fromStdString(e.name);
        if (ui::english()) {
            if (e.id == "whisper.cpp") name = QStringLiteral("whisper.cpp (general)");
            else if (e.id == "sherpa-onnx") name = QStringLiteral("sherpa-onnx (built-in · Chinese-optimised)");
            else if (e.id == "faster-whisper") name = QStringLiteral("faster-whisper / WhisperX (desktop, built-in runtime)");
        }
        engineCombo_->addItem(name, QString::fromStdString(e.id));
    }
    engineCombo_->setToolTip(ui::tr("由你手动选择推理引擎，程序不会自动切换或联网下载"));
    connect(engineCombo_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &MainWindow::onEngineChanged);
    modelCombo_ = new AppComboBox();
    modelCombo_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    modelCombo_->setToolTip(ui::tr("模型来自本地模型目录；可点击右侧按钮导入任意本地模型"));
    languageCombo_ = new AppComboBox();
    languageCombo_->addItems({"auto", "zh", "en", "yue", "ja", "ko", "fr", "de", "es", "ru"});
    languageCombo_->styleEditable();
    languageCombo_->setToolTip(ui::tr("auto 为自动检测；也可手动输入 onnx 语言代码"));
    threadsSpin_ = new QSpinBox();
    threadsSpin_->setRange(0, 128);
    threadsSpin_->setSpecialValueText(ui::tr("自动"));
    threadsSpin_->setToolTip(ui::tr("0 = 自动使用全部 CPU 逻辑线程"));
    threadsSpin_->setMinimumHeight(30);

    auto *grid = new QGridLayout();
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setHorizontalSpacing(8);
    grid->setVerticalSpacing(8);
    grid->setColumnMinimumWidth(0, 60);
    grid->setColumnMinimumWidth(2, 60);
    grid->setColumnStretch(1, 3);
    grid->setColumnStretch(3, 2);
    grid->addWidget(makeFieldLabel(ui::tr("推理引擎")), 0, 0);
    grid->addWidget(engineCombo_, 0, 1);
    grid->addWidget(makeFieldLabel(ui::tr("本地模型")), 0, 2);
    grid->addWidget(modelCombo_, 0, 3);
    grid->addWidget(makeFieldLabel(ui::tr("识别语言")), 1, 0);
    grid->addWidget(languageCombo_, 1, 1);
    grid->addWidget(makeFieldLabel(ui::tr("CPU 线程")), 1, 2);
    grid->addWidget(threadsSpin_, 1, 3);
    engineHint_ = new QLabel();
    engineHint_->setObjectName("muted");
    engineHint_->setWordWrap(true);
    grid->addWidget(engineHint_, 2, 0, 1, 4);
    auto *recRow = new QHBoxLayout();
    recRow->setSpacing(8);
    auto *recTag = new QLabel(ui::tr("设备建议"));
    recTag->setObjectName("recommendPill");
    recTag->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred);
    recommendLabel_ = new QLabel();
    recommendLabel_->setObjectName("muted");
    recommendLabel_->setWordWrap(true);
    recommendLabel_->setMinimumWidth(60);
    recRow->addWidget(recTag);
    recRow->addWidget(recommendLabel_, 1);
    grid->addLayout(recRow, 3, 0, 1, 4);
    settingsBodyLay->addLayout(grid);

    // 导出格式行（流式布局：窄窗口自动折行，不裁切）
    auto *fmtFlowHost = new QWidget();
    fmtFlowHost->setObjectName("thinToolbar");
    auto *fmtRow = new FlowLayout(fmtFlowHost, 12, 6);
    auto *fmtLabel = new QLabel(ui::tr("导出格式"));
    fmtLabel->setObjectName("fieldLabel");
    fmtLabel->setMinimumWidth(60);
    fmtLrc_ = new AppCheckBox("LRC");
    fmtSrt_ = new AppCheckBox("SRT");
    fmtVtt_ = new AppCheckBox("VTT");
    fmtTxt_ = new AppCheckBox("TXT");
    fmtRow->addWidget(fmtLabel);
    fmtRow->addWidget(fmtLrc_);
    fmtRow->addWidget(fmtSrt_);
    fmtRow->addWidget(fmtVtt_);
    fmtRow->addWidget(fmtTxt_);
    embedCheck_ = new AppCheckBox(ui::tr("MP3 内嵌歌词（USLT+SYLT）"));
    embedCheck_->setToolTip(ui::tr("把同步歌词写入 MP3 的 ID3v2 标签；写入前自动备份原文件"));
    fmtRow->addWidget(embedCheck_);
    settingsBodyLay->addWidget(fmtFlowHost);

    auto *advFlowHost = new QWidget();
    advFlowHost->setObjectName("thinToolbar");
    auto *advRow = new FlowLayout(advFlowHost, 14, 6);
    backupCheck_ = new AppCheckBox(ui::tr("写入前备份"));
    backupCheck_->setChecked(true);
    denoiseCheck_ = new AppCheckBox(ui::tr("降噪"));
    denoiseCheck_->setToolTip(ui::tr("FFmpeg afftdn 降噪，适合噪声环境录音"));
    normalizeCheck_ = new AppCheckBox(ui::tr("响度归一化"));
    normalizeCheck_->setToolTip(ui::tr("FFmpeg loudnorm 归一化响度"));
    gpuCheck_ = new AppCheckBox(ui::tr("GPU 加速"));
    gpuCheck_->setToolTip(ui::tr("仅在使用支持 GPU 的 whisper.cpp 构建时生效；Android 请勿开启"));
    translateCheck_ = new AppCheckBox(ui::tr("翻译为英文"));
    for (QCheckBox *c : {fmtLrc_, fmtSrt_, fmtVtt_, fmtTxt_, embedCheck_, backupCheck_, denoiseCheck_, normalizeCheck_, gpuCheck_, translateCheck_})
        connect(c, &QCheckBox::toggled, this, &MainWindow::syncOptionsToQueue);
    advRow->addWidget(backupCheck_);
    advRow->addWidget(denoiseCheck_);
    advRow->addWidget(normalizeCheck_);
    advRow->addWidget(gpuCheck_);
    advRow->addWidget(translateCheck_);
    settingsBodyLay->addWidget(advFlowHost);
    settingsLay->addWidget(settingsBody, 1);
    settingsBody_ = settingsBody;
    right->addWidget(settingsBox);

    // ----- 2) 播放器条 -----
    auto *transport = new QFrame();
    transport->setObjectName("playerCard");
    transport->setMinimumHeight(52);
    auto *trLay = new QHBoxLayout(transport);
    trLay->setContentsMargins(12, 8, 12, 8);
    trLay->setSpacing(10);
    playButton_ = new QPushButton(QStringLiteral("▶"));
    playButton_->setObjectName("playButton");
    playButton_->setToolTip(ui::tr("试听所选任务的音频（本地播放）"));
    connect(playButton_, &QPushButton::clicked, this, &MainWindow::onPlayPause);
    nowPlayingLabel_ = new ElidedLabel(ui::tr("未加载音频"));
    nowPlayingLabel_->setObjectName("nowPlaying");
    nowPlayingLabel_->setMinimumWidth(70);
    nowPlayingLabel_->setMaximumWidth(240);
    nowPlayingLabel_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    nowPlayingLabel_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    positionSlider_ = new QSlider(Qt::Horizontal);
    positionSlider_->setRange(0, 1000);
    positionSlider_->setMinimumWidth(90);
    positionSlider_->setToolTip(ui::tr("拖动可跳转试听位置"));
    connect(positionSlider_, &QSlider::sliderReleased, this, [this]() {
        if (player_->duration() > 0) player_->setPosition(static_cast<qint64>(positionSlider_->value()) * player_->duration() / 1000);
    });
    auto *clockLabel = new QLabel(QStringLiteral("00:00 / 00:00"));
    clockLabel->setObjectName("clockLabel");
    clockLabel->setMinimumWidth(96);
    clockLabel->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred);
    trLay->addWidget(playButton_);
    trLay->addWidget(nowPlayingLabel_, 1);
    trLay->addWidget(positionSlider_, 2);
    trLay->addWidget(clockLabel);
    right->addWidget(transport);

    // ----- 3) 时间轴 -----
    auto *timelineCard = new QFrame();
    timelineCard->setObjectName("card");
    timelineCard->setMinimumHeight(80);
    auto *tlLay = new QVBoxLayout(timelineCard);
    tlLay->setContentsMargins(0, 0, 0, 0);
    tlLay->setSpacing(0);
    tlLay->addWidget(makePanelHeader(ui::tr("时间轴可视化"), ui::tr("拖动播放器定位试听 · 点击字幕块选中微调"), 2, nullptr, nullptr));
    timeline_ = new TimelineView();
    timeline_->setDuration(0);
    timeline_->setMinimumHeight(84);
    timeline_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    connect(timeline_, &TimelineView::segmentClicked, this, &MainWindow::onTimelineClicked);
    tlLay->addWidget(timeline_, 1);
    right->addWidget(timelineCard);

    // ----- 4) 歌词校对 -----
    auto *editorCard = new QFrame();
    editorCard->setObjectName("card");
    editorCard->setMinimumHeight(120);
    auto *editorLay = new QVBoxLayout(editorCard);
    editorLay->setContentsMargins(0, 0, 0, 0);
    editorLay->setSpacing(0);
    {
        auto *hdr = new QFrame();
        hdr->setObjectName("panelHeader");
        auto *hl = new QHBoxLayout(hdr);
        hl->setContentsMargins(12, 8, 8, 6);
        hl->setSpacing(8);
        auto *chev = makeHeaderButton(QStringLiteral("▾"), ui::tr("折叠/隐藏此面板（可在「窗口」菜单重新显示）"), QStringLiteral("headerButton"));
        connect(chev, &QToolButton::clicked, this, [this]() { onPanelToggle(4, !panelVisible(4)); });
        editorTitle_ = new ElidedLabel(ui::tr("歌词与时间轴校对"));
    editorTitle_->setMinimumWidth(60);
        editorTitle_->setObjectName("sectionTitle");
        editorMeta_ = new ElidedLabel(ui::tr("添加音频并识别后在此校对"));
        editorMeta_->setObjectName("editorMetaLabel");
        editorMeta_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        editorMeta_->setMinimumWidth(40);
        hl->addWidget(chev);
        hl->addWidget(editorTitle_);
        hl->addWidget(editorMeta_, 1);
        editorLay->addWidget(hdr);
    }
    auto *editorTools = new QWidget();
    editorTools->setObjectName("editorToolbar");
    auto *editorBar = new FlowLayout(editorTools, 6, 6);
    editorBar->setContentsMargins(12, 0, 12, 8);
    auto *shiftLabel = new QLabel(ui::tr("整体偏移(秒)"));
    shiftLabel->setObjectName("fieldLabel");
    offsetSpin_ = new QDoubleSpinBox();
    offsetSpin_->setRange(-3600.0, 3600.0);
    offsetSpin_->setSingleStep(0.1);
    offsetSpin_->setDecimals(2);
    offsetSpin_->setFixedWidth(84);
    offsetSpin_->setMinimumHeight(28);
    offsetSpin_->setToolTip(ui::tr("把全部句子的时间轴同时平移；用于校正整体时间漂移"));
    auto *shiftBtn = new QPushButton(ui::tr("应用偏移"));
    shiftBtn->setObjectName("smallButton");
    connect(shiftBtn, &QPushButton::clicked, this, [this]() { onShift(offsetSpin_->value()); });
    auto *mergeBtn = new QPushButton(ui::tr("合并下一句"));
    mergeBtn->setObjectName("smallButton");
    mergeBtn->setToolTip(ui::tr("把选中句与下一句合并（Ctrl+M）"));
    auto *splitBtn = new QPushButton(ui::tr("拆分"));
    splitBtn->setObjectName("smallButton");
    splitBtn->setToolTip(ui::tr("按时间轴选中句的中点拆分为两句（Ctrl+K）"));
    connect(mergeBtn, &QPushButton::clicked, this, &MainWindow::onMerge);
    connect(splitBtn, &QPushButton::clicked, this, &MainWindow::onSplit);
    auto *reexportBtn = new QPushButton(ui::tr("重新导出"));
    reexportBtn->setObjectName("smallButton");
    reexportBtn->setToolTip(ui::tr("按修改后的歌词重新写出当前任务的所有格式"));
    connect(reexportBtn, &QPushButton::clicked, this, &MainWindow::onExportFile);
    editorBar->addWidget(shiftLabel);
    editorBar->addWidget(offsetSpin_);
    editorBar->addWidget(shiftBtn);
    editorBar->addWidget(mergeBtn);
    editorBar->addWidget(splitBtn);
    editorBar->addWidget(reexportBtn);
    editorLay->addWidget(editorTools);

    segmentTable_ = new QTableWidget(0, 4);
    segmentTable_->setHorizontalHeaderLabels({ui::tr("开始"), ui::tr("结束"), ui::tr("时长"), ui::tr("歌词文本")});
    segmentTable_->verticalHeader()->setVisible(false);
    segmentTable_->verticalHeader()->setDefaultSectionSize(34);
    segmentTable_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    segmentTable_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    segmentTable_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    segmentTable_->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    segmentTable_->horizontalHeader()->setHighlightSections(false);
    segmentTable_->horizontalHeader()->setMinimumSectionSize(48);
    segmentTable_->setShowGrid(false);
    segmentTable_->setAlternatingRowColors(true);
    segmentTable_->setSelectionBehavior(QAbstractItemView::SelectRows);
    segmentTable_->setSelectionMode(QAbstractItemView::SingleSelection);
    segmentTable_->setFrameShape(QFrame::NoFrame);
    segmentTable_->setMinimumHeight(72);
    segmentTable_->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed | QAbstractItemView::SelectedClicked);
    segmentTable_->setToolTip(ui::tr("双击时间或歌词文本即可修改；提交后自动按规范整理（去重叠/修正顺序）"));
    connect(segmentTable_, &QTableWidget::cellChanged, this, &MainWindow::onSegmentCellChanged);
    connect(segmentTable_, &QTableWidget::itemSelectionChanged, this, &MainWindow::onSegmentSelectionChanged);
    {
        auto *tableWrap = new QVBoxLayout();
        tableWrap->setContentsMargins(10, 0, 10, 8);
        tableWrap->setSpacing(4);
        tableWrap->addWidget(segmentTable_, 1);
        detailLabel_ = new QLabel(ui::tr("暂无结果"));
        detailLabel_->setObjectName("muted");
        detailLabel_->setTextInteractionFlags(Qt::TextSelectableByMouse);
        detailLabel_->setWordWrap(true);
        tableWrap->addWidget(detailLabel_);
        editorLay->addLayout(tableWrap, 1);
    }
    right->addWidget(editorCard);

    right->setStretchFactor(0, 0);
    right->setStretchFactor(1, 0);
    right->setStretchFactor(2, 0);
    right->setStretchFactor(3, 1);
    settingsBox_ = settingsBox;
    transport_ = transport;
    timelineCard_ = timelineCard;
    editorCard_ = editorCard;
    leftCard_ = leftCard;
    right->setSizes({260, 54, 190, 420});

    mainSplit->addWidget(leftCard);
    mainSplit->addWidget(right);
    mainSplit->setStretchFactor(0, 0);
    mainSplit->setStretchFactor(1, 1);
    mainSplit->setSizes({340, 1060});
    bodyLay->addWidget(mainSplit, 1);
    root->addWidget(body, 1);

    setCentralWidget(central);

    auto *offline = new QLabel(ui::tr("离线 · 无网络请求"));
    offline->setObjectName("statusText");
    statusBar()->setSizeGripEnabled(false);
    statusBar()->addPermanentWidget(offline);
}

bool MainWindow::panelVisible(int index) const {
    switch (index) {
        case 0: return leftCard_ && !leftCard_->isHidden();
        case 1: return settingsBox_ && !settingsBox_->isHidden();
        case 2: return transport_ && !transport_->isHidden();
        case 3: return timelineCard_ && !timelineCard_->isHidden();
        case 4: return editorCard_ && !editorCard_->isHidden();
    }
    return true;
}

void MainWindow::onPanelToggle(int index, bool visible) {
    QWidget *w = nullptr;
    switch (index) {
        case 0: w = leftCard_; break;
        case 1: w = settingsBox_; break;
        case 2: w = transport_; break;
        case 3: w = timelineCard_; break;
        case 4: w = editorCard_; break;
    }
    if (!w) return;
    w->setHidden(!visible);
    syncPanelActions();
    QSettings settings(QStringLiteral("lymemm"), QStringLiteral("EchoLRC"));
    settings.setValue(QStringLiteral("ui/panelVisible"), visibleMask());
    settings.sync();
}

int MainWindow::visibleMask() const {
    // 面板显隐：显示时记录在 QSettings，用于下次启动/语言切换后恢复。
    int mask = 0;
    for (int i = 0; i < 5; ++i) if (panelVisible(i)) mask |= (1 << i);
    return mask;
}

void MainWindow::syncPanelActions() {
    QAction *acts[5] = {panelActionQueue_, panelActionSettings_, panelActionTransport_, panelActionTimeline_, panelActionEditor_};
    for (int i = 0; i < 5; ++i) {
        if (acts[i]) {
            const QSignalBlocker b(acts[i]);
            acts[i]->setChecked(panelVisible(i));
        }
    }
    if (panelActionResetLayout_) {
        // 「恢复默认布局」始终可点
    }
}

void MainWindow::resetLayout() {
    for (int i = 0; i < 5; ++i) {
        QWidget *w = nullptr;
        switch (i) {
            case 0: w = leftCard_; break; case 1: w = settingsBox_; break; case 2: w = transport_; break;
            case 3: w = timelineCard_; break; case 4: w = editorCard_; break;
        }
        if (w) w->setHidden(false);
    }
    if (mainSplit_) mainSplit_->setSizes({340, std::max(600, width() - 360)});
    if (right_) right_->setSizes({260, 54, 190, 420});
    syncPanelActions();
    QSettings settings(QStringLiteral("lymemm"), QStringLiteral("EchoLRC"));
    settings.setValue(QStringLiteral("ui/panelVisible"), 31);
    settings.remove(QStringLiteral("ui/mainSizes"));
    settings.remove(QStringLiteral("ui/rightSizes"));
    settings.sync();
}

void MainWindow::saveLayoutState() {
    QSettings settings(QStringLiteral("lymemm"), QStringLiteral("EchoLRC"));
    settings.setValue(QStringLiteral("ui/panelVisible"), visibleMask());
    if (mainSplit_) settings.setValue(QStringLiteral("ui/mainSizes"), QVariantList{mainSplit_->size().width() > 0 ? mainSplit_->sizes().value(0) : 340, mainSplit_->sizes().value(1, 1000)});
    if (right_) { const QList<int> sz = right_->sizes(); QVariantList v; for (int x : sz) v << x; settings.setValue(QStringLiteral("ui/rightSizes"), v); }
    settings.setValue(QStringLiteral("ui/geometry"), saveGeometry());
}

void MainWindow::restoreLayoutState() {
    QSettings settings(QStringLiteral("lymemm"), QStringLiteral("EchoLRC"));
    const QString envMask = qEnvironmentVariable("ECHOLRC_UI_PANELS");
    const int mask = (!envMask.isEmpty()) ? envMask.toInt() : settings.value(QStringLiteral("ui/panelVisible"), 31).toInt();
    for (int i = 0; i < 5; ++i) {
        if (!(mask & (1 << i))) {
            QWidget *w = nullptr;
            switch (i) {
                case 0: w = leftCard_; break; case 1: w = settingsBox_; break; case 2: w = transport_; break;
                case 3: w = timelineCard_; break; case 4: w = editorCard_; break;
            }
            if (w) w->setHidden(true);
        }
    }
    const QVariantList ms = settings.value(QStringLiteral("ui/mainSizes")).toList();
    if (mainSplit_ && ms.size() == 2) mainSplit_->setSizes({ms[0].toInt(), ms[1].toInt()});
    const QVariantList rs = settings.value(QStringLiteral("ui/rightSizes")).toList();
    if (right_ && rs.size() == 4) right_->setSizes({rs[0].toInt(), rs[1].toInt(), rs[2].toInt(), rs[3].toInt()});
    syncPanelActions();
}


void MainWindow::applyConfigToUi() {
    const std::string cfgPath = defaultConfigPath();
    Config cfg = loadConfig(cfgPath);
    // 若没有配置文件则采用空配置的默认值
    int idx = engineCombo_->findData(QString::fromStdString(cfg.engine));
    if (idx >= 0) engineCombo_->setCurrentIndex(idx);
    languageCombo_->setCurrentText(QString::fromStdString(cfg.language.empty() ? "auto" : cfg.language));
    threadsSpin_->setValue(cfg.threads);
    fmtLrc_->setChecked(std::find(cfg.formats.begin(), cfg.formats.end(), "lrc") != cfg.formats.end());
    fmtSrt_->setChecked(std::find(cfg.formats.begin(), cfg.formats.end(), "srt") != cfg.formats.end());
    fmtVtt_->setChecked(std::find(cfg.formats.begin(), cfg.formats.end(), "vtt") != cfg.formats.end());
    fmtTxt_->setChecked(std::find(cfg.formats.begin(), cfg.formats.end(), "txt") != cfg.formats.end());
    embedCheck_->setChecked(cfg.embedMp3);
    backupCheck_->setChecked(cfg.backup);
    denoiseCheck_->setChecked(cfg.denoise);
    normalizeCheck_->setChecked(cfg.normalizeLoudness);
    gpuCheck_->setChecked(cfg.useGpu);
    translateCheck_->setChecked(cfg.translate);
    refreshModels();
    onEngineChanged();
}

std::string MainWindow::modelsDir() const {
    // 优先使用模型目录内已有模型的目录（Tiny 内置模型包）
    std::vector<std::string> candidates;
#ifdef Q_OS_WIN
    candidates.push_back((QCoreApplication::applicationDirPath() + "/models").toStdString());
    candidates.push_back((QCoreApplication::applicationDirPath() + "/resources/models").toStdString());
    candidates.push_back((QCoreApplication::applicationDirPath() + "/../share/echolrc/models").toStdString());
#else
    candidates.push_back((QCoreApplication::applicationDirPath() + "/models").toStdString());
    candidates.push_back("/usr/share/echolrc/models");
    candidates.push_back("/usr/local/share/echolrc/models");
#endif
    candidates.push_back((QDir::currentPath() + "/resources/models").toStdString());
    candidates.push_back((QDir::currentPath() + "/models").toStdString());
    const std::string configDir = fs::u8path(defaultConfigPath()).parent_path().u8string() + "/models";
    candidates.push_back(configDir);
    for (const auto &c : candidates) {
        std::error_code ec;
        if (fs::exists(fs::u8path(c), ec) && !scanModels(c).empty()) return c;
    }
    std::error_code ec;
    fs::create_directories(fs::u8path(configDir), ec);
    return configDir;
}

void MainWindow::refreshModels() {
    const std::string dir = modelsDir();
    const std::string previous = modelCombo_->currentData().toString().toStdString();
    modelCombo_->blockSignals(true);
    modelCombo_->clear();
    auto models = scanModelLibraries(defaultBundledModelsDir());
    for (const auto &m : models) {
        const QString label = QString::fromStdString(m.fileName + "  ·  " + m.family + "  ·  " + (ui::english() ? tierLabelEn(m.tier) : tierLabel(m.tier)) + "  ·  " +
                                                       QString::number(m.bytes / 1024.0 / 1024.0, 'f', 0).toStdString() + " MB");
        modelCombo_->addItem(label, QString::fromStdString(m.path));
        if (static_cast<int>(m.path.size()) > 0)
            modelCombo_->setItemData(modelCombo_->count() - 1, QString::fromStdString(m.note), Qt::ToolTipRole);
    }
    if (models.empty()) {
        modelCombo_->addItem(ui::tr("（模型库为空，请点击“导入模型…”选择本地 ggml 模型或 Release 模型包 ZIP）"), QString());
    }
    int idx = modelCombo_->findData(QString::fromStdString(previous));
    if (idx < 0 && modelCombo_->count() > 0) idx = 0;
    modelCombo_->setCurrentIndex(idx);
    modelCombo_->blockSignals(false);
}

std::string MainWindow::defaultModelPath() const { return modelCombo_->currentData().toString().toStdString(); }

Engine MainWindow::selectedEngine() const { return parseEngine(engineCombo_->currentData().toString().toStdString()); }

// 根据当前引擎自动匹配合适的本地模型；没有则返回空串
QString MainWindow::defaultModelForEngine(Engine eng) const {
    std::error_code ec;
    if (eng == Engine::WhisperCpp) {
        for (int i = 0; i < modelCombo_->count(); ++i) {
            const std::string p = modelCombo_->itemData(i).toString().toStdString();
            std::string l = p;
            std::transform(l.begin(), l.end(), l.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            if (l.find("ggml-") != std::string::npos && l.find("tiny") != std::string::npos && l.size() > 4 && l.substr(l.size() - 4) == ".bin")
                return QString::fromStdString(p);
        }
        for (int i = 0; i < modelCombo_->count(); ++i) {
            const std::string p = modelCombo_->itemData(i).toString().toStdString();
            std::string l = p;
            std::transform(l.begin(), l.end(), l.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            if (l.find("ggml-") != std::string::npos && l.size() > 4 && l.substr(l.size() - 4) == ".bin") return QString::fromStdString(p);
        }
        return {};
    }
    const QString family = eng == Engine::SherpaOnnx ? QStringLiteral("sherpa-onnx") : QStringLiteral("faster-whisper");
    QString best;
    for (int i = 0; i < modelCombo_->count(); ++i) {
        const std::string p = modelCombo_->itemData(i).toString().toStdString();
        if (p.empty()) continue;
        std::string l = p;
        std::transform(l.begin(), l.end(), l.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        const fs::path fp = fs::u8path(p);
        if (!fs::is_directory(fp, ec)) continue;
        if (eng == Engine::SherpaOnnx) {
            if (!fs::exists(fp / "tokens.txt", ec) && !fs::exists(fp / "base-encoder.onnx", ec) && !fs::exists(fp / "base-encoder.int8.onnx", ec)) continue;
            if (best.isEmpty() || l.find("sense") != std::string::npos) best = QString::fromStdString(p);
        } else if (fs::exists(fp / "model.bin", ec)) {
            if (best.isEmpty() || l.find("base") != std::string::npos) best = QString::fromStdString(p);
        }
    }
    return best;
}

void MainWindow::onEngineChanged() {
    Engine eng = selectedEngine();
    QString hint;
    // 切换到与当前模型不匹配的引擎时，自动选择该引擎可用的内置/已导入模型
    {
        const std::string cur = defaultModelPath();
        bool compatible = false;
        std::error_code ec;
        const fs::path cp = fs::u8path(cur);
        if (!cur.empty()) {
            if (eng == Engine::WhisperCpp) {
                std::string l = cur;
                std::transform(l.begin(), l.end(), l.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
                compatible = fs::is_regular_file(cp, ec) && l.find("ggml-") != std::string::npos;
            } else if (eng == Engine::SherpaOnnx) {
                compatible = fs::is_directory(cp, ec) && (fs::is_regular_file(cp / "tokens.txt", ec) ||
                             fs::is_regular_file(cp / "base-encoder.onnx", ec) || fs::is_regular_file(cp / "base-encoder.int8.onnx", ec));
            } else {
                compatible = fs::is_directory(cp, ec) && fs::is_regular_file(cp / "model.bin", ec);
            }
        }
        if (!compatible) {
            const QString autoPath = defaultModelForEngine(eng);
            const int idx = autoPath.isEmpty() ? -1 : modelCombo_->findData(autoPath);
            if (idx >= 0) {
                modelCombo_->blockSignals(true);
                modelCombo_->setCurrentIndex(idx);
                modelCombo_->blockSignals(false);
            }
        }
    }
    modelCombo_->setEnabled(true);
    for (const auto &e : listEngines()) {
        if (e.id == engineId(eng)) {
            hint = ui::english() ? engineDescriptionEn(e.id) : QString::fromStdString(e.description);
            if (!e.available && !e.unavailableReason.empty()) hint += "\n⚠ " + (ui::english() ? unavailableReasonEn(e.id) : QString::fromStdString(e.unavailableReason));
        }
    }
    engineHint_->setText(hint);
    auto rec = recommendForDevice();
    recommendLabel_->setText(ui::english() ? recommendationEn() : QString::fromStdString(rec.tierHint));
    // 若模型名不在所选引擎的推荐范围，仅给出提示，不强制切换
    if (defaultModelPath().empty()) {
        recommendLabel_->setText(recommendLabel_->text() + ui::tr("  （当前引擎没有可用模型：请点击“导入模型…”导入本地模型或 Release 模型包 ZIP）"));
    }
    syncOptionsToQueue();
}

void MainWindow::syncOptionsToQueue() {
    QueueOptions o;
    o.engine = engineCombo_->currentData().toString().toStdString();
    o.modelPath = defaultModelPath();
    o.language = languageCombo_->currentText().trimmed().toStdString();
    if (o.language.empty()) o.language = "auto";
    o.threads = threadsSpin_->value();
    o.embedMp3 = embedCheck_->isChecked();
    o.backup = backupCheck_->isChecked();
    o.denoise = denoiseCheck_->isChecked();
    o.normalizeLoudness = normalizeCheck_->isChecked();
    o.useGpu = gpuCheck_->isChecked();
    o.translate = translateCheck_->isChecked();
    o.formats.clear();
    if (fmtLrc_->isChecked()) o.formats.push_back("lrc");
    if (fmtSrt_->isChecked()) o.formats.push_back("srt");
    if (fmtVtt_->isChecked()) o.formats.push_back("vtt");
    if (fmtTxt_->isChecked()) o.formats.push_back("txt");
    if (o.formats.empty()) {
        o.formats = {"lrc"};
    }
    o.ffmpegPath = findFfmpeg();
    queue_.setOptions(o);
}

void MainWindow::saveCurrentConfig() {
    Config cfg = loadConfig(defaultConfigPath());
    cfg.engine = engineCombo_ ? engineCombo_->currentData().toString().toStdString() : cfg.engine;
    cfg.language = languageCombo_ ? languageCombo_->currentText().trimmed().toStdString() : cfg.language;
    cfg.threads = threadsSpin_ ? threadsSpin_->value() : cfg.threads;
    cfg.embedMp3 = embedCheck_ && embedCheck_->isChecked();
    cfg.backup = backupCheck_ && backupCheck_->isChecked();
    cfg.denoise = denoiseCheck_ && denoiseCheck_->isChecked();
    cfg.normalizeLoudness = normalizeCheck_ && normalizeCheck_->isChecked();
    cfg.useGpu = gpuCheck_ && gpuCheck_->isChecked();
    cfg.translate = translateCheck_ && translateCheck_->isChecked();
    cfg.formats.clear();
    if (fmtLrc_ && fmtLrc_->isChecked()) cfg.formats.push_back("lrc");
    if (fmtSrt_ && fmtSrt_->isChecked()) cfg.formats.push_back("srt");
    if (fmtVtt_ && fmtVtt_->isChecked()) cfg.formats.push_back("vtt");
    if (fmtTxt_ && fmtTxt_->isChecked()) cfg.formats.push_back("txt");
    saveConfig(defaultConfigPath(), cfg);
    QSettings settings(QStringLiteral("lymemm"), QStringLiteral("EchoLRC"));
    settings.setValue(QStringLiteral("ui/language"), ui::english() ? QStringLiteral("en") : QStringLiteral("zh"));
    settings.setValue(QStringLiteral("ui/theme"), uiTheme_);
}

void MainWindow::applyTheme(const QString &theme) {
    uiTheme_ = theme;
    if (theme == QLatin1String("auto")) {
        const QColor w = QApplication::palette().color(QPalette::Window);
        ui::setDark(w.lightness() < 128);
    } else {
        ui::setDark(theme != QLatin1String("light"));
    }
    QApplication::setPalette(ui::palette());
    qApp->setStyleSheet(ui::styleSheet());
    QSettings settings(QStringLiteral("lymemm"), QStringLiteral("EchoLRC"));
    settings.setValue(QStringLiteral("ui/theme"), uiTheme_);
    if (timeline_) timeline_->update();
    for (QWidget *w : QApplication::allWidgets()) {
        if (w->objectName() == QLatin1String("playButton")) w->update();
    }
}

void MainWindow::onToggleLogging(bool enabled) {
    Config cfg = loadConfig(defaultConfigPath());
    cfg.logging = enabled;
    std::string err;
    if (!saveConfig(defaultConfigPath(), cfg, &err)) {
        QMessageBox::warning(this, ui::english() ? QStringLiteral("Settings") : QStringLiteral("设置"), QString::fromStdString(err));
        return;
    }
    if (enabled) {
        if (openDefaultLog("gui").empty()) {
            statusBar()->showMessage(ui::english() ? QStringLiteral("Could not open the log folder: ") + QString::fromStdString(Logger::instance().lastError())
                                                    : QStringLiteral("无法打开日志目录：") + QString::fromStdString(Logger::instance().lastError()), 6000);
            cfg.logging = false;
            saveConfig(defaultConfigPath(), cfg);
            if (logAction_) { const QSignalBlocker b(logAction_); logAction_->setChecked(false); }
            return;
        }
        logInfo("gui", "本地日志已由用户在设置中开启");
        statusBar()->showMessage(ui::english() ? QStringLiteral("Local logging enabled: ") + QString::fromStdString(Logger::instance().filePath())
                                                : QStringLiteral("已开启本地日志：") + QString::fromStdString(Logger::instance().filePath()), 6000);
    } else {
        logInfo("gui", "本地日志已由用户在设置中关闭");
        Logger::instance().close();
        statusBar()->showMessage(ui::english() ? QStringLiteral("Local logging disabled") : QStringLiteral("已关闭本地日志"), 4000);
    }
}

void MainWindow::setUiLanguage(const QString &lang) {
    const bool en = (lang == QLatin1String("en"));
    if (en == ui::english()) return;
    // 保存当前识别参数（语言切换会重建界面控件）
    saveCurrentConfig();
    ui::setEnglish(en);
    QSettings settings(QStringLiteral("lymemm"), QStringLiteral("EchoLRC"));
    settings.setValue(QStringLiteral("ui/language"), en ? QStringLiteral("en") : QStringLiteral("zh"));
    rebuildUiForLanguage();
    statusBar()->showMessage(ui::english() ? QStringLiteral("Interface language switched to English")
                                           : QStringLiteral("界面语言已切换为简体中文"), 3000);
}

void MainWindow::rebuildUiForLanguage() {
    // 停掉播放（控件将被重建）
    if (player_) player_->stop();
    playingPath_.clear();
    // 保存旧界面用户选择的状态
    const std::string oldModel = modelCombo_ ? modelCombo_->currentData().toString().toStdString() : std::string();
    const int oldThreads = threadsSpin_ ? threadsSpin_->value() : 0;
    const int oldLangIdx = languageCombo_ ? languageCombo_->currentIndex() : 0;
    const int oldEngineIdx = engineCombo_ ? engineCombo_->currentIndex() : 0;
    const int oldTaskRow = taskList_ ? taskList_->currentRow() : -1;
    // 保存布局与面板显隐到 QSettings，重建后恢复
    saveLayoutState();
    const QByteArray oldGeometry = saveGeometry();
    // 清空指针，重建全部控件
    QWidget *oldCentral = takeCentralWidget();
    if (oldCentral) oldCentral->deleteLater();
    leftCard_ = nullptr; right_ = nullptr; settingsBox_ = nullptr; transport_ = nullptr; timelineCard_ = nullptr; editorCard_ = nullptr; settingsBody_ = nullptr;
    panelActionQueue_ = panelActionSettings_ = panelActionTransport_ = panelActionTimeline_ = panelActionEditor_ = panelActionResetLayout_ = nullptr;
    taskList_ = nullptr; queueSummary_ = nullptr; nowPlayingLabel_ = nullptr; playButton_ = nullptr;
    startButton_ = nullptr; pauseButton_ = nullptr; currentProgress_ = nullptr; positionSlider_ = nullptr;
    engineCombo_ = nullptr; modelCombo_ = nullptr; languageCombo_ = nullptr; threadsSpin_ = nullptr;
    offsetSpin_ = nullptr; fmtLrc_ = nullptr; fmtSrt_ = nullptr; fmtVtt_ = nullptr; fmtTxt_ = nullptr;
    embedCheck_ = nullptr; backupCheck_ = nullptr; denoiseCheck_ = nullptr; normalizeCheck_ = nullptr;
    gpuCheck_ = nullptr; translateCheck_ = nullptr;
    timeline_ = nullptr; segmentTable_ = nullptr; editorTitle_ = nullptr; editorMeta_ = nullptr;
    detailLabel_ = nullptr; engineHint_ = nullptr; recommendLabel_ = nullptr; queueSummary_ = nullptr;
    currentTaskId_ = 0; lastSnapshot_ = QueueSnapshot{};
    buildUi();
    menuBar()->clear();
    buildMenu();
    // 恢复识别参数与模型
    {
        Config cfg = loadConfig(defaultConfigPath());
        const int idx = engineCombo_->findData(QString::fromStdString(cfg.engine));
        if (idx >= 0) engineCombo_->setCurrentIndex(idx);
        languageCombo_->setCurrentText(QString::fromStdString(cfg.language.empty() ? "auto" : cfg.language));
        threadsSpin_->setValue(cfg.threads);
        fmtLrc_->setChecked(std::find(cfg.formats.begin(), cfg.formats.end(), "lrc") != cfg.formats.end());
        fmtSrt_->setChecked(std::find(cfg.formats.begin(), cfg.formats.end(), "srt") != cfg.formats.end());
        fmtVtt_->setChecked(std::find(cfg.formats.begin(), cfg.formats.end(), "vtt") != cfg.formats.end());
        fmtTxt_->setChecked(std::find(cfg.formats.begin(), cfg.formats.end(), "txt") != cfg.formats.end());
        embedCheck_->setChecked(cfg.embedMp3); backupCheck_->setChecked(cfg.backup);
        denoiseCheck_->setChecked(cfg.denoise); normalizeCheck_->setChecked(cfg.normalizeLoudness);
        gpuCheck_->setChecked(cfg.useGpu); translateCheck_->setChecked(cfg.translate);
        refreshModels();
        if (!oldModel.empty()) { const int mi = modelCombo_->findData(QString::fromStdString(oldModel)); if (mi >= 0) modelCombo_->setCurrentIndex(mi); }
        if (oldThreads >= 0) threadsSpin_->setValue(oldThreads);
        if (oldLangIdx >= 0 && oldLangIdx < languageCombo_->count() && cfg.language.empty()) languageCombo_->setCurrentIndex(oldLangIdx);
        if (oldEngineIdx >= 0 && oldEngineIdx < engineCombo_->count()) engineCombo_->setCurrentIndex(oldEngineIdx);
        onEngineChanged();
    }
    (void)oldTaskRow;
    if (!oldGeometry.isEmpty()) restoreGeometry(oldGeometry);
    restoreLayoutState();
    applySnapshot(queue_.snapshot());
    if (taskList_->count() > 0) taskList_->setCurrentRow(0);
    detailLabel_->setText(ui::tr("暂无结果"));
    syncOptionsToQueue();
    if (timeline_) timeline_->update();
}

void MainWindow::onAddFiles() {
    const QStringList files = QFileDialog::getOpenFileNames(this, ui::tr("选择音频文件"), QDir::homePath(),
                                                             ui::tr("音频文件 (*.mp3 *.wav *.flac *.m4a)"));
    if (files.isEmpty()) return;
    int added = 0;
    for (const QString &f : files) {
        std::string err;
        if (queue_.addFile(QFile::encodeName(f).toStdString(), &err)) ++added;
        else statusBar()->showMessage(QString::fromStdString(err), 5000);
    }
    if (added > 0) statusBar()->showMessage(ui::tr("已添加 %1 个音频文件").arg(added), 4000);
    QMetaObject::invokeMethod(this, [this]() { applySnapshot(queue_.snapshot()); }, Qt::QueuedConnection);
}

void MainWindow::onAddFolder() {
    const QString dir = QFileDialog::getExistingDirectory(this, ui::tr("选择音频文件夹"), QDir::homePath());
    if (dir.isEmpty()) return;
    auto files = queue_.addFolder(QFile::encodeName(dir).toStdString(), true);
    if (files.empty()) {
        statusBar()->showMessage(ui::tr("该文件夹内没有支持的音频文件（MP3/WAV/FLAC/M4A）"), 5000);
        return;
    }
    statusBar()->showMessage(ui::tr("已从文件夹添加 %1 个音频文件").arg(files.size()), 4000);
    applySnapshot(queue_.snapshot());
}

void MainWindow::onStart() {
    syncOptionsToQueue();
    if (!modelCombo_->currentData().isValid() || defaultModelPath().empty()) {
        QMessageBox::information(this, ui::tr("需要本地模型"),
                                 ui::english() ? QStringLiteral("No model is available.\nClick “Import model…” to choose a local whisper.cpp ggml-*.bin model"
                                                        " (the program never downloads anything).")
                                               : QStringLiteral("还没有可用模型。\n请点击“导入模型…”选择本地 whisper.cpp ggml-*.bin 模型（程序不会联网下载）。"));
        return;
    }
    if (queue_.snapshot().pending == 0 && queue_.snapshot().active == 0) {
        statusBar()->showMessage(ui::tr("队列中没有待处理任务，请先添加音频"), 4000);
        return;
    }
    queue_.setOptions([&]() {
        QueueOptions o = queue_.options();
        o.force = true;
        return o;
    }());
    queue_.resume();
    queue_.start();
}

void MainWindow::onPauseResume() {
    auto snap = queue_.snapshot();
    if (snap.paused) queue_.resume();
    else queue_.pause();
    applySnapshot(queue_.snapshot());
}

void MainWindow::onClear() {
    queue_.clear(true);
    currentTaskId_ = 0;
    lastSnapshot_ = {};
    refreshTaskList(lastSnapshot_);
    refreshEditor();
    currentProgress_->setValue(0);
    detailLabel_->setText(ui::tr("暂无结果"));
    statusBar()->showMessage(ui::tr("任务队列已清空"), 3000);
}

void MainWindow::onRemoveTask() {
    uint64_t id = selectedTaskId();
    if (!id) return;
    if (!queue_.removeTask(id)) {
        statusBar()->showMessage(ui::tr("正在运行的任务不能移除，请先暂停或清空"), 4000);
        return;
    }
    if (currentTaskId_ == id) currentTaskId_ = 0;
    applySnapshot(queue_.snapshot());
}

void MainWindow::onImportModel() {
    QFileDialog dlg(this, ui::tr("选择本地模型 / Release 模型包"), QDir::homePath(),
                    ui::tr("模型 / 模型包 (*.zip *.bin *.onnx *.gguf);;模型包 ZIP (*.zip);;模型文件 (*.bin *.onnx *.gguf);;所有文件 (*)"));
    dlg.setFileMode(QFileDialog::ExistingFiles);
    if (dlg.exec() != QDialog::Accepted) return;
    const QStringList files = dlg.selectedFiles();
    const QString targetDir = QString::fromStdString(echolrc::defaultUserModelsDir());
    QApplication::setOverrideCursor(Qt::WaitCursor);
    auto progress = new QProgressDialog(ui::tr("正在导入模型，请稍候…"), QString(), 0, 0, this);
    progress->setWindowModality(Qt::WindowModal);
    progress->setCancelButton(nullptr);
    progress->setMinimumDuration(0);
    progress->show();
    QApplication::processEvents();
    auto finishProgress = [&]() {
        progress->close();
        progress->deleteLater();
        QApplication::restoreOverrideCursor();
    };
    int importedCount = 0;
    QString lastZip;
    ModelInfo last;
    for (const QString &f : files) {
        std::string err;
        const QString lower = f.toLower();
        if (lower.endsWith(QStringLiteral(".zip"))) {
            // Release 模型包：一键解压到用户可写模型库（%LOCALAPPDATA%\EchoLRC\models 等），不覆盖已有模型
            std::vector<ModelInfo> imported;
            const bool ok = importModelPack(QFile::encodeName(f).toStdString(), targetDir.toStdString(), &imported, &err);
            finishProgress();
            if (!ok) {
                QMessageBox::warning(this, ui::tr("导入模型包失败"), QString::fromStdString(err));
                return;
            }
            importedCount += static_cast<int>(imported.size());
            lastZip = f;
        } else if (!importModel(QFile::encodeName(f).toStdString(), targetDir.toStdString(), &last, &err)) {
            finishProgress();
            QMessageBox::warning(this, ui::tr("导入模型失败"), QString::fromStdString(err));
            return;
        }
    }
    if (importedCount == 0 && lastZip.isEmpty()) finishProgress();
    refreshModels();
    // 导入后自动选中最匹配的模型
    if (!lastZip.isEmpty()) {
        const QString autoPath = defaultModelForEngine(selectedEngine());
        const int idx = autoPath.isEmpty() ? -1 : modelCombo_->findData(autoPath);
        if (idx >= 0) modelCombo_->setCurrentIndex(idx);
        onEngineChanged();
        QMessageBox::information(this, ui::tr("模型包已导入"),
                                 ui::english()
                                     ? QString::fromStdString("Extracted to the local model library:\n" + targetDir.toStdString() +
                                                              "\n\n" + std::to_string(importedCount) + " model entries found; a model suitable for the current engine was selected automatically.\nReady for fully offline use — no further import needed.")
                                     : QString::fromStdString("已解压到本地模型库：\n" + targetDir.toStdString() +
                                                              "\n\n共识别到 " + std::to_string(importedCount) +
                                                              " 个模型条目，已自动选择适合当前引擎的模型。\n之后可完全离线使用，无需再导入。"));
    } else if (last.fileName.size() > 0) {
        QMessageBox::information(this, ui::tr("模型已导入"),
                                 ui::english()
                                     ? QString::fromStdString("Imported " + last.fileName + "\nTier: " + tierLabelEn(last.tier) +
                                                              "\n\nThe model is stored locally only; the program never goes online.")
                                     : QString::fromStdString("已导入 " + last.fileName + "\n分级：" + tierLabel(last.tier) + "（" +
                                                              tierLabelEn(last.tier) + "）\n" + last.note +
                                                              "\n\n模型仅保存在本地目录，程序不会联网。"));
    }
}

// 直接下载的上游原始格式（faster-whisper 多文件目录、sherpa-onnx 解压后的模型目录）一键导入。
// 按目录内容放置到用户模型库（faster-whisper/<名> 或 sherpa/<名>），已有同名目录则跳过，不覆盖。
void MainWindow::onImportModelFolder() {
    const QString dir = QFileDialog::getExistingDirectory(this, ui::tr("选择解压/下载后的模型文件夹（含 model.bin 或 tokens.txt / *-encoder.onnx）"), QDir::homePath());
    if (dir.isEmpty()) return;
    const QFileInfo fi(dir);
    const QString srcName = fi.fileName();
    const QString targetRoot = QString::fromStdString(echolrc::defaultUserModelsDir());
    std::error_code ec;
    const fs::path src = fs::u8path(QFile::encodeName(dir).toStdString());
    const bool isFaster = fs::is_regular_file(src / "model.bin", ec);
    const bool isSherpa = fs::is_regular_file(src / "tokens.txt", ec) || fs::exists(src / "base-encoder.onnx", ec) ||
                          fs::exists(src / "base-encoder.int8.onnx", ec);
    const bool isWhisperDir = fs::exists(src / "ggml-tiny-q5_1.bin", ec) || fs::exists(src / "ggml-tiny.bin", ec) || fs::exists(src / "ggml-base.bin", ec);
    fs::path base = fs::u8path(QFile::encodeName(targetRoot).toStdString());
    fs::path target;
    if (isFaster) target = base / "faster-whisper" / srcName.toStdString();
    else if (isSherpa) target = base / "sherpa" / srcName.toStdString();
    else if (isWhisperDir) target = base;  // 散落的 ggml 文件直接落入模型库根
    else {
        QMessageBox::warning(this, ui::tr("无法识别的模型文件夹"),
                             ui::tr("该文件夹既不含 faster-whisper 的 model.bin，也不含 sherpa-onnx 的 tokens.txt / *-encoder.onnx 或 ggml-*.bin。\n请选择正确的模型目录。"));
        return;
    }
    if (isWhisperDir) {
        // 该目录可能包含多个 ggml-*.bin，逐个导入（同名不覆盖）
        QApplication::setOverrideCursor(Qt::WaitCursor);
        for (const auto &p : {"ggml-tiny-q5_1.bin", "ggml-tiny.bin", "ggml-base.bin", "ggml-small.bin", "ggml-medium.bin", "ggml-large-v3-turbo-q5_0.bin", "ggml-large-v2.bin", "ggml-large-v3.bin"}) {
            std::error_code e2;
            fs::path f = src / p;
            if (!fs::is_regular_file(f, e2)) continue;
            fs::path dst = base / f.filename();
            if (!fs::exists(dst, e2)) fs::copy_file(f, dst, e2);
        }
        QApplication::restoreOverrideCursor();
    } else {
        if (fs::exists(target, ec)) {
            QMessageBox::information(this, ui::tr("模型已存在"),
                                     (ui::english()
                                          ? QString::fromStdString("The destination already exists — no need to import again:\n" + target.u8string() +
                                                                   "\n\nTo update it, delete that folder in your file manager and try again.")
                                          : QString::fromStdString("目标目录已存在，无需重复导入：\n" + target.u8string() +
                                                                   "\n\n若需更新，请先在资源管理器中删除该目录后重试。")));
            return;
        }
        QApplication::setOverrideCursor(Qt::WaitCursor);
        fs::create_directories(target.parent_path(), ec);
        fs::copy(src, target, fs::copy_options::recursive, ec);
        QApplication::restoreOverrideCursor();
        if (ec) {
            QMessageBox::warning(this, ui::tr("导入模型文件夹失败"), QString::fromStdString(ec.message()));
            return;
        }
    }
    refreshModels();
    if (!isWhisperDir) {
        const QString autoPath = defaultModelForEngine(selectedEngine());
        const int idx = autoPath.isEmpty() ? -1 : modelCombo_->findData(autoPath);
        if (idx >= 0) modelCombo_->setCurrentIndex(idx);
        onEngineChanged();
    }
    QMessageBox::information(this, ui::tr("模型文件夹已导入"),
                             ui::english()
                                 ? QString::fromStdString("Imported into the user model library:\n" + targetRoot.toStdString() + "\n\nYou can select it in the model drop-down now.")
                                 : QString::fromStdString("已导入到用户模型库：\n" + targetRoot.toStdString() + "\n\n可立即在本地模型下拉框中选择使用。"));
}

uint64_t MainWindow::selectedTaskId() const {
    auto *item = taskList_->currentItem();
    if (!item) return 0;
    return item->data(Qt::UserRole).toULongLong();
}

void MainWindow::refreshTaskList(const QueueSnapshot &snap) {
    const uint64_t selected = selectedTaskId();
    taskList_->blockSignals(true);
    taskList_->clear();
    for (const auto &t : snap.tasks) {
        const QString name = QString::fromStdString(fs::u8path(t.inputPath).filename().u8string());
        QString line1 = name;
        QString line2 = statusText(t.state) + QStringLiteral(" · ") + QString::fromStdString(t.message);
        if (t.state == TaskState::Running) line2 += QStringLiteral("  %1%").arg(t.progress);
        if (t.state == TaskState::Done) line2 = ui::tr("已完成 · %1 句 · 点击校对").arg(t.segments.size());
        auto *item = new QListWidgetItem(QStringLiteral("%1\n%2").arg(line1, line2));
        item->setData(Qt::UserRole, QVariant::fromValue<qulonglong>(t.id));
        item->setSizeHint(QSize(10, 58));
        if (t.state == TaskState::Done) item->setForeground(ui::color(ui::Tone::SuccessText));
        else if (t.state == TaskState::Failed) item->setForeground(ui::color(ui::Tone::Danger));
        else if (t.state == TaskState::Running) item->setForeground(ui::color(ui::Tone::PillText));
        taskList_->addItem(item);
        if (t.id == selected) taskList_->setCurrentItem(item);
    }
    taskList_->blockSignals(false);
    queueSummary_->setText(ui::tr("%1 个任务 · 完成 %2 · 失败 %3").arg(snap.total).arg(snap.completed).arg(snap.failed));
    startButton_->setEnabled(snap.pending > 0 || snap.active > 0);
    pauseButton_->setText(snap.paused ? ui::tr("继续") : ui::tr("暂停"));
    pauseButton_->setEnabled(snap.running || snap.paused || snap.active > 0);
}

void MainWindow::applySnapshot(const QueueSnapshot &snap) {
    lastSnapshot_ = snap;
    refreshTaskList(snap);
    if (snap.active > 0) {
        int progress = 0;
        QString msg;
        for (const auto &t : snap.tasks) {
            if (t.state == TaskState::Running) {
                progress = t.progress;
                msg = QString::fromStdString(t.message);
                break;
            }
        }
        currentProgress_->setValue(progress);
    } else if (snap.total > 0 && snap.pending == 0) {
        currentProgress_->setValue(100);
    }
    // 如果编辑器当前任务有更新，刷新其内容
    if (currentTaskId_ != 0) {
        for (const auto &t : snap.tasks) {
            if (t.id == currentTaskId_) {
                loadTaskIntoEditor(currentTaskId_);
                break;
            }
        }
    }
    if (snap.total > 0 && snap.pending == 0 && snap.active == 0) {
        startButton_->setText(ui::tr("▶ 开始识别"));
    } else if (snap.active > 0 || snap.pending > 0) {
        startButton_->setText(ui::tr("▶ 开始识别"));
    }
}

void MainWindow::loadTaskIntoEditor(uint64_t id) {
    TaskItem item;
    bool found = false;
    for (const auto &t : lastSnapshot_.tasks) {
        if (t.id == id) {
            item = t;
            found = true;
            break;
        }
    }
    if (!found) {
        const auto snap = queue_.snapshot();
        lastSnapshot_ = snap;
        for (const auto &t : snap.tasks) {
            if (t.id == id) {
                item = t;
                found = true;
                break;
            }
        }
    }
    if (!found) return;
    currentTaskId_ = id;
    loadingEditor_ = true;
    editorTitle_->setText(QString::fromStdString(fs::u8path(item.inputPath).filename().u8string()));
    if (item.state == TaskState::Done) {
        editorMeta_->setText(ui::tr("%1 句 · 时长 %2 · 双击单元格可校对").arg(item.segments.size()).arg(formatTime(item.duration)));
    } else {
        editorMeta_->setText(QStringLiteral("%1 · %2").arg(statusText(item.state), QString::fromStdString(item.message)));
    }
    nowPlayingLabel_->setText(QString::fromStdString(fs::u8path(item.inputPath).filename().u8string()));
    timeline_->setDuration(item.duration);
    timeline_->setSegments(item.segments);
    refreshEditorTable(item.segments);
    detailLabel_->setText(item.state == TaskState::Done
                              ? ui::tr("输出：%1").arg(QString::fromStdString([&]() {
                                    QStringList list;
                                    for (const auto &f : item.outputFiles) list << QString::fromStdString(f);
                                    return list.join("\n").toStdString();
                                }()))
                              : QString::fromStdString(item.error.empty() ? item.message : item.error));
    loadingEditor_ = false;
    // 若正在播放另一个文件，切换时停止
    if (playingPath_ != QString::fromStdString(item.inputPath)) {
        player_->stop();
        playingPath_.clear();
    }
}

void MainWindow::refreshEditor() {
    if (currentTaskId_ == 0) {
        loadingEditor_ = true;
        segmentTable_->setRowCount(0);
        loadingEditor_ = false;
        timeline_->setSegments({});
        timeline_->setDuration(0);
        editorTitle_->setText(ui::tr("歌词与时间轴校对"));
        editorMeta_->setText(ui::tr("添加音频并识别后在此校对"));
        nowPlayingLabel_->setText(ui::tr("未加载音频"));
        nowPlayingLabel_->setToolTip(QString());
        positionSlider_->setValue(0);
        return;
    }
    // 从当前快照取出最新内容
    for (const auto &t : lastSnapshot_.tasks) {
        if (t.id == currentTaskId_) {
            loadTaskIntoEditor(currentTaskId_);
            break;
        }
    }
}

void MainWindow::refreshEditorTable(const std::vector<Segment> &segments) {
    loadingEditor_ = true;
    segmentTable_->setRowCount(static_cast<int>(segments.size()));
    for (int i = 0; i < static_cast<int>(segments.size()); ++i) {
        const auto &s = segments[static_cast<std::size_t>(i)];
        auto *startItem = new QTableWidgetItem(formatTime(s.start));
        auto *endItem = new QTableWidgetItem(formatTime(s.end));
        auto *durItem = new QTableWidgetItem(formatTime(std::max(0.0, s.end - s.start)));
        durItem->setFlags(durItem->flags() & ~Qt::ItemIsEditable);
        auto *textItem = new QTableWidgetItem(QString::fromStdString(s.text));
        startItem->setData(Qt::UserRole, s.start);
        endItem->setData(Qt::UserRole, s.end);
        segmentTable_->setItem(i, 0, startItem);
        segmentTable_->setItem(i, 1, endItem);
        segmentTable_->setItem(i, 2, durItem);
        segmentTable_->setItem(i, 3, textItem);
    }
    loadingEditor_ = false;
}

void MainWindow::onSegmentCellChanged(int row, int column) {
    if (loadingEditor_ || currentTaskId_ == 0) return;
    if (row < 0 || row >= segmentTable_->rowCount()) return;
    auto segs = segmentsFromTable();
    if (segs.empty()) return;
    auto normalizeTimeText = [](const QString &text, bool *ok) -> double {
        // 支持 mm:ss.xxx、hh:mm:ss.xxx 或纯秒数
        static const QRegularExpression re(QStringLiteral("^(?:(\\d+):)?(\\d{1,2}):(\\d{1,2}(?:\\.\\d+)?)$"));
        auto m = re.match(text.trimmed());
        if (m.hasMatch()) {
            double v = m.captured(1).isEmpty() ? 0.0 : m.captured(1).toDouble() * 3600.0;
            v += m.captured(2).toDouble() * 60.0 + m.captured(3).toDouble();
            *ok = true;
            return v;
        }
        bool num = false;
        double v = text.trimmed().toDouble(&num);
        *ok = num;
        return v;
    };
    if (column == 0 || column == 1) {
        bool ok = false;
        double value = normalizeTimeText(segmentTable_->item(row, column)->text(), &ok);
        if (ok) {
            if (column == 0) {
                if (value > segs[row].end) value = std::max(0.0, segs[row].end - 0.05);
                segs[row].start = value;
            } else {
                if (value < segs[row].start) value = segs[row].start + 0.05;
                segs[row].end = value;
            }
        }
    } else if (column == 3) {
        // segmentsFromTable 已经读取最新文本
    }
    normalizeSegments(segs, [&]() {
        for (const auto &t : lastSnapshot_.tasks)
            if (t.id == currentTaskId_) return t.duration;
        return 0.0;
    }());
    queue_.setTaskSegments(currentTaskId_, segs);
    for (const auto &t : lastSnapshot_.tasks) {
        if (t.id == currentTaskId_) {
            timeline_->setSegments(segs);
            refreshEditorTable(segs);
            break;
        }
    }
}

std::vector<Segment> MainWindow::segmentsFromTable() const {
    std::vector<Segment> segs;
    auto parseTime = [](const QString &text) -> double {
        static const QRegularExpression re(QStringLiteral("^(?:(\\d+):)?(\\d{1,2}):(\\d{1,2}(?:\\.\\d+)?)$"));
        auto m = re.match(text.trimmed());
        if (m.hasMatch()) {
            double v = m.captured(1).isEmpty() ? 0.0 : m.captured(1).toDouble() * 3600.0;
            return v + m.captured(2).toDouble() * 60.0 + m.captured(3).toDouble();
        }
        return text.trimmed().toDouble();
    };
    for (int i = 0; i < segmentTable_->rowCount(); ++i) {
        Segment s;
        if (!segmentTable_->item(i, 0) || !segmentTable_->item(i, 1) || !segmentTable_->item(i, 3)) continue;
        s.start = parseTime(segmentTable_->item(i, 0)->text());
        s.end = parseTime(segmentTable_->item(i, 1)->text());
        s.text = segmentTable_->item(i, 3)->text().toStdString();
        segs.push_back(s);
    }
    return segs;
}

void MainWindow::onSegmentSelectionChanged() {
    const int row = segmentTable_->currentRow();
    timeline_->setSelected(row);
    if (row >= 0 && !loadingEditor_) {
        const auto segs = segmentsFromTable();
        if (row < static_cast<int>(segs.size()) && player_->duration() > 0) {
            // 仅定位，不自动改变播放状态
        }
    }
}

void MainWindow::onTimelineClicked(int index) {
    if (index >= 0 && index < segmentTable_->rowCount()) {
        segmentTable_->selectRow(index);
        segmentTable_->scrollToItem(segmentTable_->item(index, 0));
    }
}

void MainWindow::onMerge() {
    if (currentTaskId_ == 0) return;
    int row = segmentTable_->currentRow();
    if (row < 0) row = 0;
    if (!queue_.mergeTask(currentTaskId_, static_cast<std::size_t>(row))) {
        statusBar()->showMessage(ui::tr("当前句已是最后一句，无法合并"), 3000);
        return;
    }
    lastSnapshot_ = queue_.snapshot();
    refreshEditor();
}

void MainWindow::onSplit() {
    if (currentTaskId_ == 0) return;
    int row = segmentTable_->currentRow();
    if (row < 0) row = 0;
    auto segs = segmentsFromTable();
    if (row >= static_cast<int>(segs.size())) return;
    double mid = (segs[row].start + segs[row].end) / 2.0;
    if (!queue_.splitTask(currentTaskId_, static_cast<std::size_t>(row), mid)) {
        statusBar()->showMessage(ui::tr("该句文本过短或时间无效，无法拆分"), 3000);
        return;
    }
    lastSnapshot_ = queue_.snapshot();
    refreshEditor();
}

void MainWindow::onShift(double seconds) {
    if (currentTaskId_ == 0 || std::fabs(seconds) < 1e-9) return;
    if (!queue_.shiftTask(currentTaskId_, seconds)) return;
    lastSnapshot_ = queue_.snapshot();
    refreshEditor();
    statusBar()->showMessage(ui::tr("时间轴已整体偏移 %1 秒（记得重新导出）").arg(seconds), 4000);
}

void MainWindow::onExportFile() {
    if (currentTaskId_ == 0) return;
    std::string err;
    if (!queue_.reexportTask(currentTaskId_, &err)) {
        QMessageBox::warning(this, ui::tr("导出失败"), QString::fromStdString(err));
        return;
    }
    lastSnapshot_ = queue_.snapshot();
    refreshEditor();
    statusBar()->showMessage(ui::tr("已按修改后的歌词重新导出"), 4000);
}

void MainWindow::onExportToDir() {
    if (currentTaskId_ == 0) {
        QMessageBox::information(this, ui::tr("导出"), ui::tr("请先选择一个已识别的任务"));
        return;
    }
    const QString dir = QFileDialog::getExistingDirectory(this, ui::tr("选择导出目录"), QDir::homePath());
    if (dir.isEmpty()) return;
    TaskItem item;
    for (const auto &t : lastSnapshot_.tasks)
        if (t.id == currentTaskId_) item = t;
    if (item.segments.empty()) {
        QMessageBox::information(this, ui::tr("导出"), ui::tr("当前任务尚未识别完成"));
        return;
    }
    ExportOptions eo;
    eo.outputDir = QFile::encodeName(dir).toStdString();
    eo.formats = item.formats;
    eo.embedMp3 = false;  // 导出到其他目录时不修改原音频标签
    eo.backup = false;
    eo.metadata.title = QString::fromStdString(fs::u8path(item.inputPath).stem().u8string()).toStdString();
    ExportResult r = exportOutputs(item.inputPath, item.segments, eo);
    if (!r.ok) {
        QMessageBox::warning(this, ui::tr("导出失败"), QString::fromStdString(r.error));
        return;
    }
    statusBar()->showMessage(ui::tr("已导出 %1 个文件到 %2").arg(r.files.size()).arg(dir), 5000);
}

void MainWindow::onLoadLrc() {
    const QString file = QFileDialog::getOpenFileName(this, ui::tr("导入 LRC 歌词"), QDir::homePath(),
                                                      ui::tr("LRC 歌词 (*.lrc);;所有文件 (*)"));
    if (file.isEmpty()) return;
    bool ok = false;
    const std::string text = readTextFile(QFile::encodeName(file).toStdString(), &ok);
    if (!ok) {
        QMessageBox::warning(this, ui::tr("导入失败"), ui::tr("无法读取该 LRC 文件"));
        return;
    }
    auto segs = parseLrc(text);
    if (segs.empty()) {
        QMessageBox::information(this, ui::tr("导入 LRC"), ui::tr("文件中没有可解析的时间轴歌词（[mm:ss.xx] 行）"));
        return;
    }
    uint64_t id = queue_.addSegments(QFile::encodeName(file).toStdString(), segs);
    auto snap = queue_.snapshot();
    lastSnapshot_ = snap;
    refreshTaskList(snap);
    for (int i = 0; i < taskList_->count(); ++i) {
        if (taskList_->item(i)->data(Qt::UserRole).toULongLong() == id) {
            taskList_->setCurrentRow(i);
            break;
        }
    }
    statusBar()->showMessage(ui::tr("已载入 LRC：%1 句，可继续校对并重新导出").arg(segs.size()), 4000);
}

void MainWindow::onPlayPause() {
    if (currentTaskId_ == 0) return;
    std::string path;
    for (const auto &t : lastSnapshot_.tasks)
        if (t.id == currentTaskId_) path = t.inputPath;
    if (path.empty()) return;
    const QString qpath = QString::fromStdString(path);
    if (player_->playbackState() == QMediaPlayer::PlayingState) {
        player_->pause();
        playButton_->setText(QStringLiteral("▶"));
        return;
    }
    if (playingPath_ != qpath) {
        player_->setSource(QUrl::fromLocalFile(qpath));
        playingPath_ = qpath;
    }
    player_->play();
    playButton_->setText(QStringLiteral("❚❚"));
}

void MainWindow::onPlayerPosition(qint64 position) {
    if (positionSlider_->isSliderDown()) return;
    const qint64 dur = player_->duration();
    if (dur > 0) positionSlider_->setValue(static_cast<int>(position * 1000 / dur));
    if (auto *clock = centralWidget()->findChild<QLabel *>("clockLabel")) {
        clock->setText(QString("%1 / %2").arg(formatTime(position / 1000.0).left(5), formatTime(dur / 1000.0).left(5)));
    }
    // 更新播放头在时间轴的反向联动（仅选中，不改变用户编辑）
    const double t = position / 1000.0;
    const auto segs = timeline_->segments();
    for (std::size_t i = 0; i < segs.size(); ++i) {
        if (t >= segs[i].start && t <= segs[i].end) {
            if (timeline_->selected() != static_cast<int>(i)) timeline_->setSelected(static_cast<int>(i));
            break;
        }
    }
}

void MainWindow::onPlayerDuration(qint64 duration) {
    if (duration <= 0) return;
    if (timeline_->segments().empty()) timeline_->setDuration(duration / 1000.0);
}

void MainWindow::onDiagnostics() {
    auto d = diagnostics();
    QString text = QStringLiteral(
                       "版本：%1\n平台：%2\nCPU 逻辑线程：%3\nwhisper.cpp 推理：%4\nTagLib：%5\nFFmpeg：%6\n模型目录：%7\n"
                       "\n设备建议：%8\n%9\n\n隐私：本软件不发起任何网络请求，识别、导出与标签写入全部在本机完成。")
                       .arg(QString::fromStdString(d.version), QString::fromStdString(d.platform))
                       .arg(d.cpuThreads)
                       .arg(d.whisperEnabled ? ui::tr("已启用") : ui::tr("未启用"))
                       .arg(d.taglibEnabled ? ui::tr("已启用") : ui::tr("未启用"))
                       .arg(QString::fromStdString(d.ffmpegPath.empty() ? "未找到" : d.ffmpegPath))
                       .arg(QString::fromStdString(modelsDir()))
                       .arg(QString::fromStdString(recommendForDevice().deviceSummary),
                            QString::fromStdString(recommendForDevice().tierHint));
    if (ui::english()) text = diagnosticsTextEn();
    QMessageBox::information(this, ui::tr("环境诊断"), text);
}

void MainWindow::onAbout() {
    QMessageBox::about(this, ui::tr("关于 EchoLRC"),
                       ui::english()
                           ? QString::fromStdString("<h3>EchoLRC " + std::string(kVersion) +
                                                    "</h3><p>Offline cross-platform audio transcription &amp; lyrics tool.</p>"
                                                    "<p>Fully local: no cloud API, no account, no telemetry; audio, text and models stay on this machine.</p>"
                                                    "<p>Released under GPL-3.0; bundles whisper.cpp (MIT), TagLib (MPL-2.0 / LGPL-2.1), "
                                                    "utfcpp (Boost), nlohmann/json (MIT), sherpa-onnx (Apache-2.0), ONNX Runtime (MIT), "
                                                    "faster-whisper/CTranslate2 (MIT), miniz (MIT). FFmpeg follows its own licence.</p>")
                           : QString::fromStdString("<h3>EchoLRC " + std::string(kVersion) +
                                                    "</h3><p>离线跨平台音频转文字 &amp; 歌词生成工具。</p>"
                                                    "<p>纯本地运行：无云端接口、无账号、无数据埋点；音频、文本、模型均只保存在本机。</p>"
                                                    "<p>本程序以 GPL-3.0 发布；内置 whisper.cpp（MIT）、TagLib（MPL-2.0 / LGPL-2.1）、"
                                                    "utfcpp（Boost）、nlohmann/json（MIT）、sherpa-onnx（Apache-2.0）、ONNX Runtime（MIT）、"
                                                    "faster-whisper/CTranslate2（MIT）、miniz（MIT）。FFmpeg 遵循其各自许可。</p>"));
}

void MainWindow::dragEnterEvent(QDragEnterEvent *event) {
    if (event->mimeData()->hasUrls()) event->acceptProposedAction();
}

void MainWindow::dropEvent(QDropEvent *event) {
    int added = 0;
    int folders = 0;
    for (const QUrl &url : event->mimeData()->urls()) {
        if (!url.isLocalFile()) continue;
        const QString p = url.toLocalFile();
        QFileInfo info(p);
        if (info.isDir()) {
            auto files = queue_.addFolder(QFile::encodeName(p).toStdString(), true);
            added += static_cast<int>(files.size());
            ++folders;
        } else {
            std::string err;
            if (queue_.addFile(QFile::encodeName(p).toStdString(), &err)) ++added;
        }
    }
    statusBar()->showMessage(ui::tr("拖入添加：%1 个音频文件%2").arg(added).arg(folders ? ui::tr("（来自 %1 个文件夹）").arg(folders) : QString()), 4000);
    applySnapshot(queue_.snapshot());
    event->acceptProposedAction();
}

void MainWindow::loadAudioForTest(const QString &audioPath) {
    std::string err;
    if (!queue_.addFile(audioPath.toStdString(), &err)) {
        statusBar()->showMessage(QString::fromStdString(err), 5000);
        return;
    }
    lastSnapshot_ = queue_.snapshot();
    refreshTaskList(lastSnapshot_);
    if (taskList_->count() > 0) taskList_->setCurrentRow(taskList_->count() - 1);
}

void MainWindow::prepareScreenshotForTest() {
    // 允许截图测试传入窗口尺寸（ECHOLRC_UI_WINDOW=WxH），检验窗口化/窄宽度下文字不被遮挡
    {
        const QString spec = qEnvironmentVariable("ECHOLRC_UI_WINDOW");
        const QStringList wh = spec.split('x');
        if (wh.size() == 2) {
            bool ok1 = false, ok2 = false;
            const int w = wh[0].toInt(&ok1), h = wh[1].toInt(&ok2);
            if (ok1 && ok2 && w >= 860 && h >= 560) resize(w, h);
        }
    }
    // 使用内置示例分段展示时间轴与编辑表的版式（不写任何文件）
    std::vector<Segment> demo = {
        {0.0, 2.6, "晚风轻轻吹过安静的街道"},
        {2.8, 5.9, "路灯把影子拉得很长很长"},
        {6.2, 9.4, "我把今天写成一首歌"},
        {9.8, 13.5, "唱给每一个晚归的人听"},
    };
    uint64_t id = queue_.addSegments("demo-lyrics.lrc", demo);
    lastSnapshot_ = queue_.snapshot();
    refreshTaskList(lastSnapshot_);
    for (int i = 0; i < taskList_->count(); ++i) {
        if (taskList_->item(i)->data(Qt::UserRole).toULongLong() == id) {
            taskList_->setCurrentRow(i);
            break;
        }
    }
    timeline_->setSelected(1);
    if (segmentTable_->rowCount() > 1) segmentTable_->selectRow(1);
}

void MainWindow::updateTransport() {
    playButton_->setText(player_->playbackState() == QMediaPlayer::PlayingState ? QStringLiteral("❚❚") : QStringLiteral("▶"));
    if (currentTaskId_ == 0) {
        nowPlayingLabel_->setText(ui::tr("未加载音频"));
        positionSlider_->setValue(0);
    }
}

void MainWindow::closeEvent(QCloseEvent *event) {
    if (queue_.snapshot().active > 0) {
        auto ret = QMessageBox::question(this, ui::tr("正在识别"),
                                         ui::tr("还有任务正在识别。退出将取消当前任务，确定退出吗？"));
        if (ret != QMessageBox::Yes) {
            event->ignore();
            return;
        }
    }
    saveLayoutState();
    if (player_) player_->stop();
    queue_.clear(true);
    event->accept();
}
