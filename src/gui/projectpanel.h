// EchoLRC 桌面端「项目」工具窗口：选择一个文件夹作为项目目录，以 JetBrains Project 视图风格懒加载目录树，
// 列出子目录与支持的音频（MP3/WAV/FLAC/M4A）；双击/右键把音频或整个文件夹加入任务队列。
#pragma once

#include <QWidget>
#include <QList>
#include <QString>
#include <QStringList>

class QLabel;
class QLineEdit;
class QPushButton;
class QStackedWidget;
class QToolButton;
class QTreeWidget;
class QTreeWidgetItem;

class ProjectPanel : public QWidget {
    Q_OBJECT
public:
    explicit ProjectPanel(QWidget *parent = nullptr);

    // 打开/切换项目根目录（不存在的路径返回 false，不修改当前项目）
    // silent=true 用于恢复上次项目目录：目录不存在时只显示空状态，不弹提示
    bool setRootPath(const QString &path, bool silent = false);
    QString rootPath() const { return rootPath_; }
    void refresh();
    // 以截图/测试用：展开前 depth 层（默认 2）
    void expandForTest(int depth = 2);
    QTreeWidget *treeWidget() const { return tree_; }

signals:
    void audioFilesRequested(const QStringList &files);
    void folderRequested(const QString &folder);

private slots:
    void chooseFolder();
    void onItemExpanded(QTreeWidgetItem *item);
    void onItemCollapsed(QTreeWidgetItem *item);
    void onItemActivated(QTreeWidgetItem *item, int column);
    void onContextMenu(const QPoint &pos);

private:
    struct Entry {
        QString name;
        QString path;
        bool dir = false;
    };
    void showEmpty();
    void showTree();
    void populate(QTreeWidgetItem *parent, const QString &dir, int depth = 1);
    QList<Entry> listEntries(const QString &dir) const;
    void addItemsToQueue(const QStringList &paths);
    void updatePathLabel();

    QString rootPath_;
    QWidget *bar_ = nullptr;
    QLabel *pathLabel_ = nullptr;
    QToolButton *chooseButton_ = nullptr;
    QToolButton *refreshButton_ = nullptr;
    QStackedWidget *stack_ = nullptr;
    QLabel *emptyTitle_ = nullptr;
    QLabel *emptyHint_ = nullptr;
    QPushButton *emptyChoose_ = nullptr;
    QTreeWidget *tree_ = nullptr;
};
