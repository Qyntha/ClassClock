#include "exameditor.h"

#include "examdata.h"
#include "ringtonedialog.h"

#include <QComboBox>
#include <QDateEdit>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSaveFile>
#include <QTableWidget>
#include <QTimeEdit>
#include <QVBoxLayout>

#include <algorithm>

namespace {
const QString kDateFormat = QStringLiteral("yyyy-MM-dd");
const QString kDateTimeFormat = QStringLiteral("yyyy-MM-dd HH:mm");

const QStringList kSubjects = {
    QStringLiteral("语文"), QStringLiteral("数学"), QStringLiteral("英语"),
    QStringLiteral("物理"), QStringLiteral("化学"), QStringLiteral("生物"),
    QStringLiteral("历史"), QStringLiteral("地理"), QStringLiteral("政治"),
    QStringLiteral("体育"), QStringLiteral("音乐"), QStringLiteral("美术"),
};

// 上下箭头一次走 15 分钟；但键盘仍然可以直接敲任意分钟（不限制 15 的倍数）
class MinuteStepTimeEdit : public QTimeEdit
{
public:
    explicit MinuteStepTimeEdit(const QTime &time, QWidget *parent = nullptr)
        : QTimeEdit(time, parent)
    {
        setDisplayFormat(QStringLiteral("HH:mm"));
    }

protected:
    void stepBy(int steps) override
    {
        setTime(time().addSecs(steps * 15 * 60));
    }
};

QString dayKey(const QDate &date)
{
    return date.toString(kDateFormat);
}
} // namespace

ExamEditor::ExamEditor(const QString &examsPath, QWidget *parent)
    : QDialog(parent)
    , m_path(examsPath)
{
    setWindowTitle(QStringLiteral("编辑考试安排"));
    resize(960, 760);

    loadFile();
    buildUi();

    // 默认日期：今天有考试就看今天，否则落到最近一个有考试的日期
    QDate initial = QDate::currentDate();
    if (!m_model.isEmpty() && !m_model.contains(dayKey(initial))) {
        QList<QDate> dates;
        for (const QString &key : m_model.keys())
            dates.append(QDate::fromString(key, kDateFormat));
        std::sort(dates.begin(), dates.end());
        initial = dates.first();
        for (const QDate &date : dates) {
            if (date <= QDate::currentDate())
                initial = date;
        }
    }
    m_loading = true;
    m_dateEdit->setDate(initial);
    m_loading = false;
    loadDay(initial);
}

void ExamEditor::loadFile()
{
    const ExamFile file = loadExamFile(m_path);
    m_examName = file.examName;
    m_themeName = file.themeName.isEmpty() ? QStringLiteral("light") : file.themeName;
    m_ringtones.clear();
    for (const QString &kind : kRingtoneKinds) {
        m_ringtones.insert(kind, RingtoneEntry{file.ringtone.value(kind),
                                               !file.ringtoneDisabled.contains(kind)});
    }
    m_loadCode = file.errorCode;

    // 文件不存在时允许直接新建；其它致命错误（语法错、没权限…）禁止保存，
    // 免得把原有内容冲掉
    m_readOnly = examcode::isFatal(m_loadCode) && m_loadCode != examcode::NotFound;

    for (const Exam &exam : file.exams) {
        m_model[dayKey(exam.start.date())].append(
            Row{exam.subject, exam.start.time(), exam.end.time(),
                exam.end.date() > exam.start.date()});
    }
}

void ExamEditor::buildUi()
{
    auto *root = new QVBoxLayout(this);

    // ---- 考试名称（顶部标题）----
    auto *nameRow = new QHBoxLayout;
    nameRow->addWidget(new QLabel(QStringLiteral("考试名称：")));
    m_nameEdit = new QLineEdit(this);
    m_nameEdit->setPlaceholderText(QStringLiteral("考试时钟"));
    // 打开时回填文件里的名字；文件里是空的话显示默认的「考试时钟」
    m_nameEdit->setText(m_examName.isEmpty() ? QStringLiteral("考试时钟") : m_examName);
    nameRow->addWidget(m_nameEdit, 1);
    root->addLayout(nameRow);

    // ---- 日期选择 ----
    auto *dateRow = new QHBoxLayout;
    dateRow->addWidget(new QLabel(QStringLiteral("日期：")));
    m_dateEdit = new QDateEdit(QDate::currentDate());
    m_dateEdit->setCalendarPopup(true);
    m_dateEdit->setDisplayFormat(QStringLiteral("yyyy-MM-dd"));
    m_dateEdit->setMinimumWidth(160);
    dateRow->addWidget(m_dateEdit);
    dateRow->addStretch();
    root->addLayout(dateRow);

    connect(m_dateEdit, &QDateEdit::dateChanged, this, [this](const QDate &date) {
        if (m_loading)
            return;
        flushTable();
        loadDay(date);
    });

    // ---- 当天考试表格 ----
    m_table = new QTableWidget(0, 5, this);
    m_table->setHorizontalHeaderLabels(
        {QStringLiteral("科目"), QStringLiteral("开始时间"),
         QStringLiteral("结束时间"), QStringLiteral("结束日"),
         QStringLiteral("操作")});
    m_table->verticalHeader()->setVisible(false);
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Fixed);
    m_table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Fixed);
    m_table->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Fixed);
    m_table->horizontalHeader()->setSectionResizeMode(4, QHeaderView::Fixed);
    m_table->setColumnWidth(1, 120);
    m_table->setColumnWidth(2, 120);
    m_table->setColumnWidth(3, 90);
    m_table->setColumnWidth(4, 90);
    m_table->setSelectionMode(QAbstractItemView::NoSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    root->addWidget(m_table, 1);

    // ---- 铃声设置 ----
    auto *ringBox = new QGroupBox(QStringLiteral("铃声设置（仅支持 .wav）"), this);
    auto *form = new QFormLayout(ringBox);

    auto makeRingRow = [this](QLineEdit **slot) {
        auto *row = new QHBoxLayout;
        auto *edit = new QLineEdit;
        edit->setPlaceholderText(QStringLiteral("留空表示该场景不播放"));
        auto *browse = new QPushButton(QStringLiteral("浏览..."));
        connect(browse, &QPushButton::clicked, this, [this, edit] { browseRingtone(edit); });
        row->addWidget(edit, 1);
        row->addWidget(browse);
        *slot = edit;
        return row;
    };
    form->addRow(QStringLiteral("开考铃声："), makeRingRow(&m_ringStartEdit));
    form->addRow(QStringLiteral("结束铃声："), makeRingRow(&m_ringEndEdit));

    // 原来的「五分钟提醒」一栏，换成打开详细设置的按钮
    auto *moreButton = new QPushButton(QStringLiteral("更多铃声设置…"), ringBox);
    connect(moreButton, &QPushButton::clicked, this, &ExamEditor::openRingtoneDialog);
    form->addRow(QStringLiteral("提醒铃声："), moreButton);
    root->addWidget(ringBox);

    refreshRingtoneEdits();

    // ---- 底部按钮 ----
    auto *bottom = new QHBoxLayout;
    auto *addButton = new QPushButton(QStringLiteral("+ 添加一场"), this);
    connect(addButton, &QPushButton::clicked, this, &ExamEditor::addEmptyRow);
    bottom->addWidget(addButton);
    bottom->addStretch();

    auto *cancelButton = new QPushButton(QStringLiteral("取消"), this);
    connect(cancelButton, &QPushButton::clicked, this, &QDialog::reject);
    m_saveButton = new QPushButton(QStringLiteral("保存"), this);
    m_saveButton->setDefault(true);           // 回车即保存
    connect(m_saveButton, &QPushButton::clicked, this, &ExamEditor::save);
    bottom->addWidget(cancelButton);
    bottom->addWidget(m_saveButton);
    root->addLayout(bottom);

    if (m_readOnly) {
        // 原文件读不出来时保存会把 exam_name / theme / ringtone 全冲掉，直接禁用
        m_saveButton->setEnabled(false);
        QMessageBox::warning(
            this, QStringLiteral("无法读取 exams.json（%1）").arg(examcode::tag(m_loadCode)),
            QStringLiteral("%1\n\n为避免覆盖原文件，保存已禁用。\n\n%2")
                .arg(examcode::summary(m_loadCode), examcode::advice(m_loadCode)));
    } else if (m_loadCode == examcode::NotFound) {
        QMessageBox::information(
            this, QStringLiteral("未找到 exams.json（E101）"),
            QStringLiteral("保存时会在下面这个位置新建文件：\n%1\n\n%2")
                .arg(m_path, examcode::advice(examcode::NotFound)));
    }
}

void ExamEditor::appendRow(const Row &row)
{
    const int index = m_table->rowCount();
    m_table->insertRow(index);
    m_table->setRowHeight(index, 56);

    // 科目：QLineEdit（可打字）+ QComboBox（快捷选）
    auto *cell = new QWidget(m_table);
    auto *cellLayout = new QHBoxLayout(cell);
    cellLayout->setContentsMargins(4, 4, 4, 4);
    auto *subjectEdit = new QLineEdit(row.subject, cell);
    subjectEdit->setPlaceholderText(QStringLiteral("科目名称"));
    auto *subjectCombo = new QComboBox(cell);
    subjectCombo->addItems(kSubjects);
    subjectCombo->setCurrentIndex(-1);
    subjectCombo->setPlaceholderText(QStringLiteral("快捷选择"));
    subjectCombo->setMinimumWidth(120);
    cellLayout->addWidget(subjectEdit, 1);
    cellLayout->addWidget(subjectCombo);
    m_table->setCellWidget(index, 0, cell);
    connect(subjectCombo, &QComboBox::currentTextChanged,
            subjectEdit, &QLineEdit::setText);

    // 时间：QTimeEdit，箭头 15 分钟一档，也可以直接敲
    m_table->setCellWidget(index, 1, new MinuteStepTimeEdit(row.start, m_table));
    m_table->setCellWidget(index, 2, new MinuteStepTimeEdit(row.end, m_table));

    // 结束日：当天 / 次日（跨天考试）
    auto *dayCombo = new QComboBox(m_table);
    dayCombo->addItems({QStringLiteral("当天"), QStringLiteral("次日")});
    dayCombo->setCurrentIndex(row.endNextDay ? 1 : 0);
    m_table->setCellWidget(index, 3, dayCombo);

    // 操作：删除
    auto *deleteButton = new QPushButton(QStringLiteral("删除"), m_table);
    m_table->setCellWidget(index, 4, deleteButton);
    connect(deleteButton, &QPushButton::clicked, this, [this, deleteButton] {
        for (int r = 0; r < m_table->rowCount(); ++r) {
            if (m_table->cellWidget(r, 4) == deleteButton) {
                m_table->removeRow(r);
                break;
            }
        }
    });
}

void ExamEditor::loadDay(const QDate &date)
{
    m_shownDate = date;
    m_table->setRowCount(0);
    const QVector<Row> rows = m_model.value(dayKey(date));
    for (const Row &row : rows)
        appendRow(row);
}

void ExamEditor::flushTable()
{
    if (!m_shownDate.isValid())
        return;

    QVector<Row> rows;
    for (int r = 0; r < m_table->rowCount(); ++r) {
        auto *cell = m_table->cellWidget(r, 0);
        auto *subjectEdit = cell ? cell->findChild<QLineEdit *>() : nullptr;
        auto *startEdit = qobject_cast<QTimeEdit *>(m_table->cellWidget(r, 1));
        auto *endEdit = qobject_cast<QTimeEdit *>(m_table->cellWidget(r, 2));
        auto *dayCombo = qobject_cast<QComboBox *>(m_table->cellWidget(r, 3));
        if (!subjectEdit || !startEdit || !endEdit)
            continue;
        rows.append(Row{subjectEdit->text().trimmed(), startEdit->time(), endEdit->time(),
                        dayCombo && dayCombo->currentIndex() == 1});
    }

    const QString key = dayKey(m_shownDate);
    if (rows.isEmpty())
        m_model.remove(key);
    else
        m_model.insert(key, rows);
}

void ExamEditor::addEmptyRow()
{
    appendRow(Row{QString(), QTime(8, 0), QTime(9, 0), false});
    m_table->scrollToBottom();
    if (auto *cell = m_table->cellWidget(m_table->rowCount() - 1, 0)) {
        if (auto *edit = cell->findChild<QLineEdit *>())
            edit->setFocus();        // 直接把光标放到科目输入框
    }
}

bool ExamEditor::ringtonePathOk(const QString &path, QString *why) const
{
    const QFileInfo info(path);
    if (!info.exists() || !info.isFile()) {
        if (why)
            *why = QStringLiteral("文件不存在：\n%1").arg(path);
        return false;
    }
    if (info.suffix().compare(QStringLiteral("wav"), Qt::CaseInsensitive) != 0) {
        if (why)
            *why = QStringLiteral("只支持 .wav 文件：\n%1").arg(path);
        return false;
    }
    return true;
}

void ExamEditor::refreshRingtoneEdits()
{
    auto apply = [this](const QString &kind, QLineEdit *edit) {
        if (!edit)
            return;
        const RingtoneEntry entry = m_ringtones.value(kind);
        edit->setText(entry.path);
        // 在「更多铃声设置」里停用的铃声，主界面这一行也压灰
        edit->setStyleSheet(entry.enabled ? QString() : QStringLiteral("color: #9ca3af;"));
    };
    apply(QStringLiteral("start"), m_ringStartEdit);
    apply(QStringLiteral("end"), m_ringEndEdit);
}

void ExamEditor::syncRingtoneEdits()
{
    if (m_ringStartEdit)
        m_ringtones[QStringLiteral("start")].path = m_ringStartEdit->text().trimmed();
    if (m_ringEndEdit)
        m_ringtones[QStringLiteral("end")].path = m_ringEndEdit->text().trimmed();
}

void ExamEditor::openRingtoneDialog()
{
    syncRingtoneEdits();
    RingtoneDialog dialog(m_ringtones, this);
    if (dialog.exec() == QDialog::Accepted) {
        m_ringtones = dialog.entries();
        refreshRingtoneEdits();
    }
}

void ExamEditor::browseRingtone(QLineEdit *edit)
{
    // 没选过就从程序自带的 Sounds 目录开始找，省得老师到处翻
    QString startDir = QDir::homePath();
    if (!edit->text().isEmpty())
        startDir = QFileInfo(edit->text()).absolutePath();
    else if (!soundsDirectory().isEmpty())
        startDir = soundsDirectory();
    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("选择铃声"), startDir,
        QStringLiteral("WAV 音频 (*.wav)"));
    if (path.isEmpty())
        return;

    QString why;
    if (!ringtonePathOk(path, &why)) {
        QMessageBox::warning(this, QStringLiteral("铃声不可用"), why);
        return;
    }
    // 存绝对路径（Windows 原生分隔符显示，写文件时再转回正斜杠）
    edit->setText(QDir::toNativeSeparators(path));
}

void ExamEditor::save()
{
    flushTable();

    // 考试名称：留空就回退到「考试时钟」
    const QString examName = m_nameEdit->text().trimmed().isEmpty()
                                 ? QStringLiteral("考试时钟")
                                 : m_nameEdit->text().trimmed();

    // 1) 逐行校验：科目不能空、结束必须晚于开始、单场不超过 24 小时
    struct Entry {
        QString subject;
        QDateTime start;
        QDateTime end;
    };
    QVector<Entry> entries;
    QStringList problems;
    for (auto it = m_model.cbegin(); it != m_model.cend(); ++it) {
        const QDate startDate = QDate::fromString(it.key(), kDateFormat);
        for (const Row &row : it.value()) {
            if (row.subject.trimmed().isEmpty()) {
                problems << QStringLiteral("%1：有一场考试没填科目").arg(it.key());
                continue;
            }
            if (!startDate.isValid()) {
                problems << QStringLiteral("%1：日期格式不对").arg(it.key());
                continue;
            }

            const QDateTime start(startDate, row.start);
            const QDateTime end(startDate.addDays(row.endNextDay ? 1 : 0), row.end);
            if (end <= start) {
                problems << QStringLiteral("%1 %2：结束时间必须晚于开始时间"
                                           "（跨天请把结束日设为「次日」）")
                                .arg(it.key(), row.subject);
                continue;
            }
            if (start.secsTo(end) > 24 * 3600) {
                problems << QStringLiteral("%1 %2：单场考试不能超过 24 小时")
                                .arg(it.key(), row.subject);
                continue;
            }
            entries.append(Entry{row.subject.trimmed(), start, end});
        }
    }
    if (!problems.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("无法保存"), problems.join(QLatin1Char('\n')));
        return;
    }

    // 2) 铃声校验（只校验"启用且有路径"的；停用的允许路径失效）
    syncRingtoneEdits();
    QStringList badRingtones;
    for (const QString &kind : kRingtoneKinds) {
        const RingtoneEntry entry = m_ringtones.value(kind);
        if (!entry.enabled || entry.path.trimmed().isEmpty())
            continue;
        QString why;
        if (!ringtonePathOk(entry.path, &why))
            badRingtones << why;
    }
    if (!badRingtones.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("铃声不可用"),
                             badRingtones.join(QStringLiteral("\n\n")));
        return;
    }

    // 3) 按开始时间升序，并检查重叠（上一场结束 == 下一场开始是允许的）
    std::sort(entries.begin(), entries.end(),
              [](const Entry &a, const Entry &b) { return a.start < b.start; });
    for (int i = 1; i < entries.size(); ++i) {
        const Entry &prev = entries.at(i - 1);
        const Entry &cur = entries.at(i);
        if (cur.start < prev.end) {
            problems << QStringLiteral("%1（%2）与 %3（%4）时间重叠")
                            .arg(prev.subject,
                                 prev.start.toString(kDateTimeFormat),
                                 cur.subject,
                                 cur.start.toString(kDateTimeFormat));
        }
    }
    if (!problems.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("无法保存"), problems.join(QLatin1Char('\n')));
        return;
    }

    // 4) 保留原文件里的其它字段（exam_name / theme / ringtone 覆盖，其余原样）
    QJsonObject root;
    {
        // 注意：这个句柄必须在 QSaveFile 提交之前关掉。Windows 下还有一个普通
        // 读句柄开着时，QSaveFile 的「替换原文件」会失败（共享冲突）。
        QFile existing(m_path);
        if (existing.open(QIODevice::ReadOnly)) {
            root = QJsonDocument::fromJson(existing.readAll()).object();
            existing.close();
        }
    }

    root.insert(QStringLiteral("exam_name"), examName);
    root.insert(QStringLiteral("theme"), m_themeName);
    m_examName = examName;          // 连续保存时保持一致

    QJsonObject ringObject;
    QJsonArray disabledRingtones;
    for (const QString &kind : kRingtoneKinds) {
        const RingtoneEntry entry = m_ringtones.value(kind);
        if (!entry.path.trimmed().isEmpty())
            ringObject.insert(kind, QDir::fromNativeSeparators(entry.path.trimmed()));
        if (!entry.enabled)
            disabledRingtones.append(kind);
    }
    if (!disabledRingtones.isEmpty())
        ringObject.insert(QStringLiteral("disabled"), disabledRingtones);
    root.insert(QStringLiteral("ringtone"), ringObject);

    QJsonArray array;
    for (const Entry &entry : entries) {
        array.append(QJsonObject{
            {QStringLiteral("subject"), entry.subject},
            {QStringLiteral("start"), entry.start.toString(kDateTimeFormat)},
            {QStringLiteral("end"), entry.end.toString(kDateTimeFormat)},
        });
    }
    root.insert(QStringLiteral("exams"), array);

    // 5) 写文件（QSaveFile：写失败不会留下半截文件）
    QSaveFile file(m_path);
    if (!file.open(QIODevice::WriteOnly)) {
        QMessageBox::critical(
            this, QStringLiteral("保存失败（%1）").arg(examcode::tag(examcode::SaveFailed)),
            QStringLiteral("无法写入 exams.json：\n%1\n\n%2")
                .arg(file.errorString(), examcode::advice(examcode::SaveFailed)));
        return;
    }
    file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    if (!file.commit()) {
        QMessageBox::critical(
            this, QStringLiteral("保存失败（%1）").arg(examcode::tag(examcode::SaveFailed)),
            QStringLiteral("写入失败，改动没有保存：\n%1\n\n%2")
                .arg(file.errorString(), examcode::advice(examcode::SaveFailed)));
        return;
    }

    emit saved();
    accept();
}
