// 时间轴可视化控件：将识别分段绘制为可点击的字幕块，便于人工校对
#pragma once

#include "echolrc/echolrc.h"

#include <QWidget>
#include <vector>

class TimelineView : public QWidget {
    Q_OBJECT
public:
    explicit TimelineView(QWidget *parent = nullptr);

    void setSegments(const std::vector<echolrc::Segment> &segments);
    void setDuration(double seconds);
    void setSelected(int index);
    int selected() const { return selected_; }
    const std::vector<echolrc::Segment> &segments() const { return segments_; }

    QSize sizeHint() const override { return {640, 156}; }
    QSize minimumSizeHint() const override { return {320, 132}; }

signals:
    void segmentClicked(int index);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    double xForTime(double seconds, int width) const;
    double timeForX(double x, int width) const;

    std::vector<echolrc::Segment> segments_;
    double duration_ = 0.0;
    int selected_ = -1;
    int hover_ = -1;
};
