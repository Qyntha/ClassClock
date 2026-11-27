#pragma once

#include <QDate>
#include <QDialog>
#include <QHash>
#include <QString>
#include <QTime>
#include <QVector>

#include "examdata.h"

class QDateEdit;
class QLineEdit;
class QPushButton;
class QTableWidget;

// 图形化考试安排编辑器。
// 直接读写 exams.json：只替换 exams 数组和 ringtone 三个路径，
// exam_name / theme 以及其它未知字段原样保留。
class ExamEditor : public QDialog
{
    Q_OBJECT

public:
    explicit ExamEditor(const QString &examsPath, QWidget *parent = nullptr);

signals:
    void saved();     // 保存成功后发出，主窗口据此重读 exams.json 并刷新

private:
    struct Row {
        QString subject;
        QTime start;
        QTime end;
        bool endNextDay = false;   // 结束时间是否在次日（跨天考试）
    };

    void loadFile();
    void buildUi();
    void loadDay(const QDate &date);       // 内存模型 -> 表格
    void flushTable();                     // 表格 -> 内存模型
    void appendRow(const Row &row);        // 往表格里加一行控件
    void addEmptyRow();
    void browseRingtone(QLineEdit *edit);
    void openRingtoneDialog();
    void refreshRingtoneEdits();      // 模型 -> 主界面的开考/结束两行
    void syncRingtoneEdits();         // 主界面的两行 -> 模型
    bool ringtonePathOk(const QString &path, QString *why) const;
    void save();

    QString m_path;
    QString m_examName;
    QString m_themeName;
    // 五种铃声（含启用状态）；主界面只显示开考/结束，其余在「更多铃声设置」里
    QHash<QString, RingtoneEntry> m_ringtones;
    bool m_readOnly = false;               // 原文件读不出来时禁止保存
    int m_loadCode = 0;                    // 打开时的错误码（诊断用）

    // 编辑模型：日期字符串 -> 当天的行（切日期时各天的改动都留着）
    QHash<QString, QVector<Row>> m_model;
    QDate m_shownDate;
    bool m_loading = false;                // 程序化切换日期时不要触发 flush

    QDateEdit *m_dateEdit = nullptr;
    QLineEdit *m_nameEdit = nullptr;       // 考试名称（顶栏标题）
    QTableWidget *m_table = nullptr;
    QLineEdit *m_ringStartEdit = nullptr;
    QLineEdit *m_ringEndEdit = nullptr;
    QPushButton *m_saveButton = nullptr;
};
