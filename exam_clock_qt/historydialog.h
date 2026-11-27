#pragma once

#include <QColor>
#include <QDialog>

#include "theme.h"

class QScrollArea;
class QWidget;

// 历史版本面板：本地只读更新记录。
// 数据是 historydialog.cpp 里的 C++ 常量数组，不解析 md/json；
// 当前版本由 version.h 的 APP_VERSION_STRING 比对，不写死。
class HistoryDialog : public QDialog
{
public:
    explicit HistoryDialog(const theme::Palette &palette, QWidget *parent = nullptr);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    void buildUi();

    const theme::Palette &m_palette;
    QColor m_panelBg;
    QColor m_border;
    QScrollArea *m_scroll = nullptr;
};
