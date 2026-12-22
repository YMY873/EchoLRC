// EchoLRC 桌面端主窗口（Qt6 Widgets）：导入、任务队列、引擎/模型选择、时间轴可视化与校对
#pragma once

#include "echolrc/echolrc.h"
#include "task_queue.h"

#include <QMainWindow>
#include <QMediaPlayer>
#include <memory>

class QAction;
class AppComboBox;
class AppCheckBox;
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
    void onToggleLogging(bool enabled);
    void onPanelToggle(int index, bool visible);
    void resetLayout();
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
    bool panelVisible(int index) const;
    int visibleMask() const;
    void syncPanelActions();
    void saveLayoutState();
    void restoreLayoutState();

    echolrc::TaskQueue queue_;
    echolrc::QueueSnapshot lastSnapshot_;
    uint64_t currentTaskId_ = 0;
    bool loadingEditor_ = false;

    QListWidget *taskList_ = nullptr;
    class ElidedLabel *queueSummary_ = nullptr;
    QLabel *emptyHint_ = nullptr;
    class ElidedLabel *nowPlayingLabel_ = nullptr;
    QPushButton *playButton_ = nullptr;
    QPushButton *startButton_ = nullptr;
    QPushButton *pauseButton_ = nullptr;
    QProgressBar *currentProgress_ = nullptr;
    QSlider *positionSlider_ = nullptr;
    AppComboBox *engineCombo_ = nullptr;
    AppComboBox *modelCombo_ = nullptr;
    AppComboBox *languageCombo_ = nullptr;
    QLabel *engineHint_ = nullptr;
    QLabel *recommendLabel_ = nullptr;
    QSpinBox *threadsSpin_ = nullptr;
    QSpinBox *maxCharsSpin_ = nullptr;
    QDoubleSpinBox *offsetSpin_ = nullptr;
    QAction *logAction_ = nullptr;
    QAction *panelActionQueue_ = nullptr;
    QAction *panelActionSettings_ = nullptr;
    QAction *panelActionTransport_ = nullptr;
    QAction *panelActionTimeline_ = nullptr;
    QAction *panelActionEditor_ = nullptr;
    QAction *panelActionResetLayout_ = nullptr;
    QWidget *leftCard_ = nullptr;
    class QSplitter *right_ = nullptr;
    QWidget *settingsBox_ = nullptr;
    QWidget *settingsBody_ = nullptr;
    QWidget *transport_ = nullptr;
    QWidget *timelineCard_ = nullptr;
    QWidget *editorCard_ = nullptr;
    QSplitter *mainSplit_ = nullptr;
    QString uiTheme_ = QStringLiteral("dark");
    bool pendingStartupTheme_ = false;
    AppCheckBox *fmtLrc_ = nullptr;
    AppCheckBox *fmtSrt_ = nullptr;
    AppCheckBox *fmtVtt_ = nullptr;
    AppCheckBox *fmtTxt_ = nullptr;
    AppCheckBox *embedCheck_ = nullptr;
    AppCheckBox *backupCheck_ = nullptr;
    AppCheckBox *denoiseCheck_ = nullptr;
    AppCheckBox *normalizeCheck_ = nullptr;
    AppCheckBox *gpuCheck_ = nullptr;
    AppCheckBox *translateCheck_ = nullptr;

    TimelineView *timeline_ = nullptr;
    QTableWidget *segmentTable_ = nullptr;
    class ElidedLabel *editorTitle_ = nullptr;
    class ElidedLabel *editorMeta_ = nullptr;
    QLabel *detailLabel_ = nullptr;

    std::unique_ptr<QMediaPlayer> player_;
    std::unique_ptr<QAudioOutput> audioOutput_;
    QString playingPath_;
};
