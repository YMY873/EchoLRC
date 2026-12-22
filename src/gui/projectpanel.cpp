// EchoLRC 桌面端「项目」工具窗口实现
#include "projectpanel.h"

#include "ui.h"

#include <QApplication>
#include <QDir>
#include <QFont>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <memory>
#include <QStackedWidget>
#include <QToolButton>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QVBoxLayout>

#include <algorithm>

namespace {

bool isSupportedAudioName(const QString &name) {
    const QString lower = name.toLower();
    return lower.endsWith(".mp3") || lower.endsWith(".wav") || lower.endsWith(".flac") || lower.endsWith(".m4a");
}

}  // namespace

ProjectPanel::ProjectPanel(QWidget *parent) : QWidget(parent) {
    setObjectName("projectPanel");
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // 工具条：项目目录路径（紧凑）+ 选择/刷新按钮；双击标题行不折叠（由外部 QDockWidget 标题栏处理）
    auto *barWrap = new QHBoxLayout();
    barWrap->setContentsMargins(10, 6, 8, 6);
    barWrap->setSpacing(4);
    pathLabel_ = new QLabel(ui::tr("未选择项目"), this);
    pathLabel_->setObjectName("projectPathLabel");
    pathLabel_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    pathLabel_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    pathLabel_->setMinimumWidth(40);
    chooseButton_ = new QToolButton(this);
    chooseButton_->setObjectName("headerButton");
    chooseButton_->setText(QStringLiteral("⌂"));
    chooseButton_->setToolTip(ui::tr("选择项目目录（文件夹）…"));
    chooseButton_->setCursor(Qt::PointingHandCursor);
    chooseButton_->setFixedSize(24, 24);
    chooseButton_->setAutoRaise(true);
    refreshButton_ = new QToolButton(this);
    refreshButton_->setObjectName("headerButton");
    refreshButton_->setText(QStringLiteral("↻"));
    refreshButton_->setToolTip(ui::tr("刷新项目目录树"));
    refreshButton_->setCursor(Qt::PointingHandCursor);
    refreshButton_->setFixedSize(24, 24);
    refreshButton_->setAutoRaise(true);
    connect(chooseButton_, &QToolButton::clicked, this, &ProjectPanel::chooseFolder);
    connect(refreshButton_, &QToolButton::clicked, this, &ProjectPanel::refresh);
    barWrap->addWidget(pathLabel_, 1);
    barWrap->addWidget(chooseButton_);
    barWrap->addWidget(refreshButton_);
    root->addLayout(barWrap);

    stack_ = new QStackedWidget(this);
    // 页 0：空状态
    auto *empty = new QWidget();
    auto *el = new QVBoxLayout(empty);
    el->setContentsMargins(18, 20, 18, 18);
    el->setSpacing(8);
    el->addStretch(1);
    emptyTitle_ = new QLabel(ui::tr("未选择项目"), empty);
    emptyTitle_->setObjectName("projectEmptyTitle");
    emptyTitle_->setAlignment(Qt::AlignHCenter);
    emptyHint_ = new QLabel(ui::tr("选择一个文件夹作为项目目录，\n以项目树浏览其中的音频（MP3 / WAV / FLAC / M4A）；\n双击音频加入任务队列，右键更多操作。"), empty);
    emptyHint_->setObjectName("muted");
    emptyHint_->setAlignment(Qt::AlignHCenter);
    emptyHint_->setWordWrap(true);
    emptyChoose_ = new QPushButton(ui::tr("选择项目目录…"), empty);
    emptyChoose_->setObjectName("smallButton");
    connect(emptyChoose_, &QPushButton::clicked, this, &ProjectPanel::chooseFolder);
    el->addWidget(emptyTitle_);
    el->addWidget(emptyHint_);
    el->addWidget(emptyChoose_, 0, Qt::AlignHCenter);
    el->addStretch(1);
    stack_->addWidget(empty);

    // 页 1：项目树
    tree_ = new QTreeWidget();
    tree_->setObjectName("projectTree");
    tree_->setHeaderHidden(true);
    tree_->setRootIsDecorated(true);
    tree_->setIndentation(14);
    tree_->setUniformRowHeights(true);
    tree_->setAnimated(false);
    tree_->setSelectionMode(QAbstractItemView::SingleSelection);
    tree_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tree_->setContextMenuPolicy(Qt::CustomContextMenu);
    tree_->setFrameShape(QFrame::NoFrame);
    tree_->setExpandsOnDoubleClick(false);
    // 懒加载：展开时按需填充子节点
    connect(tree_, &QTreeWidget::itemExpanded, this, &ProjectPanel::onItemExpanded);
    connect(tree_, &QTreeWidget::itemCollapsed, this, &ProjectPanel::onItemCollapsed);
    connect(tree_, &QTreeWidget::itemActivated, this, &ProjectPanel::onItemActivated);
    connect(tree_, &QTreeWidget::customContextMenuRequested, this, &ProjectPanel::onContextMenu);
    stack_->addWidget(tree_);
    root->addWidget(stack_, 1);
}

void ProjectPanel::chooseFolder() {
    const std::unique_ptr<QSettings> _settings(ui::appSettings());
    QSettings &settings = *_settings;
    const QString start = settings.value(QStringLiteral("ui/projectDir"), QDir::homePath()).toString();
    const QString dir = QFileDialog::getExistingDirectory(this, ui::tr("选择项目目录"), start);
    if (dir.isEmpty()) return;
    setRootPath(dir);
}

void ProjectPanel::updatePathLabel() {
    if (rootPath_.isEmpty()) {
        pathLabel_->setText(ui::tr("未选择项目"));
        pathLabel_->setToolTip(QString());
        return;
    }
    const QFileInfo fi(rootPath_);
    pathLabel_->setText(fi.fileName().isEmpty() ? rootPath_ : fi.fileName());
    pathLabel_->setToolTip(rootPath_);
}

void ProjectPanel::showEmpty() {
    stack_->setCurrentIndex(0);
}

void ProjectPanel::showTree() { stack_->setCurrentIndex(1); }

bool ProjectPanel::setRootPath(const QString &path, bool silent) {
    const QFileInfo fi(path);
    if (!fi.exists() || !fi.isDir()) {
        if (silent) return false;
        QMessageBox::warning(this, ui::tr("无法打开项目目录"),
                             ui::tr("所选目录不存在或不是文件夹：\n%1").arg(path));
        return false;
    }
    rootPath_ = fi.absoluteFilePath();
    const std::unique_ptr<QSettings> _settings(ui::appSettings());
    QSettings &settings = *_settings;
    settings.setValue(QStringLiteral("ui/projectDir"), rootPath_);
    updatePathLabel();
    refresh();
    showTree();
    return true;
}

QList<ProjectPanel::Entry> ProjectPanel::listEntries(const QString &dir) const {
    QList<Entry> out;
    QDir d(dir);
    const QFileInfoList infos = d.entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden,
                                               QDir::NoSort);
    for (const QFileInfo &fi : infos) {
        const QString name = fi.fileName();
        if (name == QLatin1String(".git") || name == QLatin1String("node_modules")) continue;
        if (fi.isDir()) {
            out.append({name, fi.absoluteFilePath(), true});
        } else if (fi.isFile() && isSupportedAudioName(name)) {
            out.append({name, fi.absoluteFilePath(), false});
        }
    }
    std::sort(out.begin(), out.end(), [](const Entry &a, const Entry &b) {
        if (a.dir != b.dir) return a.dir > b.dir;
        return QString::localeAwareCompare(a.name.toLower(), b.name.toLower()) < 0;
    });
    return out;
}

void ProjectPanel::populate(QTreeWidgetItem *parent, const QString &dir, int depth) {
    Q_UNUSED(depth);
    if (!parent) return;
    const QList<Entry> entries = listEntries(dir);
    for (const Entry &e : entries) {
        auto *item = new QTreeWidgetItem(parent, QStringList{e.name});
        item->setData(0, Qt::UserRole, e.path);
        item->setData(0, Qt::UserRole + 1, e.dir);
        item->setToolTip(0, e.path);
        if (e.dir) {
            QFont f = item->font(0);
            f.setBold(true);
            item->setFont(0, f);
            // 占位子节点：懒加载时展开才读取目录内容，避免大目录卡顿
            new QTreeWidgetItem(item, QStringList{QStringLiteral("…")});
        }
    }
}

void ProjectPanel::refresh() {
    if (rootPath_.isEmpty() || !QDir(rootPath_).exists()) {
        showEmpty();
        return;
    }
    tree_->blockSignals(true);
    tree_->clear();
    const QList<Entry> rootEntries = listEntries(rootPath_);
    for (const Entry &e : rootEntries) {
        auto *item = new QTreeWidgetItem(tree_, QStringList{e.name});
        item->setData(0, Qt::UserRole, e.path);
        item->setData(0, Qt::UserRole + 1, e.dir);
        item->setToolTip(0, e.path);
        if (e.dir) {
            QFont f = item->font(0);
            f.setBold(true);
            item->setFont(0, f);
            new QTreeWidgetItem(item, QStringList{QStringLiteral("…")});
        }
    }
    tree_->blockSignals(false);
    showTree();
}

void ProjectPanel::expandForTest(int depth) {
    if (!tree_) return;
    tree_->expandToDepth(depth);
}

void ProjectPanel::onItemExpanded(QTreeWidgetItem *item) {
    if (!item || !item->data(0, Qt::UserRole + 1).toBool()) return;
    // 第一次展开：清理占位节点并加载真实子项
    if (item->childCount() == 1 && item->child(0)->text(0) == QStringLiteral("…")) {
        const QString dir = item->data(0, Qt::UserRole).toString();
        delete item->takeChild(0);
        populate(item, dir);
    }
}

void ProjectPanel::onItemCollapsed(QTreeWidgetItem *item) {
    Q_UNUSED(item);
}

void ProjectPanel::addItemsToQueue(const QStringList &paths) {
    QStringList audio;
    for (const QString &p : paths) {
        const QFileInfo fi(p);
        if (fi.isDir()) {
            emit folderRequested(fi.absoluteFilePath());
        } else if (fi.isFile() && isSupportedAudioName(fi.fileName())) {
            audio.append(fi.absoluteFilePath());
        }
    }
    if (!audio.isEmpty()) emit audioFilesRequested(audio);
}

void ProjectPanel::onItemActivated(QTreeWidgetItem *item, int /*column*/) {
    if (!item) return;
    const QString path = item->data(0, Qt::UserRole).toString();
    const bool dir = item->data(0, Qt::UserRole + 1).toBool();
    if (path.isEmpty()) return;
    if (dir) {
        item->setExpanded(!item->isExpanded());
    } else {
        addItemsToQueue({path});
    }
}

void ProjectPanel::onContextMenu(const QPoint &pos) {
    QTreeWidgetItem *item = tree_->itemAt(pos);
    if (!item) return;
    const QString path = item->data(0, Qt::UserRole).toString();
    const bool dir = item->data(0, Qt::UserRole + 1).toBool();
    if (path.isEmpty()) return;
    QMenu menu(tree_);
    if (dir) {
        QAction *addAll = menu.addAction(ui::tr("递归添加此文件夹到队列"));
        connect(addAll, &QAction::triggered, this, [this, path]() { emit folderRequested(path); });
        QAction *expandAct = menu.addAction(ui::tr("全部展开"));
        connect(expandAct, &QAction::triggered, this, [this, item]() { item->setExpanded(true); expandForTest(99); });
    } else {
        QAction *addAct = menu.addAction(ui::tr("添加到任务队列"));
        connect(addAct, &QAction::triggered, this, [this, path]() { addItemsToQueue({path}); });
    }
    menu.addSeparator();
    QAction *refreshAct = menu.addAction(ui::tr("刷新"));
    connect(refreshAct, &QAction::triggered, this, &ProjectPanel::refresh);
    menu.exec(tree_->viewport()->mapToGlobal(pos));
}
