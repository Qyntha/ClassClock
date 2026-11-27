#pragma once

#include <QDialog>
#include <QHash>
#include <QString>

#include "examdata.h"
#include "ringtone.h"

class QLabel;
class QLineEdit;
class QPushButton;

// 「更多铃声设置」窗口：
// 五种铃声（开考 / 30 分钟 / 15 分钟 / 5 分钟 / 结束），
// 每行 = 路径输入框 + 「试听」+「停用」+「浏览...」按钮。
class RingtoneDialog : public QDialog
{
    Q_OBJECT

public:
    explicit RingtoneDialog(const QHash<QString, RingtoneEntry> &entries,
                            QWidget *parent = nullptr);

    // 点「确定」后由调用方取回；点「取消」时调用方应忽略
    QHash<QString, RingtoneEntry> entries() const { return m_entries; }

protected:
    // 点「确定」时先把输入框里的手输/粘贴路径回写模型，再做和主编辑器一致的校验
    void accept() override;

private:
    void browse(const QString &kind);
    void preview(const QString &kind);
    void toggleEnabled(const QString &kind);
    void refreshRow(const QString &kind);
    bool ringtonePathOk(const QString &path, QString *why) const;

    QHash<QString, RingtoneEntry> m_entries;
    QHash<QString, QLineEdit *> m_edits;
    QHash<QString, QPushButton *> m_toggleButtons;
    QHash<QString, QLabel *> m_labels;
    Ringtone m_preview;          // 试听用，与正式播放互不影响
};
