// 时间轴可视化控件实现
#include "timelineview.h"
#include "ui.h"

#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QToolTip>

#include <algorithm>
#include <cmath>

namespace {

constexpr int kLeftPad = 16;
constexpr int kRightPad = 16;
constexpr int kRulerHeight = 26;
constexpr int kRowHeight = 34;
constexpr int kRowGap = 8;

QString formatClock(double seconds) {
    if (seconds < 0) seconds = 0;
    int total = static_cast<int>(std::floor(seconds));
    int m = total / 60;
    int s = total % 60;
    if (seconds < 10 && std::fabs(seconds - total) > 0.001)
        return QString("%1:%2.%3").arg(m).arg(s, 2, 10, QChar('0')).arg(static_cast<int>((seconds - total) * 10));
    return QString("%1:%2").arg(m, 2, 10, QChar('0')).arg(s, 2, 10, QChar('0'));
}

}  // namespace

TimelineView::TimelineView(QWidget *parent) : QWidget(parent) {
    setMouseTracking(true);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    setObjectName("timelineView");
    setToolTip(ui::tr("点击字幕块选中该句"));
}

void TimelineView::setSegments(const std::vector<echolrc::Segment> &segments) {
    segments_ = segments;
    if (selected_ >= static_cast<int>(segments_.size())) selected_ = -1;
    double maxEnd = 0;
    for (const auto &s : segments_) maxEnd = std::max(maxEnd, s.end);
    if (maxEnd > duration_) duration_ = maxEnd;
    update();
}

void TimelineView::setDuration(double seconds) {
    if (seconds > 0) duration_ = std::max(duration_, seconds);
    else duration_ = 0;
    update();
}

void TimelineView::setSelected(int index) {
    selected_ = index;
    update();
}

double TimelineView::xForTime(double seconds, int width) const {
    const double usable = std::max(1, width - kLeftPad - kRightPad);
    const double total = duration_ > 0 ? duration_ : 1.0;
    return kLeftPad + std::max(0.0, std::min(1.0, seconds / total)) * usable;
}

double TimelineView::timeForX(double x, int width) const {
    const double usable = std::max(1, width - kLeftPad - kRightPad);
    const double total = duration_ > 0 ? duration_ : 1.0;
    return std::max(0.0, std::min(1.0, (x - kLeftPad) / usable)) * total;
}

void TimelineView::paintEvent(QPaintEvent * /*event*/) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    const QRectF bg = rect();
    QPainterPath bgPath;
    bgPath.addRoundedRect(bg.adjusted(0.5, 0.5, -0.5, -0.5), 10, 10);
    QLinearGradient grad(bg.topLeft(), bg.bottomLeft());
    grad.setColorAt(0.0, ui::color(ui::Tone::TimelineTop));
    grad.setColorAt(1.0, ui::color(ui::Tone::TimelineBottom));
    p.fillPath(bgPath, grad);
    p.setPen(QPen(ui::color(ui::Tone::TimelineBorder), 1));
    p.drawPath(bgPath);

    const int w = width();
    const double total = duration_ > 0 ? duration_ : 1.0;
    // 刻度尺
    p.setFont(QFont(QStringLiteral("Microsoft YaHei UI"), 8));
    double tickStep = 1.0;
    if (total > 30) tickStep = 5;
    if (total > 120) tickStep = 15;
    if (total > 600) tickStep = 60;
    if (total > 3600) tickStep = 300;
    for (double t = 0; t <= total + 1e-6; t += tickStep) {
        const double x = xForTime(t, w);
        p.setPen(QPen(ui::color(ui::Tone::TimelineRuler), 1));
        p.drawLine(QPointF(x, kRulerHeight - 5), QPointF(x, height() - 6));
        p.setPen(ui::color(ui::Tone::TimelineRuler));
        p.drawText(QPointF(x + 4, kRulerHeight - 8), formatClock(t));
    }
    if (segments_.empty()) {
        p.setPen(ui::color(ui::Tone::TimelineEmptyText));
        p.setFont(QFont(QStringLiteral("Microsoft YaHei UI"), 10));
        p.drawText(rect().adjusted(0, kRulerHeight, 0, 0), Qt::AlignCenter,
                   QStringLiteral("识别完成后，这里会显示时间轴分段；点击字幕块可选中校对"));
        return;
    }

    int row[2] = {0, 0};
    const QRectF content = rect().adjusted(0, kRulerHeight, 0, 0);
    for (std::size_t i = 0; i < segments_.size(); ++i) {
        const auto &seg = segments_[i];
        double x0 = xForTime(seg.start, w);
        double x1 = xForTime(seg.end, w);
        if (x1 - x0 < 3.0) x1 = x0 + 3.0;
        if (x1 > w - 4) x1 = w - 4;
        const int lane = ((x0 + x1) / 2 < w / 2) ? 0 : 1;
        const int laneY = kRulerHeight + 6 + lane * (kRowHeight + kRowGap) + (lane == 0 ? 0 : 0);
        const bool sel = static_cast<int>(i) == selected_;
        const bool hov = static_cast<int>(i) == hover_;
        const QRectF block(x0, laneY, std::max(3.0, x1 - x0), kRowHeight);
        const QRectF clipped = block.intersected(content.adjusted(2, 0, -2, 0));
        if (clipped.width() < 2) continue;

        QLinearGradient bgrad(block.topLeft(), block.bottomRight());
        if (sel) {
            bgrad.setColorAt(0.0, ui::color(ui::Tone::SegSelectedA));
            bgrad.setColorAt(1.0, ui::color(ui::Tone::SegSelectedB));
        } else if (hov) {
            bgrad.setColorAt(0.0, ui::color(ui::Tone::SegHoverA));
            bgrad.setColorAt(1.0, ui::color(ui::Tone::SegHoverB));
        } else {
            bgrad.setColorAt(0.0, ui::color(ui::Tone::SegNormalA));
            bgrad.setColorAt(1.0, ui::color(ui::Tone::SegNormalB));
        }
        QPainterPath path;
        path.addRoundedRect(clipped, 6, 6);
        p.fillPath(path, bgrad);
        if (sel) {
            p.setPen(QPen(ui::color(ui::Tone::SegSelectedText), 1.4));
            p.drawPath(path);
        } else {
            p.setPen(QPen(ui::color(ui::Tone::SegBorder), 1));
            p.drawPath(path);
        }
        if (clipped.width() > 26) {
            p.save();
            p.setClipRect(clipped.adjusted(7, 0, -6, 0));
            p.setPen(sel ? ui::color(ui::Tone::SegSelectedText) : ui::color(ui::Tone::SegText));
            p.setFont(QFont(QStringLiteral("Microsoft YaHei UI"), 9, sel ? QFont::DemiBold : QFont::Normal));
            const QString text = QString::fromStdString(seg.text);
            const QString elided = p.fontMetrics().elidedText(text, Qt::ElideRight, static_cast<int>(clipped.width() - 14));
            p.drawText(clipped.adjusted(7, 0, -6, 0), Qt::AlignVCenter | Qt::AlignLeft, elided);
            p.restore();
        }
        ++row[lane];
    }
    (void)row;
}

void TimelineView::mousePressEvent(QMouseEvent *event) {
    if (event->button() != Qt::LeftButton) return;
    const double t = timeForX(event->position().x(), width());
    int best = -1;
    double bestLen = 1e18;
    for (std::size_t i = 0; i < segments_.size(); ++i) {
        const auto &s = segments_[i];
        if (t >= s.start - 0.05 && t <= s.end + 0.05) {
            const double len = s.end - s.start;
            if (len < bestLen) {
                bestLen = len;
                best = static_cast<int>(i);
            }
        }
    }
    if (best >= 0) {
        setSelected(best);
        emit segmentClicked(best);
    }
    QWidget::mousePressEvent(event);
}

void TimelineView::mouseMoveEvent(QMouseEvent *event) {
    const double t = timeForX(event->position().x(), width());
    int found = -1;
    for (std::size_t i = 0; i < segments_.size(); ++i) {
        const auto &s = segments_[i];
        if (t >= s.start && t <= s.end) {
            found = static_cast<int>(i);
            break;
        }
    }
    if (found != hover_) {
        hover_ = found;
        update();
    }
    if (found >= 0) {
        const auto &s = segments_[found];
        setToolTip(QString("[%1 → %2] %3")
                       .arg(formatClock(s.start), formatClock(s.end), QString::fromStdString(s.text)));
    } else {
        setToolTip(ui::tr("点击字幕块选中该句"));
    }
    QWidget::mouseMoveEvent(event);
}

void TimelineView::leaveEvent(QEvent *event) {
    if (hover_ != -1) {
        hover_ = -1;
        update();
    }
    QWidget::leaveEvent(event);
}
