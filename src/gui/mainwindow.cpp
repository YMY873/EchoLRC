// EchoLRC 桌面端主窗口实现
#include "mainwindow.h"

#include "timelineview.h"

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
#include <QUrl>
#include <QVBoxLayout>
#include <QTimer>
#include <QWhatsThis>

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
    g.setColorAt(0.0, QColor("#3E7BFA"));
    g.setColorAt(1.0, QColor("#233E9E"));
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
    p.setPen(QPen(QColor("#24335A"), 4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.drawLine(QPointF(94, 87), QPointF(94, 94));
    p.drawLine(QPointF(94, 94), QPointF(100, 98));
    return QIcon(pix);
}

QString appStyleSheet() {
    return QStringLiteral(R"QSS(
QWidget { font-family: 'Microsoft YaHei UI', 'Noto Sans CJK SC', 'PingFang SC', sans-serif; font-size: 13px; color: #E6ECF7; }
QMainWindow, QDialog { background: #0B1018; }
QMenuBar { background: #0E141F; color: #B8C4D8; padding: 3px 6px; }
QMenuBar::item:selected { background: #1C2A42; border-radius: 4px; }
QMenu { background: #131B29; border: 1px solid #24324A; padding: 6px; }
QMenu::item { padding: 6px 24px 6px 14px; border-radius: 4px; }
QMenu::item:selected { background: #243C66; }
QToolTip { background: #172133; color: #DCE6F8; border: 1px solid #2A3E63; padding: 5px 8px; border-radius: 4px; }
QGroupBox { border: 1px solid #1F2B40; border-radius: 10px; margin-top: 14px; padding: 14px 10px 10px 10px; background: #101825; }
QGroupBox::title { subcontrol-origin: margin; left: 12px; padding: 0 6px; color: #8FA4C7; font-weight: 600; }
QPushButton { background: #1A2540; color: #DCE6F8; border: 1px solid #2A3B5C; border-radius: 7px; padding: 6px 12px; min-height: 20px; }
QPushButton:hover { background: #223354; border-color: #3D5B92; }
QPushButton:pressed { background: #16223A; }
QPushButton:disabled { color: #57657A; background: #131A27; border-color: #1B2434; }
QPushButton#primaryButton { background: #3E7BFA; border: 1px solid #5C92FF; color: #FFFFFF; font-weight: 600; }
QPushButton#primaryButton:hover { background: #4C87FF; }
QPushButton#primaryButton:disabled { background: #2B3A5A; color: #7C8AA4; border-color: #2B3A5A; }
QPushButton#playButton { background: #1B2E4E; border: 1px solid #335480; border-radius: 17px; min-width: 34px; max-width: 34px; min-height: 34px; max-height: 34px; font-size: 13px; padding: 0; }
QPushButton#playButton:hover { background: #26426F; }
QComboBox, QSpinBox, QDoubleSpinBox, QLineEdit { background: #0E1622; border: 1px solid #243349; border-radius: 6px; padding: 5px 8px; min-height: 20px; color: #E6ECF7; selection-background-color: #3E7BFA; }
QComboBox:hover, QSpinBox:hover, QDoubleSpinBox:hover { border-color: #3C5A8C; }
QComboBox::drop-down { border: none; width: 22px; }
QComboBox QAbstractItemView { background: #131C2B; border: 1px solid #2A3B5C; selection-background-color: #25406B; outline: 0; }
QCheckBox { spacing: 6px; color: #C3D0E4; }
QCheckBox::indicator { width: 16px; height: 16px; border-radius: 4px; border: 1px solid #334A6E; background: #0E1622; }
QCheckBox::indicator:checked { background: #3E7BFA; border-color: #6A9BFF; image: url(:/qt-project.org/styles/commonstyle/images/standardbutton-apply-16.png); }
QListWidget { background: #0D1420; border: 1px solid #1E2C42; border-radius: 8px; outline: 0; padding: 4px; }
QListWidget::item { padding: 8px 10px; border-radius: 6px; margin: 2px; }
QListWidget::item:selected { background: #1F3354; color: #FFFFFF; border: 1px solid #3B5A8F; }
QListWidget::item:hover:!selected { background: #162235; }
QTableWidget { background: #0D1420; alternate-background-color: #0F1726; border: 1px solid #1E2C42; border-radius: 8px; gridline-color: #172235; outline: 0; }
QTableWidget::item { padding: 5px 6px; }
QTableWidget::item:selected { background: #1F3A66; color: #FFFFFF; }
QHeaderView::section { background: #121B2B; color: #8FA4C7; border: none; border-bottom: 1px solid #22314A; padding: 6px; font-weight: 600; }
QProgressBar { background: #0E1622; border: 1px solid #22314A; border-radius: 6px; text-align: center; color: #C9D8F0; min-height: 16px; }
QProgressBar::chunk { border-radius: 5px; background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #2D6BEB, stop:1 #59A0FF); }
QSlider::groove:horizontal { height: 4px; background: #1E2C42; border-radius: 2px; }
QSlider::handle:horizontal { background: #6BA0FF; width: 12px; margin: -5px 0; border-radius: 6px; }
QSlider::sub-page:horizontal { background: #3E7BFA; border-radius: 2px; }
QScrollArea { border: none; background: transparent; }
QScrollBar:vertical { background: #0D1420; width: 10px; margin: 0; }
QScrollBar::handle:vertical { background: #263A58; border-radius: 5px; min-height: 30px; }
QScrollBar::add-line, QScrollBar::sub-line { height: 0; }
QStatusBar { background: #0A0F17; color: #7F91AD; border-top: 1px solid #172235; }
QLabel#brandTitle { font-size: 19px; font-weight: 700; color: #F2F6FF; }
QLabel#brandSub { color: #7F91AD; font-size: 11px; }
QLabel#featurePill { background: #11263E; color: #7FB6FF; border: 1px solid #1B3C62; border-radius: 9px; padding: 2px 8px; font-size: 11px; }
QLabel#muted { color: #7F91AD; }
QLabel#clockLabel { color: #7F91AD; }
QLabel#editorTitle { font-size: 15px; font-weight: 600; color: #EAF1FF; }
QLabel#sectionTitle { font-size: 13px; font-weight: 600; color: #B7C7E0; }
QLabel#recommendPill { background: #142A22; color: #8DE1B0; border: 1px solid #1F4537; border-radius: 8px; padding: 3px 8px; }
QFrame#card { background: #101825; border: 1px solid #1D2B40; border-radius: 12px; }
QFrame#divider { background: #1C2940; max-height: 1px; border: none; }
)QSS");
}

QString statusText(TaskState s) {
    switch (s) {
        case TaskState::Pending: return QStringLiteral("待处理");
        case TaskState::Running: return QStringLiteral("识别中");
        case TaskState::Done: return QStringLiteral("已完成");
        case TaskState::Failed: return QStringLiteral("失败");
        case TaskState::Cancelled: return QStringLiteral("已取消");
        case TaskState::Paused: return QStringLiteral("已暂停");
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

}  // namespace

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent) {
    setWindowTitle(QStringLiteral("EchoLRC · 离线音频转文字与歌词生成"));
    setWindowIcon(makeAppIcon());
    setMinimumSize(1180, 760);
    resize(1420, 880);
    setAcceptDrops(true);
    setStyleSheet(appStyleSheet());

    player_ = std::make_unique<QMediaPlayer>(this);
    audioOutput_ = std::make_unique<QAudioOutput>(this);
    player_->setAudioOutput(audioOutput_.get());
    audioOutput_->setVolume(0.8f);

    buildUi();
    buildMenu();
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
    statusBar()->showMessage(QStringLiteral("就绪 · 完全离线运行，不上传任何音频或文本"));
}

MainWindow::~MainWindow() {
    if (player_) player_->stop();
    queue_.clear(true);
}

void MainWindow::buildMenu() {
    QMenu *file = menuBar()->addMenu(QStringLiteral("文件(&F)"));
    file->addAction(QStringLiteral("添加音频文件…"), this, &MainWindow::onAddFiles, QKeySequence("Ctrl+O"));
    file->addAction(QStringLiteral("添加文件夹…"), this, &MainWindow::onAddFolder, QKeySequence("Ctrl+Shift+O"));
    file->addAction(QStringLiteral("导入 LRC 继续校对…"), this, &MainWindow::onLoadLrc);
    file->addSeparator();
    file->addAction(QStringLiteral("从本地导入模型…"), this, &MainWindow::onImportModel);
    file->addAction(QStringLiteral("导入解压后的模型文件夹…"), this, &MainWindow::onImportModelFolder);
    file->addAction(QStringLiteral("导出当前结果到文件夹…"), this, &MainWindow::onExportToDir);
    file->addAction(QStringLiteral("重新导出当前文件…"), this, &MainWindow::onExportFile);
    file->addSeparator();
    file->addAction(QStringLiteral("退出"), this, &QWidget::close, QKeySequence("Ctrl+Q"));

    QMenu *edit = menuBar()->addMenu(QStringLiteral("编辑(&E)"));
    edit->addAction(QStringLiteral("合并所选句与下一句"), this, &MainWindow::onMerge, QKeySequence("Ctrl+M"));
    edit->addAction(QStringLiteral("拆分所选句（按时间中点）"), this, &MainWindow::onSplit, QKeySequence("Ctrl+K"));
    edit->addAction(QStringLiteral("时间轴整体 -0.5 秒"), this, [this]() { onShift(-0.5); });
    edit->addAction(QStringLiteral("时间轴整体 +0.5 秒"), this, [this]() { onShift(0.5); });

    QMenu *help = menuBar()->addMenu(QStringLiteral("帮助(&H)"));
    help->addAction(QStringLiteral("环境诊断…"), this, &MainWindow::onDiagnostics);
    help->addAction(QStringLiteral("关于 EchoLRC…"), this, &MainWindow::onAbout);
}

void MainWindow::buildUi() {
    auto *central = new QWidget(this);
    auto *root = new QVBoxLayout(central);
    root->setContentsMargins(14, 10, 14, 10);
    root->setSpacing(10);

    // 顶部品牌栏
    auto *brand = new QHBoxLayout();
    brand->setSpacing(10);
    auto *logo = new QLabel();
    logo->setPixmap(makeAppIcon().pixmap(36, 36));
    auto *titleBox = new QVBoxLayout();
    titleBox->setSpacing(0);
    auto *title = new QLabel(QStringLiteral("EchoLRC"));
    title->setObjectName("brandTitle");
    auto *sub = new QLabel(QStringLiteral("离线跨平台音频转文字 & 歌词生成 · 本地识别 · 不上传"));
    sub->setObjectName("brandSub");
    titleBox->addWidget(title);
    titleBox->addWidget(sub);
    brand->addWidget(logo);
    brand->addLayout(titleBox);
    brand->addStretch(1);
    for (const QString &pill : {QStringLiteral("● 零联网"), QStringLiteral("LRC / SRT / VTT / TXT"), QStringLiteral("ID3v2 SYLT")}) {
        auto *l = new QLabel(pill);
        l->setObjectName("featurePill");
        brand->addWidget(l);
    }
    root->addLayout(brand);

    // 主工作区：左侧任务列表 + 右侧参数与校对
    auto *mainSplit = new QSplitter(Qt::Horizontal);
    mainSplit->setHandleWidth(8);
    mainSplit->setChildrenCollapsible(false);

    // ---------- 左侧任务栏 ----------
    auto *leftCard = new QFrame();
    leftCard->setObjectName("card");
    auto *leftLay = new QVBoxLayout(leftCard);
    leftLay->setContentsMargins(12, 12, 12, 12);
    leftLay->setSpacing(8);
    auto *queueHeader = new QHBoxLayout();
    auto *queueTitle = new QLabel(QStringLiteral("任务队列"));
    queueTitle->setObjectName("sectionTitle");
    queueSummary_ = new QLabel(QStringLiteral("0 个任务"));
    queueSummary_->setObjectName("muted");
    queueHeader->addWidget(queueTitle);
    queueHeader->addStretch(1);
    queueHeader->addWidget(queueSummary_);
    leftLay->addLayout(queueHeader);

    auto *addRow = new QHBoxLayout();
    auto *addFilesBtn = new QPushButton(QStringLiteral("＋ 音频文件"));
    auto *addFolderBtn = new QPushButton(QStringLiteral("▤ 文件夹"));
    addFilesBtn->setToolTip(QStringLiteral("添加 MP3 / WAV / FLAC / M4A 文件，也可以直接拖入窗口"));
    addFolderBtn->setToolTip(QStringLiteral("递归添加文件夹内所有支持的音频"));
    connect(addFilesBtn, &QPushButton::clicked, this, &MainWindow::onAddFiles);
    connect(addFolderBtn, &QPushButton::clicked, this, &MainWindow::onAddFolder);
    addRow->addWidget(addFilesBtn);
    addRow->addWidget(addFolderBtn);
    leftLay->addLayout(addRow);

    taskList_ = new QListWidget();
    taskList_->setSelectionMode(QAbstractItemView::SingleSelection);
    taskList_->setMinimumWidth(320);
    taskList_->setToolTip(QStringLiteral("选中任务后可在右侧校对歌词时间轴与文本"));
    connect(taskList_, &QListWidget::itemSelectionChanged, this, [this]() {
        uint64_t id = selectedTaskId();
        if (id) loadTaskIntoEditor(id);
    });
    leftLay->addWidget(taskList_, 1);

    auto *ctrlRow = new QHBoxLayout();
    startButton_ = new QPushButton(QStringLiteral("▶ 开始识别"));
    startButton_->setObjectName("primaryButton");
    startButton_->setToolTip(QStringLiteral("开始处理队列。首次识别前请确认已选择本地模型"));
    pauseButton_ = new QPushButton(QStringLiteral("暂停"));
    pauseButton_->setToolTip(QStringLiteral("暂停后不再领取新任务；再次点击继续"));
    auto *clearBtn = new QPushButton(QStringLiteral("清空"));
    auto *removeBtn = new QPushButton(QStringLiteral("移除"));
    connect(startButton_, &QPushButton::clicked, this, &MainWindow::onStart);
    connect(pauseButton_, &QPushButton::clicked, this, &MainWindow::onPauseResume);
    connect(clearBtn, &QPushButton::clicked, this, &MainWindow::onClear);
    connect(removeBtn, &QPushButton::clicked, this, &MainWindow::onRemoveTask);
    ctrlRow->addWidget(startButton_);
    ctrlRow->addWidget(pauseButton_);
    ctrlRow->addStretch(1);
    ctrlRow->addWidget(removeBtn);
    ctrlRow->addWidget(clearBtn);
    leftLay->addLayout(ctrlRow);

    auto *progressRow = new QHBoxLayout();
    currentProgress_ = new QProgressBar();
    currentProgress_->setRange(0, 100);
    currentProgress_->setValue(0);
    currentProgress_->setFormat("%p%");
    progressRow->addWidget(currentProgress_);
    auto *progressLabel = new QLabel(QStringLiteral("当前进度"));
    progressLabel->setObjectName("muted");
    progressRow->addWidget(progressLabel);
    leftLay->addLayout(progressRow);

    auto *tip = new QLabel(QStringLiteral("歌词为 AI 初稿，建议人工校对后再发布。原文件写入歌词前会自动备份（*.bak）。"));
    tip->setWordWrap(true);
    tip->setObjectName("muted");
    leftLay->addWidget(tip);

    // ---------- 右侧：参数 + 播放器 + 时间轴 + 歌词表 ----------
    auto *right = new QWidget();
    auto *rightLay = new QVBoxLayout(right);
    rightLay->setContentsMargins(0, 0, 0, 0);
    rightLay->setSpacing(10);

    auto *settingsBox = new QGroupBox(QStringLiteral("识别参数"));
    auto *grid = new QGridLayout(settingsBox);
    grid->setHorizontalSpacing(10);
    grid->setVerticalSpacing(8);

    engineCombo_ = new QComboBox();
    for (const auto &e : listEngines()) engineCombo_->addItem(QString::fromStdString(e.name), QString::fromStdString(e.id));
    engineCombo_->setToolTip(QStringLiteral("由你手动选择推理引擎，程序不会自动切换或联网下载"));
    connect(engineCombo_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &MainWindow::onEngineChanged);
    modelCombo_ = new QComboBox();
    modelCombo_->setToolTip(QStringLiteral("模型来自本地模型目录；可点击右侧按钮导入任意本地模型"));
    auto *importBtn = new QPushButton(QStringLiteral("导入模型…"));
    connect(importBtn, &QPushButton::clicked, this, &MainWindow::onImportModel);
    languageCombo_ = new QComboBox();
    languageCombo_->setEditable(true);
    languageCombo_->addItems({"auto", "zh", "en", "yue", "ja", "ko", "fr", "de", "es", "ru"});
    languageCombo_->setToolTip(QStringLiteral("auto 为自动检测；也可手动输入 onnx 语言代码"));
    threadsSpin_ = new QSpinBox();
    threadsSpin_->setRange(0, 128);
    threadsSpin_->setSpecialValueText(QStringLiteral("自动"));
    threadsSpin_->setToolTip(QStringLiteral("0 = 自动使用全部 CPU 逻辑线程"));

    grid->addWidget(new QLabel(QStringLiteral("推理引擎")), 0, 0);
    grid->addWidget(engineCombo_, 0, 1);
    grid->addWidget(new QLabel(QStringLiteral("本地模型")), 0, 2);
    auto *modelRow = new QHBoxLayout();
    modelRow->addWidget(modelCombo_, 1);
    modelRow->addWidget(importBtn);
    grid->addLayout(modelRow, 0, 3);
    grid->addWidget(new QLabel(QStringLiteral("识别语言")), 1, 0);
    grid->addWidget(languageCombo_, 1, 1);
    grid->addWidget(new QLabel(QStringLiteral("CPU 线程")), 1, 2);
    grid->addWidget(threadsSpin_, 1, 3);

    engineHint_ = new QLabel();
    engineHint_->setObjectName("muted");
    engineHint_->setWordWrap(true);
    grid->addWidget(engineHint_, 2, 0, 1, 4);

    auto *recRow = new QHBoxLayout();
    auto *recTag = new QLabel(QStringLiteral("设备建议"));
    recTag->setObjectName("recommendPill");
    recommendLabel_ = new QLabel();
    recommendLabel_->setObjectName("muted");
    recommendLabel_->setWordWrap(true);
    recRow->addWidget(recTag);
    recRow->addWidget(recommendLabel_, 1);
    grid->addLayout(recRow, 3, 0, 1, 4);

    auto *advanced = new QHBoxLayout();
    auto *fmtLabel = new QLabel(QStringLiteral("导出格式"));
    fmtLabel->setObjectName("muted");
    fmtLrc_ = new QCheckBox("LRC");
    fmtSrt_ = new QCheckBox("SRT");
    fmtVtt_ = new QCheckBox("VTT");
    fmtTxt_ = new QCheckBox("TXT");
    embedCheck_ = new QCheckBox(QStringLiteral("MP3 内嵌歌词（USLT+SYLT）"));
    embedCheck_->setToolTip(QStringLiteral("把同步歌词写入 MP3 的 ID3v2 标签；写入前自动备份原文件"));
    backupCheck_ = new QCheckBox(QStringLiteral("写入前备份"));
    backupCheck_->setChecked(true);
    denoiseCheck_ = new QCheckBox(QStringLiteral("降噪"));
    denoiseCheck_->setToolTip(QStringLiteral("FFmpeg afftdn 降噪，适合噪声环境录音"));
    normalizeCheck_ = new QCheckBox(QStringLiteral("响度归一化"));
    normalizeCheck_->setToolTip(QStringLiteral("FFmpeg loudnorm 归一化响度"));
    gpuCheck_ = new QCheckBox(QStringLiteral("GPU 加速"));
    gpuCheck_->setToolTip(QStringLiteral("仅在使用支持 GPU 的 whisper.cpp 构建时生效；Android 请勿开启"));
    translateCheck_ = new QCheckBox(QStringLiteral("翻译为英文"));
    for (QCheckBox *c : {fmtLrc_, fmtSrt_, fmtVtt_, fmtTxt_})
        connect(c, &QCheckBox::toggled, this, &MainWindow::syncOptionsToQueue);
    for (QCheckBox *c : {embedCheck_, backupCheck_, denoiseCheck_, normalizeCheck_, gpuCheck_, translateCheck_})
        connect(c, &QCheckBox::toggled, this, &MainWindow::syncOptionsToQueue);
    advanced->addWidget(fmtLabel);
    advanced->addWidget(fmtLrc_);
    advanced->addWidget(fmtSrt_);
    advanced->addWidget(fmtVtt_);
    advanced->addWidget(fmtTxt_);
    advanced->addSpacing(12);
    advanced->addWidget(embedCheck_);
    advanced->addWidget(backupCheck_);
    advanced->addWidget(denoiseCheck_);
    advanced->addWidget(normalizeCheck_);
    advanced->addWidget(gpuCheck_);
    advanced->addWidget(translateCheck_);
    advanced->addStretch(1);
    grid->addLayout(advanced, 4, 0, 1, 4);

    rightLay->addWidget(settingsBox);

    // 播放器条
    auto *transport = new QFrame();
    transport->setObjectName("card");
    auto *trLay = new QHBoxLayout(transport);
    trLay->setContentsMargins(12, 8, 12, 8);
    trLay->setSpacing(10);
    playButton_ = new QPushButton(QStringLiteral("▶"));
    playButton_->setObjectName("playButton");
    playButton_->setToolTip(QStringLiteral("试听所选任务的音频（本地播放）"));
    connect(playButton_, &QPushButton::clicked, this, &MainWindow::onPlayPause);
    nowPlayingLabel_ = new QLabel(QStringLiteral("未加载音频"));
    nowPlayingLabel_->setMinimumWidth(180);
    nowPlayingLabel_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    positionSlider_ = new QSlider(Qt::Horizontal);
    positionSlider_->setRange(0, 1000);
    positionSlider_->setToolTip(QStringLiteral("拖动可跳转试听位置"));
    connect(positionSlider_, &QSlider::sliderReleased, this, [this]() {
        if (player_->duration() > 0) player_->setPosition(static_cast<qint64>(positionSlider_->value()) * player_->duration() / 1000);
    });
    auto *clockLabel = new QLabel(QStringLiteral("00:00 / 00:00"));
    clockLabel->setObjectName("clockLabel");
    clockLabel->setMinimumWidth(104);
    trLay->addWidget(playButton_);
    trLay->addWidget(nowPlayingLabel_);
    trLay->addWidget(positionSlider_, 1);
    trLay->addWidget(clockLabel);
    rightLay->addWidget(transport);

    // 时间轴
    auto *timelineHeader = new QHBoxLayout();
    auto *tlTitle = new QLabel(QStringLiteral("时间轴可视化"));
    tlTitle->setObjectName("sectionTitle");
    auto *tlHint = new QLabel(QStringLiteral("拖动播放器定位试听 · 点击字幕块选中微调"));
    tlHint->setObjectName("muted");
    timelineHeader->addWidget(tlTitle);
    timelineHeader->addWidget(tlHint);
    timelineHeader->addStretch(1);
    rightLay->addLayout(timelineHeader);
    timeline_ = new TimelineView();
    timeline_->setDuration(0);
    connect(timeline_, &TimelineView::segmentClicked, this, &MainWindow::onTimelineClicked);
    rightLay->addWidget(timeline_);

    // 歌词编辑表
    auto *editorBar = new QHBoxLayout();
    editorTitle_ = new QLabel(QStringLiteral("歌词与时间轴校对"));
    editorTitle_->setObjectName("editorTitle");
    editorMeta_ = new QLabel(QStringLiteral("添加音频并识别后在此校对"));
    editorMeta_->setObjectName("muted");
    editorBar->addWidget(editorTitle_);
    editorBar->addWidget(editorMeta_);
    editorBar->addStretch(1);
    auto *shiftLabel = new QLabel(QStringLiteral("整体偏移(秒)"));
    shiftLabel->setObjectName("muted");
    offsetSpin_ = new QDoubleSpinBox();
    offsetSpin_->setRange(-3600.0, 3600.0);
    offsetSpin_->setSingleStep(0.1);
    offsetSpin_->setDecimals(2);
    offsetSpin_->setToolTip(QStringLiteral("把全部句子的时间轴同时平移；用于校正整体时间漂移"));
    auto *shiftBtn = new QPushButton(QStringLiteral("应用偏移"));
    connect(shiftBtn, &QPushButton::clicked, this, [this]() { onShift(offsetSpin_->value()); });
    auto *mergeBtn = new QPushButton(QStringLiteral("合并下一句"));
    mergeBtn->setToolTip(QStringLiteral("把选中句与下一句合并（Ctrl+M）"));
    auto *splitBtn = new QPushButton(QStringLiteral("拆分"));
    splitBtn->setToolTip(QStringLiteral("按时间轴选中句的中点拆分为两句（Ctrl+K）"));
    connect(mergeBtn, &QPushButton::clicked, this, &MainWindow::onMerge);
    connect(splitBtn, &QPushButton::clicked, this, &MainWindow::onSplit);
    auto *reexportBtn = new QPushButton(QStringLiteral("重新导出"));
    reexportBtn->setToolTip(QStringLiteral("按修改后的歌词重新写出当前任务的所有格式"));
    connect(reexportBtn, &QPushButton::clicked, this, &MainWindow::onExportFile);
    editorBar->addWidget(shiftLabel);
    editorBar->addWidget(offsetSpin_);
    editorBar->addWidget(shiftBtn);
    editorBar->addSpacing(6);
    editorBar->addWidget(mergeBtn);
    editorBar->addWidget(splitBtn);
    editorBar->addWidget(reexportBtn);
    rightLay->addLayout(editorBar);

    segmentTable_ = new QTableWidget(0, 4);
    segmentTable_->setHorizontalHeaderLabels({QStringLiteral("开始"), QStringLiteral("结束"), QStringLiteral("时长"), QStringLiteral("歌词文本")});
    segmentTable_->verticalHeader()->setVisible(false);
    segmentTable_->verticalHeader()->setDefaultSectionSize(34);
    segmentTable_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    segmentTable_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    segmentTable_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    segmentTable_->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    segmentTable_->setAlternatingRowColors(true);
    segmentTable_->setSelectionBehavior(QAbstractItemView::SelectRows);
    segmentTable_->setSelectionMode(QAbstractItemView::SingleSelection);
    segmentTable_->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed | QAbstractItemView::SelectedClicked);
    segmentTable_->setToolTip(QStringLiteral("双击时间或歌词文本即可修改；提交后自动按规范整理（去重叠/修正顺序）"));
    connect(segmentTable_, &QTableWidget::cellChanged, this, &MainWindow::onSegmentCellChanged);
    connect(segmentTable_, &QTableWidget::itemSelectionChanged, this, &MainWindow::onSegmentSelectionChanged);
    rightLay->addWidget(segmentTable_, 1);

    detailLabel_ = new QLabel(QStringLiteral("暂无结果"));
    detailLabel_->setObjectName("muted");
    detailLabel_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    detailLabel_->setWordWrap(true);
    rightLay->addWidget(detailLabel_);

    mainSplit->addWidget(leftCard);
    mainSplit->addWidget(right);
    mainSplit->setStretchFactor(0, 0);
    mainSplit->setStretchFactor(1, 1);
    mainSplit->setSizes({390, 990});
    root->addWidget(mainSplit, 1);

    setCentralWidget(central);

    // 底部状态信息
    auto *offline = new QLabel(QStringLiteral("离线 · 无网络请求"));
    statusBar()->addPermanentWidget(offline);
    statusBar()->setStyleSheet("QStatusBar { color: #7F91AD; }");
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
        const QString label = QString::fromStdString(m.fileName + "  ·  " + m.family + "  ·  " + tierLabel(m.tier) + "  ·  " +
                                                       QString::number(m.bytes / 1024.0 / 1024.0, 'f', 0).toStdString() + " MB");
        modelCombo_->addItem(label, QString::fromStdString(m.path));
        if (static_cast<int>(m.path.size()) > 0)
            modelCombo_->setItemData(modelCombo_->count() - 1, QString::fromStdString(m.note), Qt::ToolTipRole);
    }
    if (models.empty()) {
        modelCombo_->addItem(QStringLiteral("（模型库为空，请点击“导入模型…”选择本地 ggml 模型或 Release 模型包 ZIP）"), QString());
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
            hint = QString::fromStdString(e.description);
            if (!e.available && !e.unavailableReason.empty()) hint += "\n⚠ " + QString::fromStdString(e.unavailableReason);
        }
    }
    engineHint_->setText(hint);
    auto rec = recommendForDevice();
    recommendLabel_->setText(QString::fromStdString(rec.tierHint));
    // 若模型名不在所选引擎的推荐范围，仅给出提示，不强制切换
    if (defaultModelPath().empty()) {
        recommendLabel_->setText(recommendLabel_->text() + QStringLiteral("  （当前引擎没有可用模型：请点击“导入模型…”导入本地模型或 Release 模型包 ZIP）"));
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

void MainWindow::onAddFiles() {
    const QStringList files = QFileDialog::getOpenFileNames(this, QStringLiteral("选择音频文件"), QDir::homePath(),
                                                             QStringLiteral("音频文件 (*.mp3 *.wav *.flac *.m4a)"));
    if (files.isEmpty()) return;
    int added = 0;
    for (const QString &f : files) {
        std::string err;
        if (queue_.addFile(QFile::encodeName(f).toStdString(), &err)) ++added;
        else statusBar()->showMessage(QString::fromStdString(err), 5000);
    }
    if (added > 0) statusBar()->showMessage(QStringLiteral("已添加 %1 个音频文件").arg(added), 4000);
    QMetaObject::invokeMethod(this, [this]() { applySnapshot(queue_.snapshot()); }, Qt::QueuedConnection);
}

void MainWindow::onAddFolder() {
    const QString dir = QFileDialog::getExistingDirectory(this, QStringLiteral("选择音频文件夹"), QDir::homePath());
    if (dir.isEmpty()) return;
    auto files = queue_.addFolder(QFile::encodeName(dir).toStdString(), true);
    if (files.empty()) {
        statusBar()->showMessage(QStringLiteral("该文件夹内没有支持的音频文件（MP3/WAV/FLAC/M4A）"), 5000);
        return;
    }
    statusBar()->showMessage(QStringLiteral("已从文件夹添加 %1 个音频文件").arg(files.size()), 4000);
    applySnapshot(queue_.snapshot());
}

void MainWindow::onStart() {
    syncOptionsToQueue();
    if (!modelCombo_->currentData().isValid() || defaultModelPath().empty()) {
        QMessageBox::information(this, QStringLiteral("需要本地模型"),
                                 QStringLiteral("还没有可用模型。\n请点击“导入模型…”选择本地 whisper.cpp ggml-*.bin 模型"
                                                "（程序不会联网下载）。"));
        return;
    }
    if (queue_.snapshot().pending == 0 && queue_.snapshot().active == 0) {
        statusBar()->showMessage(QStringLiteral("队列中没有待处理任务，请先添加音频"), 4000);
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
    detailLabel_->setText(QStringLiteral("暂无结果"));
    statusBar()->showMessage(QStringLiteral("任务队列已清空"), 3000);
}

void MainWindow::onRemoveTask() {
    uint64_t id = selectedTaskId();
    if (!id) return;
    if (!queue_.removeTask(id)) {
        statusBar()->showMessage(QStringLiteral("正在运行的任务不能移除，请先暂停或清空"), 4000);
        return;
    }
    if (currentTaskId_ == id) currentTaskId_ = 0;
    applySnapshot(queue_.snapshot());
}

void MainWindow::onImportModel() {
    QFileDialog dlg(this, QStringLiteral("选择本地模型 / Release 模型包"), QDir::homePath(),
                    QStringLiteral("模型 / 模型包 (*.zip *.bin *.onnx *.gguf);;模型包 ZIP (*.zip);;模型文件 (*.bin *.onnx *.gguf);;所有文件 (*)"));
    dlg.setFileMode(QFileDialog::ExistingFiles);
    if (dlg.exec() != QDialog::Accepted) return;
    const QStringList files = dlg.selectedFiles();
    const QString targetDir = QString::fromStdString(echolrc::defaultUserModelsDir());
    QApplication::setOverrideCursor(Qt::WaitCursor);
    auto progress = new QProgressDialog(QStringLiteral("正在导入模型，请稍候…"), QString(), 0, 0, this);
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
                QMessageBox::warning(this, QStringLiteral("导入模型包失败"), QString::fromStdString(err));
                return;
            }
            importedCount += static_cast<int>(imported.size());
            lastZip = f;
        } else if (!importModel(QFile::encodeName(f).toStdString(), targetDir.toStdString(), &last, &err)) {
            finishProgress();
            QMessageBox::warning(this, QStringLiteral("导入模型失败"), QString::fromStdString(err));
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
        QMessageBox::information(this, QStringLiteral("模型包已导入"),
                                 QString::fromStdString("已解压到本地模型库：\n" + targetDir.toStdString() +
                                                        "\n\n共识别到 " + std::to_string(importedCount) +
                                                        " 个模型条目，已自动选择适合当前引擎的模型。\n之后可完全离线使用，无需再导入。"));
    } else if (last.fileName.size() > 0) {
        QMessageBox::information(this, QStringLiteral("模型已导入"),
                                 QString::fromStdString("已导入 " + last.fileName + "\n分级：" + tierLabel(last.tier) + "（" +
                                                        tierLabelEn(last.tier) + "）\n" + last.note +
                                                        "\n\n模型仅保存在本地目录，程序不会联网。"));
    }
}

// 直接下载的上游原始格式（faster-whisper 多文件目录、sherpa-onnx 解压后的模型目录）一键导入。
// 按目录内容放置到用户模型库（faster-whisper/<名> 或 sherpa/<名>），已有同名目录则跳过，不覆盖。
void MainWindow::onImportModelFolder() {
    const QString dir = QFileDialog::getExistingDirectory(this, QStringLiteral("选择解压/下载后的模型文件夹（含 model.bin 或 tokens.txt / *-encoder.onnx）"), QDir::homePath());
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
        QMessageBox::warning(this, QStringLiteral("无法识别的模型文件夹"),
                             QStringLiteral("该文件夹既不含 faster-whisper 的 model.bin，也不含 sherpa-onnx 的 tokens.txt / *-encoder.onnx 或 ggml-*.bin。\n请选择正确的模型目录。"));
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
            QMessageBox::information(this, QStringLiteral("模型已存在"),
                                     QString::fromStdString("目标目录已存在，无需重复导入：\n" + target.u8string() +
                                                            "\n\n若需更新，请先在资源管理器中删除该目录后重试。"));
            return;
        }
        QApplication::setOverrideCursor(Qt::WaitCursor);
        fs::create_directories(target.parent_path(), ec);
        fs::copy(src, target, fs::copy_options::recursive, ec);
        QApplication::restoreOverrideCursor();
        if (ec) {
            QMessageBox::warning(this, QStringLiteral("导入模型文件夹失败"), QString::fromStdString(ec.message()));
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
    QMessageBox::information(this, QStringLiteral("模型文件夹已导入"),
                             QString::fromStdString("已导入到用户模型库：\n" + targetRoot.toStdString() + "\n\n可立即在本地模型下拉框中选择使用。"));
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
        if (t.state == TaskState::Done) line2 = QStringLiteral("已完成 · %1 句 · 点击校对").arg(t.segments.size());
        auto *item = new QListWidgetItem(QStringLiteral("%1\n%2").arg(line1, line2));
        item->setData(Qt::UserRole, QVariant::fromValue<qulonglong>(t.id));
        item->setSizeHint(QSize(10, 58));
        if (t.state == TaskState::Done) item->setForeground(QColor("#9FD4FF"));
        else if (t.state == TaskState::Failed) item->setForeground(QColor("#FF9D9D"));
        else if (t.state == TaskState::Running) item->setForeground(QColor("#FFD27D"));
        taskList_->addItem(item);
        if (t.id == selected) taskList_->setCurrentItem(item);
    }
    taskList_->blockSignals(false);
    queueSummary_->setText(QStringLiteral("%1 个任务 · 完成 %2 · 失败 %3").arg(snap.total).arg(snap.completed).arg(snap.failed));
    startButton_->setEnabled(snap.pending > 0 || snap.active > 0);
    pauseButton_->setText(snap.paused ? QStringLiteral("继续") : QStringLiteral("暂停"));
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
        startButton_->setText(QStringLiteral("▶ 开始识别"));
    } else if (snap.active > 0 || snap.pending > 0) {
        startButton_->setText(QStringLiteral("▶ 开始识别"));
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
        editorMeta_->setText(QStringLiteral("%1 句 · 时长 %2 · 双击单元格可校对").arg(item.segments.size()).arg(formatTime(item.duration)));
    } else {
        editorMeta_->setText(QStringLiteral("%1 · %2").arg(statusText(item.state), QString::fromStdString(item.message)));
    }
    nowPlayingLabel_->setText(QString::fromStdString(fs::u8path(item.inputPath).filename().u8string()));
    timeline_->setDuration(item.duration);
    timeline_->setSegments(item.segments);
    refreshEditorTable(item.segments);
    detailLabel_->setText(item.state == TaskState::Done
                              ? QStringLiteral("输出：%1").arg(QString::fromStdString([&]() {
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
        editorTitle_->setText(QStringLiteral("歌词与时间轴校对"));
        editorMeta_->setText(QStringLiteral("添加音频并识别后在此校对"));
        nowPlayingLabel_->setText(QStringLiteral("未加载音频"));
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
        statusBar()->showMessage(QStringLiteral("当前句已是最后一句，无法合并"), 3000);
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
        statusBar()->showMessage(QStringLiteral("该句文本过短或时间无效，无法拆分"), 3000);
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
    statusBar()->showMessage(QStringLiteral("时间轴已整体偏移 %1 秒（记得重新导出）").arg(seconds), 4000);
}

void MainWindow::onExportFile() {
    if (currentTaskId_ == 0) return;
    std::string err;
    if (!queue_.reexportTask(currentTaskId_, &err)) {
        QMessageBox::warning(this, QStringLiteral("导出失败"), QString::fromStdString(err));
        return;
    }
    lastSnapshot_ = queue_.snapshot();
    refreshEditor();
    statusBar()->showMessage(QStringLiteral("已按修改后的歌词重新导出"), 4000);
}

void MainWindow::onExportToDir() {
    if (currentTaskId_ == 0) {
        QMessageBox::information(this, QStringLiteral("导出"), QStringLiteral("请先选择一个已识别的任务"));
        return;
    }
    const QString dir = QFileDialog::getExistingDirectory(this, QStringLiteral("选择导出目录"), QDir::homePath());
    if (dir.isEmpty()) return;
    TaskItem item;
    for (const auto &t : lastSnapshot_.tasks)
        if (t.id == currentTaskId_) item = t;
    if (item.segments.empty()) {
        QMessageBox::information(this, QStringLiteral("导出"), QStringLiteral("当前任务尚未识别完成"));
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
        QMessageBox::warning(this, QStringLiteral("导出失败"), QString::fromStdString(r.error));
        return;
    }
    statusBar()->showMessage(QStringLiteral("已导出 %1 个文件到 %2").arg(r.files.size()).arg(dir), 5000);
}

void MainWindow::onLoadLrc() {
    const QString file = QFileDialog::getOpenFileName(this, QStringLiteral("导入 LRC 歌词"), QDir::homePath(),
                                                      QStringLiteral("LRC 歌词 (*.lrc);;所有文件 (*)"));
    if (file.isEmpty()) return;
    bool ok = false;
    const std::string text = readTextFile(QFile::encodeName(file).toStdString(), &ok);
    if (!ok) {
        QMessageBox::warning(this, QStringLiteral("导入失败"), QStringLiteral("无法读取该 LRC 文件"));
        return;
    }
    auto segs = parseLrc(text);
    if (segs.empty()) {
        QMessageBox::information(this, QStringLiteral("导入 LRC"), QStringLiteral("文件中没有可解析的时间轴歌词（[mm:ss.xx] 行）"));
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
    statusBar()->showMessage(QStringLiteral("已载入 LRC：%1 句，可继续校对并重新导出").arg(segs.size()), 4000);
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
                       .arg(d.whisperEnabled ? QStringLiteral("已启用") : QStringLiteral("未启用"))
                       .arg(d.taglibEnabled ? QStringLiteral("已启用") : QStringLiteral("未启用"))
                       .arg(QString::fromStdString(d.ffmpegPath.empty() ? "未找到" : d.ffmpegPath))
                       .arg(QString::fromStdString(modelsDir()))
                       .arg(QString::fromStdString(recommendForDevice().deviceSummary),
                            QString::fromStdString(recommendForDevice().tierHint));
    QMessageBox::information(this, QStringLiteral("环境诊断"), text);
}

void MainWindow::onAbout() {
    QMessageBox::about(this, QStringLiteral("关于 EchoLRC"),
                       QStringLiteral("<h3>EchoLRC %1</h3>"
                                      "<p>离线跨平台音频转文字 & 歌词生成工具。</p>"
                                      "<p>纯本地运行：无云端接口、无账号、无数据埋点；音频、文本、模型均只保存在本机。</p>"
                                      "<p>本程序以 GPL-3.0 发布；内置 whisper.cpp（MIT）、TagLib（MPL-2.0 / LGPL-2.1）、"
                                      "utfcpp（Boost）、nlohmann/json（MIT）。FFmpeg 由用户本机安装，遵循其各自许可。</p>")
                           .arg(QString::fromStdString(kVersion)));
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
    statusBar()->showMessage(QStringLiteral("拖入添加：%1 个音频文件%2").arg(added).arg(folders ? QStringLiteral("（来自 %1 个文件夹）").arg(folders) : QString()), 4000);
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
        nowPlayingLabel_->setText(QStringLiteral("未加载音频"));
        positionSlider_->setValue(0);
    }
}

void MainWindow::closeEvent(QCloseEvent *event) {
    if (queue_.snapshot().active > 0) {
        auto ret = QMessageBox::question(this, QStringLiteral("正在识别"),
                                         QStringLiteral("还有任务正在识别。退出将取消当前任务，确定退出吗？"));
        if (ret != QMessageBox::Yes) {
            event->ignore();
            return;
        }
    }
    if (player_) player_->stop();
    queue_.clear(true);
    event->accept();
}
