// EchoLRC 桌面端主窗口（Qt6 Widgets）：导入、任务队列、引擎/模型选择、时间轴可视化与校对
#pragma once

#include "echolrc/echolrc.h"
#include "task_queue.h"

#include <QMainWindow>
#include <QMediaPlayer>
#include <memory>

class QAction;
class QAudioOutput;
class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QListWidget;
class QProgressBar;
class QPushButton;
class QSlider;
class QSpinBox;
class QTableWidget;
class QTimer;
class QSplitter;
class TimelineView;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;
    // 自动化测试与文档截图使用
    void loadAudioForTest(const QString &audioPath);
    void prepareScreenshotForTest();

protected:
    void closeEvent(QCloseEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dropEvent(QDropEvent *event) override;

private slots:
    void onAddFiles();
    void onAddFolder();
    void onStart();
    void onPauseResume();
    void onClear();
    void onImportModel();
    void onImportModelFolder();
    void onRemoveTask();
    void onSegmentCellChanged(int row, int column);
    void onSegmentSelectionChanged();
    void onTimelineClicked(int index);
    void onMerge();
    void onSplit();
    void onShift(double seconds);
    void onExportToDir();
    void onExportFile();
    void onLoadLrc();
    void onPlayPause();
    void onPlayerPosition(qint64 position);
    void onPlayerDuration(qint64 duration);
    void onDiagnostics();
    void onAbout();
    void onEngineChanged();
    void onLanguageChanged(int index);
    void onThemeChanged(int index);
    void onToggleLogging(bool enabled);
    void refreshModels();

private:
    void buildUi();
    void buildSettingsPanel();
    void buildMenu();
    void applyConfigToUi();
    void syncOptionsToQueue();
    void applySnapshot(const echolrc::QueueSnapshot &snap);
    void refreshTaskList(const echolrc::QueueSnapshot &snap);
    void loadTaskIntoEditor(uint64_t id);
    void refreshEditor();
    void refreshEditorTable(const std::vector<echolrc::Segment> &segments);
    void refreshTimeline();
    void updateTransport();
    std::vector<echolrc::Segment> segmentsFromTable() const;
    uint64_t selectedTaskId() const;
    std::string modelsDir() const;
    std::string defaultModelPath() const;
    QString defaultModelForEngine(echolrc::Engine eng) const;
    echolrc::Engine selectedEngine() const;
    void applyTheme(const QString &theme);
    void setUiLanguage(const QString &lang);
    void saveCurrentConfig();
    void rebuildUiForLanguage();

    echolrc::TaskQueue queue_;
    echolrc::QueueSnapshot lastSnapshot_;
    uint64_t currentTaskId_ = 0;
    bool loadingEditor_ = false;

    QListWidget *taskList_ = nullptr;
    QLabel *queueSummary_ = nullptr;
    QLabel *emptyHint_ = nullptr;
    QLabel *nowPlayingLabel_ = nullptr;
    QPushButton *playButton_ = nullptr;
    QPushButton *startButton_ = nullptr;
    QPushButton *pauseButton_ = nullptr;
    QProgressBar *currentProgress_ = nullptr;
    QSlider *positionSlider_ = nullptr;
    QComboBox *engineCombo_ = nullptr;
    QComboBox *modelCombo_ = nullptr;
    QComboBox *languageCombo_ = nullptr;
    QLabel *engineHint_ = nullptr;
    QLabel *recommendLabel_ = nullptr;
    QSpinBox *threadsSpin_ = nullptr;
    QSpinBox *maxCharsSpin_ = nullptr;
    QDoubleSpinBox *offsetSpin_ = nullptr;
    QComboBox *uiLangCombo_ = nullptr;
    QComboBox *themeCombo_ = nullptr;
    QAction *logAction_ = nullptr;
    QSplitter *mainSplit_ = nullptr;
    QString uiTheme_ = QStringLiteral("dark");
    bool pendingStartupTheme_ = false;
    QCheckBox *fmtLrc_ = nullptr;
    QCheckBox *fmtSrt_ = nullptr;
    QCheckBox *fmtVtt_ = nullptr;
    QCheckBox *fmtTxt_ = nullptr;
    QCheckBox *embedCheck_ = nullptr;
    QCheckBox *backupCheck_ = nullptr;
    QCheckBox *denoiseCheck_ = nullptr;
    QCheckBox *normalizeCheck_ = nullptr;
    QCheckBox *gpuCheck_ = nullptr;
    QCheckBox *translateCheck_ = nullptr;

    TimelineView *timeline_ = nullptr;
    QTableWidget *segmentTable_ = nullptr;
    QLabel *editorTitle_ = nullptr;
    QLabel *editorMeta_ = nullptr;
    QLabel *detailLabel_ = nullptr;

    std::unique_ptr<QMediaPlayer> player_;
    std::unique_ptr<QAudioOutput> audioOutput_;
    QString playingPath_;
};
