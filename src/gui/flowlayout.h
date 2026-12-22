// 自适应流式布局：控件按可用宽度自动换行，窗口变窄时不会互相挤压或被裁掉
#pragma once

#include <QLayout>
#include <QList>
#include <QRect>
#include <QSize>

class FlowLayout : public QLayout {
public:
    explicit FlowLayout(QWidget *parent = nullptr, int hSpacing = 8, int vSpacing = 8);
    ~FlowLayout() override;

    void addItem(QLayoutItem *item) override;
    int count() const override;
    QLayoutItem *itemAt(int index) const override;
    QLayoutItem *takeAt(int index) override;
    Qt::Orientations expandingDirections() const override;
    bool hasHeightForWidth() const override;
    int heightForWidth(int width) const override;
    QSize minimumSize() const override;
    QSize sizeHint() const override;
    void setGeometry(const QRect &rect) override;

    int horizontalSpacing() const { return hSpace_; }
    int verticalSpacing() const { return vSpace_; }

private:
    int doLayout(const QRect &rect, bool testOnly) const;
    QList<QLayoutItem *> items_;
    int hSpace_;
    int vSpace_;
};
