// EchoLRC 桌面端自绘控件实现
#include "controls.h"

#include "ui.h"

#include <QAbstractItemView>
#include <QApplication>
#include <QEnterEvent>
#include <QEvent>
#include <QLineEdit>
#include <QPainter>
#include <QPainterPath>
#include <QStyleOptionComboBox>
#include <QStyleOptionButton>
#include <QStyleOptionViewItem>
#include <QStyledItemDelegate>
#include <QTimer>
#include <QVariant>

namespace {

constexpr int kComboHeight = 30;
constexpr int kPadLeft = 10;
constexpr int kArrowArea = 26;

QFont comboFont() {
    QFont f = QApplication::font();
    f.setPointSizeF(std::max(8.0, f.pointSizeF() - 0.5));
    return f;
}

// 下拉列表项：统一行高、选中高亮、悬停高亮（替换默认的粗糙系统行）
class ComboItemDelegate : public QStyledItemDelegate {
public:
    ComboItemDelegate(QObject *parent) : QStyledItemDelegate(parent) {}
    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override {
        const QSize s = QStyledItemDelegate::sizeHint(option, index);
        return QSize(s.width() + 18, 30);
    }
    void paint(QPainter *p, const QStyleOptionViewItem &option, const QModelIndex &index) const override {
        p->save();
        p->setRenderHint(QPainter::Antialiasing, true);
        const QRect r = option.rect.adjusted(3, 2, -3, -2);
        const bool sel = option.state & QStyle::State_Selected;
        const bool hov = option.state & QStyle::State_MouseOver;
        if (sel) {
            p->setPen(Qt::NoPen);
            p->setBrush(ui::color(ui::Tone::Selection));
            p->drawRoundedRect(r, 4, 4);
        } else if (hov) {
            p->setPen(Qt::NoPen);
            p->setBrush(ui::color(ui::Tone::Hover));
            p->drawRoundedRect(r, 4, 4);
        }
        p->setPen(sel ? ui::color(ui::Tone::Text) : ui::color(ui::Tone::Text));
        QFont f = comboFont();
        f.setWeight(sel ? QFont::DemiBold : QFont::Normal);
        p->setFont(f);
        const QString text = p->fontMetrics().elidedText(index.data(Qt::DisplayRole).toString(), Qt::ElideRight, r.width() - 14);
        p->drawText(r.adjusted(8, 0, -6, 0), Qt::AlignVCenter | Qt::AlignLeft, text);
        p->restore();
    }
};

void paintChevron(QPainter *p, const QPointF &center, bool up, const QColor &col) {
    p->save();
    p->setRenderHint(QPainter::Antialiasing, true);
    QPen pen(col, 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p->setPen(pen);
    p->setBrush(Qt::NoBrush);
    QPainterPath path;
    const qreal w = 3.6, h = 2.0;
    if (up) {
        path.moveTo(center.x() - w, center.y() + h);
        path.lineTo(center.x(), center.y() - h);
        path.lineTo(center.x() + w, center.y() + h);
    } else {
        path.moveTo(center.x() - w, center.y() - h);
        path.lineTo(center.x(), center.y() + h);
        path.lineTo(center.x() + w, center.y() - h);
    }
    p->drawPath(path);
    p->restore();
}

}  // namespace

AppComboBox::AppComboBox(QWidget *parent) : QComboBox(parent) {
    setFont(comboFont());
    setMinimumHeight(kComboHeight);
    setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    setMinimumContentsLength(6);
    setItemDelegate(new ComboItemDelegate(this));
    view()->setTextElideMode(Qt::ElideRight);
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::StrongFocus);
}

void AppComboBox::styleEditable() {
    setEditable(true);
    if (auto *edit = lineEdit()) {
        edit->setFrame(false);
        edit->setStyleSheet(QStringLiteral(
            "QLineEdit { background: transparent; border: none; padding: 0px; margin: 0px; color: %1; selection-background-color: %2; selection-color: %3; }")
                                .arg(ui::color(ui::Tone::Text).name(), ui::color(ui::Tone::Accent).name(), ui::color(ui::Tone::White).name()));
        edit->setFont(comboFont());
        edit->setContentsMargins(0, 0, 0, 0);
        edit->setTextMargins(0, 0, 0, 0);
        edit->installEventFilter(this);
    }
}

QSize AppComboBox::sizeHint() const {
    int w = 130;
    if (minimumContentsLength() > 0) {
        const int maxText = 220;
        QFontMetrics fm(comboFont());
        int widest = 0;
        for (int i = 0; i < count(); ++i) widest = std::max(widest, fm.horizontalAdvance(itemText(i)));
        w = std::min(maxText, widest) + kPadLeft + kArrowArea + 16;
    }
    return QSize(std::max(96, std::max(w, minimumWidth())), kComboHeight);
}

QSize AppComboBox::minimumSizeHint() const { return QSize(76, kComboHeight); }

void AppComboBox::enterEvent(QEnterEvent *event) {
    hover_ = true;
    update();
    QComboBox::enterEvent(event);
}

void AppComboBox::leaveEvent(QEvent *event) {
    hover_ = false;
    update();
    QComboBox::leaveEvent(event);
}

void AppComboBox::showPopup() {
    popupOpen_ = true;
    update();
    QComboBox::showPopup();
}

void AppComboBox::hidePopup() {
    popupOpen_ = false;
    update();
    QComboBox::hidePopup();
}

void AppComboBox::changeEvent(QEvent *event) {
    QComboBox::changeEvent(event);
    if (event->type() == QEvent::EnabledChange || event->type() == QEvent::FontChange) update();
}

bool AppComboBox::eventFilter(QObject *watched, QEvent *event) {
    if (event->type() == QEvent::FocusIn || event->type() == QEvent::FocusOut || event->type() == QEvent::Enter || event->type() == QEvent::Leave)
        QTimer::singleShot(0, this, [this]() { update(); });
    return QComboBox::eventFilter(watched, event);
}

void AppComboBox::paintEvent(QPaintEvent * /*event*/) {
    QPainter p(this);
    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    const bool enabled = isEnabled();
    const bool focused = hasFocus() || (lineEdit() && lineEdit()->hasFocus());
    QColor bg = ui::color(ui::Tone::InputBg);
    QColor border = ui::color(ui::Tone::InputBorder);
    if (!enabled) {
        bg = ui::color(ui::Tone::DisabledBg);
        border = ui::color(ui::Tone::DisabledBorder);
    } else if (popupOpen_ || focused) {
        border = ui::color(ui::Tone::Accent);
    } else if (hover_) {
        border = ui::color(ui::Tone::BorderStrong);
        bg = ui::color(ui::Tone::InputBg).lighter(ui::dark() ? 112 : 100);
    }
    p.setPen(QPen(border, focused && enabled ? 1.5 : 1.0));
    p.setBrush(bg);
    p.drawRoundedRect(r, 5, 5);

    // 文字区域（可编辑时由内嵌 QLineEdit 显示文本）
    const QRect textRect(kPadLeft, 0, width() - kPadLeft - kArrowArea - 4, height());
    p.setPen(enabled ? ui::color(ui::Tone::Text) : ui::color(ui::Tone::DisabledText));
    p.setFont(comboFont());
    if (!lineEdit()) {
        const QString text = fontMetrics().elidedText(currentText(), Qt::ElideRight, textRect.width());
        p.drawText(textRect, Qt::AlignVCenter | Qt::AlignLeft, text);
    } else {
        // 让编辑区避开右侧箭头
        const QRect er(kPadLeft, (height() - 20) / 2, width() - kPadLeft - kArrowArea - 4, 20);
        if (lineEdit()->geometry() != er) lineEdit()->setGeometry(er);
    }
    // 自绘箭头：细线 chevron（JetBrains 风格），不再使用系统粗糙三角
    paintChevron(&p, QPointF(width() - kArrowArea / 2.0 - 2, height() / 2.0 + 0.5), popupOpen_,
                 enabled ? (popupOpen_ || hover_ ? ui::color(ui::Tone::Text) : ui::color(ui::Tone::TextMuted)) : ui::color(ui::Tone::DisabledText));
    p.restore();
}

AppCheckBox::AppCheckBox(const QString &text, QWidget *parent) : QCheckBox(text, parent) {
    setCursor(Qt::PointingHandCursor);
    setAttribute(Qt::WA_Hover, true);
    setMinimumHeight(24);
    setFont(comboFont());
}

QSize AppCheckBox::sizeHint() const {
    const QFontMetrics fm(font());
    return QSize(18 + 7 + fm.horizontalAdvance(text()) + 2, 24);
}

QSize AppCheckBox::minimumSizeHint() const {
    return QSize(24, 24);
}

void AppCheckBox::enterEvent(QEnterEvent *event) {
    hover_ = true;
    update();
    QCheckBox::enterEvent(event);
}

void AppCheckBox::leaveEvent(QEvent *event) {
    hover_ = false;
    update();
    QCheckBox::leaveEvent(event);
}

void AppCheckBox::paintEvent(QPaintEvent * /*event*/) {
    QPainter p(this);
    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    const bool enabled = isEnabled();
    const bool checked = isChecked();
    const bool partial = checkState() == Qt::PartiallyChecked;
    const int box = 16;
    const QRectF boxR(1.0, (height() - box) / 2.0, box, box);
    QColor border = checked ? ui::color(ui::Tone::Accent) : ui::color(ui::Tone::ScrollHandle);
    if (hasFocus()) border = ui::color(ui::Tone::Accent);
    else if (hover_ && enabled) border = checked ? ui::color(ui::Tone::AccentHover) : ui::color(ui::Tone::TextMuted);
    if (!enabled) border = ui::color(ui::Tone::DisabledBorder);
    p.setBrush(checked || partial ? (enabled ? ui::color(ui::Tone::Accent) : ui::color(ui::Tone::PrimaryDisabledBg)) : ui::color(ui::Tone::CheckIndicatorBg));
    p.setPen(QPen(border, hover_ || hasFocus() ? 1.6 : 1.2));
    p.drawRoundedRect(boxR, 3.5, 3.5);
    if (checked || partial) {
        QPen pen(ui::color(ui::Tone::White), 1.9, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        p.setPen(pen);
        p.setBrush(Qt::NoBrush);
        if (partial) {
            p.drawLine(QPointF(boxR.left() + 3.5, boxR.center().y()), QPointF(boxR.right() - 3.5, boxR.center().y()));
        } else {
            QPainterPath tick;
            tick.moveTo(boxR.left() + 3.4, boxR.top() + 8.4);
            tick.lineTo(boxR.left() + 6.9, boxR.top() + 11.9);
            tick.lineTo(boxR.right() - 3.4, boxR.top() + 4.7);
            p.drawPath(tick);
        }
    }
    // 文本：可用宽度不足时在末尾省略，不绘制到控件外（修复窗口变窄时文字被截断/遮挡的问题）
    const QRect tr = rect().adjusted(box + 9, 0, -1, 0);
    p.setFont(font());
    p.setPen(enabled ? ui::color(ui::Tone::Text) : ui::color(ui::Tone::DisabledText));
    const QString shown = p.fontMetrics().elidedText(text(), Qt::ElideRight, std::max(0, tr.width()));
    p.drawText(tr, Qt::AlignVCenter | Qt::AlignLeft, shown);
    p.restore();
}

ElidedLabel::ElidedLabel(const QString &text, QWidget *parent) : QLabel(text, parent) {
    setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    setMinimumWidth(24);
}

QSize ElidedLabel::sizeHint() const {
    const QFontMetrics fm(font());
    return QSize(fm.horizontalAdvance(text()) + 4, std::max(fm.height() + 2, 18));
}

QSize ElidedLabel::minimumSizeHint() const {
    return QSize(24, std::max(fontMetrics().height() + 2, 18));
}

void ElidedLabel::refreshTip() {
    const QFontMetrics fm(font());
    setToolTip(fm.horizontalAdvance(text()) > width() ? text() : QString());
}

void ElidedLabel::setText(const QString &text) {
    QLabel::setText(text);
    refreshTip();
    updateGeometry();
    update();
}

void ElidedLabel::paintEvent(QPaintEvent * /*event*/) {
    QPainter p(this);
    p.save();
    // 让 QSS 的 color 生效：QLabel 用调色板 WindowText
    p.setPen(palette().color(QPalette::WindowText));
    p.setFont(font());
    const QRect r = contentsRect();
    const QString shown = p.fontMetrics().elidedText(text(), Qt::ElideRight, r.width());
    int align = Qt::AlignVCenter | Qt::AlignLeft;
    if (alignment() & Qt::AlignRight) align = Qt::AlignVCenter | Qt::AlignRight;
    else if (alignment() & Qt::AlignHCenter) align = Qt::AlignVCenter | Qt::AlignHCenter;
    p.drawText(r, align, shown);
    p.restore();
}
