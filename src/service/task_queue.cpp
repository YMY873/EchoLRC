// 应用服务层：任务队列实现（工作线程串行执行，支持暂停/继续/取消/清空、进度回调）
#include "task_queue.h"

#include <algorithm>
#include <chrono>
#include <filesystem>

namespace echolrc {

namespace fs = std::filesystem;

TaskQueue::TaskQueue() = default;

TaskQueue::~TaskQueue() { clear(true); }

void TaskQueue::setOptions(const QueueOptions &options) {
    std::lock_guard<std::mutex> lock(mutex_);
    options_ = options;
}

QueueOptions TaskQueue::options() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return options_;
}

void TaskQueue::setListener(QueueListener listener) {
    std::lock_guard<std::mutex> lock(mutex_);
    listener_ = std::move(listener);
}

bool TaskQueue::isSupportedAudio(const std::string &path, bool includeSeparated) {
    std::string ext = fs::u8path(path).extension().u8string();
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (ext == ".mp3" || ext == ".wav" || ext == ".flac" || ext == ".m4a") return true;
    if (includeSeparated && (ext == ".aac" || ext == ".ogg" || ext == ".opus" || ext == ".wma")) return true;
    return false;
}

std::vector<std::string> TaskQueue::scanAudioFiles(const std::string &folder, bool recursive) {
    std::vector<std::string> files;
    std::error_code ec;
    fs::path root(fs::u8path(folder));
    if (!fs::exists(root, ec)) return files;
    auto consider = [&](const fs::directory_entry &entry) {
        if (!entry.is_regular_file(ec)) return;
        std::string name = entry.path().filename().u8string();
        if (name.rfind("echolrc-", 0) == 0) return;  // 忽略临时预处理产物
        if (isSupportedAudio(entry.path().u8string(), false)) files.push_back(entry.path().u8string());
    };
    if (fs::is_regular_file(root, ec)) {
        if (isSupportedAudio(root.u8string(), false)) files.push_back(root.u8string());
    } else if (recursive) {
        for (const auto &entry : fs::recursive_directory_iterator(root, fs::directory_options::skip_permission_denied, ec))
            consider(entry);
    } else {
        for (const auto &entry : fs::directory_iterator(root, fs::directory_options::skip_permission_denied, ec))
            consider(entry);
    }
    std::sort(files.begin(), files.end());
    return files;
}

bool TaskQueue::addFile(const std::string &audioPath, std::string *error) {
    std::error_code ec;
    if (!fs::exists(fs::u8path(audioPath), ec) || !fs::is_regular_file(fs::u8path(audioPath), ec)) {
        if (error) *error = "音频文件不存在: " + audioPath;
        return false;
    }
    if (!isSupportedAudio(audioPath, false)) {
        if (error) *error = "不支持的音频格式（支持 MP3/WAV/FLAC/M4A）: " + audioPath;
        return false;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    for (const auto &t : tasks_) {
        if (t.inputPath == audioPath &&
            (t.state == TaskState::Pending || t.state == TaskState::Running || t.state == TaskState::Done))
            return true;  // 已在队列中且待处理或已成功，避免重复
    }
    TaskItem item;
    item.id = nextId_++;
    item.inputPath = audioPath;
    item.formats = options_.formats;
    item.embedMp3 = options_.embedMp3;
    item.embedUslt = options_.embedUslt;
    item.embedSylt = options_.embedSylt;
    item.backup = options_.backup;
    item.engine = options_.engine;
    item.modelPath = options_.modelPath;
    item.message = "等待中";
    tasks_.push_back(item);
    cv_.notify_all();
    return true;
}

std::vector<std::string> TaskQueue::addFolder(const std::string &folder, bool recursive) {
    auto files = scanAudioFiles(folder, recursive);
    std::vector<std::string> added;
    for (const auto &f : files) {
        if (addFile(f)) added.push_back(f);
    }
    return added;
}

uint64_t TaskQueue::addSegments(const std::string &sourceName, const std::vector<Segment> &segments) {
    std::lock_guard<std::mutex> lock(mutex_);
    TaskItem item;
    item.id = nextId_++;
    item.inputPath = sourceName;
    item.state = TaskState::Done;
    item.progress = 100;
    item.message = "已载入识别结果";
    item.formats = options_.formats;
    item.embedMp3 = options_.embedMp3;
    item.embedUslt = options_.embedUslt;
    item.embedSylt = options_.embedSylt;
    item.backup = options_.backup;
    item.segments = segments;
    item.duration = segments.empty() ? 0.0 : segments.back().end;
    tasks_.push_back(item);
    return item.id;
}

void TaskQueue::start() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (workerRunning_) {
        paused_ = false;
        cv_.notify_all();
        return;
    }
    stopping_ = false;
    paused_ = false;
    workerRunning_ = true;
    worker_ = std::thread(&TaskQueue::workerLoop, this);
}

void TaskQueue::pause() {
    std::lock_guard<std::mutex> lock(mutex_);
    paused_ = true;
    for (auto &t : tasks_)
        if (t.state == TaskState::Pending) t.message = "已暂停";
    notify();
}

void TaskQueue::resume() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        paused_ = false;
        for (auto &t : tasks_)
            if (t.state == TaskState::Pending) t.message = "等待中";
        cv_.notify_all();
    }
    notify();
}

void TaskQueue::cancelActive() {
    std::lock_guard<std::mutex> lock(mutex_);
    cancelActive_ = true;
}

void TaskQueue::cancelAll() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        cancelActive_ = true;
        for (auto &t : tasks_) {
            if (t.state == TaskState::Pending) {
                t.state = TaskState::Cancelled;
                t.message = "已取消";
            } else if (t.state == TaskState::Running) {
                t.message = "正在取消…";
            }
        }
        cv_.notify_all();
    }
    notify();
}

void TaskQueue::removeDone() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        tasks_.erase(std::remove_if(tasks_.begin(), tasks_.end(),
                                    [](const TaskItem &t) {
                                        return t.state == TaskState::Done || t.state == TaskState::Failed ||
                                               t.state == TaskState::Cancelled;
                                    }),
                     tasks_.end());
    }
    notify();
}

void TaskQueue::clear(bool cancelRunning) {
    if (cancelRunning) {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            cancelActive_ = true;
            stopping_ = true;
            for (auto &t : tasks_)
                if (t.state == TaskState::Pending) {
                    t.state = TaskState::Cancelled;
                    t.message = "已取消";
                }
            cv_.notify_all();
        }
        std::thread toJoin;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (workerRunning_ && worker_.joinable()) toJoin = std::move(worker_);
            workerRunning_ = false;
        }
        if (toJoin.joinable()) toJoin.join();
    }
    {
        std::lock_guard<std::mutex> lock(mutex_);
        tasks_.clear();
        cancelActive_ = false;
        stopping_ = false;
        paused_ = false;
    }
    notify();
}

bool TaskQueue::removeTask(uint64_t id) {
    bool removed = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        for (auto it = tasks_.begin(); it != tasks_.end(); ++it) {
            if (it->id == id) {
                // v0.5.0：运行中的任务也允许移除；先请求取消当前识别，工作线程完成当前调用后不会再回写已删除的任务
                if (it->state == TaskState::Running) cancelActive_ = true;
                tasks_.erase(it);
                removed = true;
                break;
            }
        }
    }
    if (removed) notify();
    return removed;
}

bool TaskQueue::shiftTask(uint64_t id, double deltaSeconds) {
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto &t : tasks_) {
        if (t.id == id && t.state != TaskState::Running) {
            t.segments = shiftSegments(t.segments, deltaSeconds);
            normalizeSegments(t.segments, t.duration > 0 ? t.duration + std::max(0.0, deltaSeconds) : 0.0);
            return true;
        }
    }
    return false;
}

bool TaskQueue::mergeTask(uint64_t id, std::size_t index) {
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto &t : tasks_) {
        if (t.id == id && t.state != TaskState::Running) return mergeSegments(t.segments, index);
    }
    return false;
}

bool TaskQueue::splitTask(uint64_t id, std::size_t index, double atSeconds) {
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto &t : tasks_) {
        if (t.id == id && t.state != TaskState::Running) return splitSegment(t.segments, index, atSeconds);
    }
    return false;
}

bool TaskQueue::setTaskSegments(uint64_t id, const std::vector<Segment> &segments) {
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto &t : tasks_) {
        if (t.id == id && t.state != TaskState::Running) {
            t.segments = segments;
            normalizeSegments(t.segments, t.duration);
            return true;
        }
    }
    return false;
}

bool TaskQueue::reexportTask(uint64_t id, std::string *error) {
    TaskItem copy;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        bool found = false;
        for (const auto &t : tasks_) {
            if (t.id == id) {
                copy = t;
                found = true;
                break;
            }
        }
        if (!found) {
            if (error) *error = "任务不存在";
            return false;
        }
    }
    ExportOptions eo;
    eo.outputDir = copy.outputDir;
    eo.formats = copy.formats;
    eo.embedMp3 = copy.embedUslt || copy.embedSylt;
    eo.embedUslt = copy.embedUslt;
    eo.embedSylt = copy.embedSylt;
    eo.backup = copy.backup;
    eo.metadata.title = fs::u8path(copy.inputPath).stem().u8string();
    ExportResult r = exportOutputs(copy.inputPath, copy.segments, eo);
    if (!r.ok) {
        if (error) *error = r.error;
        return false;
    }
    {
        std::lock_guard<std::mutex> lock(mutex_);
        for (auto &t : tasks_) {
            if (t.id == id) {
                t.outputFiles = r.files;
                t.message = "已重新导出";
                break;
            }
        }
    }
    return true;
}

bool TaskQueue::retryTask(uint64_t id) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        bool found = false;
        for (auto &t : tasks_) {
            if (t.id == id && (t.state == TaskState::Failed || t.state == TaskState::Cancelled)) {
                t.state = TaskState::Pending;
                t.error.clear();
                t.progress = 0;
                t.message = "等待重试";
                found = true;
                cv_.notify_all();
                break;
            }
        }
        if (!found) return false;
    }
    notify();
    return true;
}

bool TaskQueue::findNextPendingLocked(std::size_t *index) {
    for (std::size_t i = 0; i < tasks_.size(); ++i) {
        if (tasks_[i].state == TaskState::Pending) {
            *index = i;
            return true;
        }
    }
    return false;
}

QueueSnapshot TaskQueue::snapshotLocked() const {
    QueueSnapshot snap;
    snap.tasks = tasks_;
    snap.running = workerRunning_ && !paused_;
    snap.paused = paused_;
    for (const auto &t : snap.tasks) {
        ++snap.total;
        switch (t.state) {
            case TaskState::Done: ++snap.completed; break;
            case TaskState::Failed: ++snap.failed; break;
            case TaskState::Running: ++snap.active; break;
            case TaskState::Pending: ++snap.pending; break;
            default: break;
        }
    }
    return snap;
}

QueueSnapshot TaskQueue::snapshot() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return snapshotLocked();
}

void TaskQueue::notify() {
    QueueListener listener;
    QueueSnapshot snap;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        listener = listener_;
        if (!listener) return;
        snap = snapshotLocked();
    }
    try {
        listener(snap);
    } catch (...) {
        // 监听器异常不得影响工作线程
    }
}

void TaskQueue::processTaskById(uint64_t taskId) {
    TaskItem local;
    QueueOptions opts;
    bool exists = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        for (const auto &t : tasks_) {
            if (t.id == taskId) {
                local = t;
                exists = true;
                break;
            }
        }
        if (!exists) return;
        opts = options_;
        for (auto &t : tasks_) {
            if (t.id == taskId) {
                t.engine = opts.engine;
                t.modelPath = opts.modelPath;
                t.formats = opts.formats;
                t.embedMp3 = opts.embedUslt || opts.embedSylt;
                t.embedUslt = opts.embedUslt;
                t.embedSylt = opts.embedSylt;
                t.backup = opts.backup;
                break;
            }
        }
    }

    TranscribeOptions to;
    to.engine = opts.engine;
    to.modelPath = opts.modelPath;
    to.language = opts.language;
    to.threads = opts.threads;
    to.translate = opts.translate;
    to.useGpu = opts.useGpu;
    to.normalizeLoudness = opts.normalizeLoudness;
    to.denoise = opts.denoise;
    to.maxSegmentChars = opts.maxSegmentChars;
    to.ffmpegPath = opts.ffmpegPath;
    to.separationCommand = opts.separationCommand;

    auto findTask = [this, taskId]() -> TaskItem * {
        for (auto &t : tasks_)
            if (t.id == taskId) return &t;
        return nullptr;
    };
    (void)findTask;

    TranscribeResult tr = transcribeFile(
        local.inputPath, to,
        [this, taskId](int percent, const std::string &message) {
            {
                std::lock_guard<std::mutex> lock(mutex_);
                for (auto &t : tasks_) {
                    if (t.id == taskId) {
                        t.progress = std::max(t.progress, std::min(99, percent));
                        t.message = message;
                        break;
                    }
                }
            }
            notify();
        },
        [this]() -> bool {
            std::lock_guard<std::mutex> lock(mutex_);
            return cancelActive_;
        });

    {
        std::lock_guard<std::mutex> lock(mutex_);
        TaskItem *self = nullptr;
        for (auto &t : tasks_)
            if (t.id == taskId) self = &t;
        if (!self) return;  // 队列在运行中被清空
        if (!tr.ok) {
            if (tr.cancelled) {
                self->state = TaskState::Cancelled;
                self->message = "已取消";
            } else {
                self->state = TaskState::Failed;
                self->error = tr.error;
                self->message = "失败：" + tr.error;
            }
            return;
        }
        self->segments = tr.segments;
        self->duration = tr.durationSeconds;
        self->engine = tr.engine.empty() ? opts.engine : tr.engine;
        self->modelPath = tr.modelPath.empty() ? opts.modelPath : tr.modelPath;

        ExportOptions eo;
        eo.formats = self->formats;
        eo.embedMp3 = self->embedUslt || self->embedSylt;
        eo.embedUslt = self->embedUslt;
        eo.embedSylt = self->embedSylt;
        eo.backup = self->backup;
        eo.metadata.title = fs::u8path(self->inputPath).stem().u8string();
        ExportResult er = exportOutputs(self->inputPath, tr.segments, eo);
        if (!er.ok) {
            self->state = TaskState::Failed;
            self->error = er.error;
            self->message = "导出失败：" + er.error;
            return;
        }
        self->outputFiles = er.files;
        self->progress = 100;
        self->state = TaskState::Done;
        self->message = "完成";
    }
}

void TaskQueue::workerLoop() {
    for (;;) {
        std::size_t index = 0;
        uint64_t taskId = 0;
        {
            std::unique_lock<std::mutex> lock(mutex_);
            cv_.wait(lock, [this, &index]() {
                return stopping_ || (!paused_ && findNextPendingLocked(&index));
            });
            if (stopping_) break;
            if (paused_) continue;
            if (!findNextPendingLocked(&index)) continue;
            tasks_[index].state = TaskState::Running;
            tasks_[index].message = "准备中…";
            tasks_[index].progress = 1;
            taskId = tasks_[index].id;
            cancelActive_ = false;
        }
        notify();
        processTaskById(taskId);
        notify();
    }
    {
        std::lock_guard<std::mutex> lock(mutex_);
        workerRunning_ = false;
    }
}

}  // namespace echolrc
