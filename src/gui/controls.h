// EchoLRC 桌面端自绘控件：JetBrains New UI 风格的下拉框与勾选框（随主题变色、焦点/hover 反馈、窄窗口自动省略文字）
#pragma once

#include <QCheckBox>
#include <QComboBox>
#include <QLabel>
#include <QEvent>

class AppComboBox : public QComboBox {
public:
    explicit AppComboBox(QWidget *parent = nullptr);
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;
    // 对可编辑下拉框（如识别语言）调用：让内嵌 QLineEdit 透明并与自绘边框融合
    void styleEditable();

protected:
    void paintEvent(QPaintEvent *event) override;
    void showPopup() override;
    void hidePopup() override;
    void enterEvent(QEnterEvent *event) override;
    void leaveEvent(QEvent *event) override;
    void changeEvent(QEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    bool hover_ = false;
    bool popupOpen_ = false;
};

class AppCheckBox : public QCheckBox {
public:
    explicit AppCheckBox(const QString &text, QWidget *parent = nullptr);
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;
    void enterEvent(QEnterEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    bool hover_ = false;
};

// 单行省略标签：宽度不足时自动以 … 收尾，并在悬停/焦点提示完整原文；避免窗口变窄后文字被硬裁切
class ElidedLabel : public QLabel {
public:
    explicit ElidedLabel(const QString &text = QString(), QWidget *parent = nullptr);
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;
    void setText(const QString &text);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    void refreshTip();
};
