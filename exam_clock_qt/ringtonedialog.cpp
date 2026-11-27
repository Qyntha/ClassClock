#include "ringtonedialog.h"

#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QStringList>
#include <QTimer>
#include <QVBoxLayout>

namespace {
const QString kMutedColor = QStringLiteral("color: #9ca3af;");
}

RingtoneDialog::RingtoneDialog(const QHash<QString, RingtoneEntry> &entries, QWidget *parent)
    : QDialog(parent)
    , m_entries(entries)
{
    setWindowTitle(QStringLiteral("更多铃声设置"));
    setMinimumWidth(760);

    auto *root = new QVBoxLayout(this);

    auto *hint = new QLabel(
        QStringLiteral("只支持 .wav 文件。点「试听」可预览，点「停用」后该铃声不会播放，"
                       "路径会保留并显示为灰色。"),
        this);
    hint->setWordWrap(true);
    root->addWidget(hint);

    auto *form = new QFormLayout;
    form->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);

    for (const QString &kind : kRingtoneKinds) {
        auto *label = new QLabel(ringtoneLabel(kind) + QStringLiteral("："), this);
        m_labels.insert(kind, label);

        auto *row = new QHBoxLayout;
        auto *edit = new QLineEdit(m_entries.value(kind).path, this);
        edit->setPlaceholderText(QStringLiteral("未设置"));
        edit->setMinimumWidth(420);
        m_edits.insert(kind, edit);

        auto *previewButton = new QPushButton(QStringLiteral("试听"), this);
        previewButton->setMinimumWidth(60);
        connect(previewButton, &QPushButton::clicked, this, [this, kind] { preview(kind); });

        auto *toggle = new QPushButton(this);
        toggle->setMinimumWidth(70);
        m_toggleButtons.insert(kind, toggle);
        connect(toggle, &QPushButton::clicked, this, [this, kind] { toggleEnabled(kind); });

        auto *browseButton = new QPushButton(QStringLiteral("浏览..."), this);
        connect(browseButton, &QPushButton::clicked, this, [this, kind] { browse(kind); });

        row->addWidget(edit, 1);
        row->addWidget(previewButton);
        row->addWidget(toggle);
        row->addWidget(browseButton);
        form->addRow(label, row);
    }
    root->addLayout(form);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Ok)->setText(QStringLiteral("确定"));
    buttons->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("取消"));
    auto *stopPreview = new QPushButton(QStringLiteral("停止试听"), this);
    buttons->addButton(stopPreview, QDialogButtonBox::ActionRole);
    connect(stopPreview, &QPushButton::clicked, this, [this] { m_preview.stop(); });
    connect(buttons, &QDialogButtonBox::accepted, this, &RingtoneDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    root->addWidget(buttons);

    // 窗口以任何方式关闭时都停掉试听，避免声音在背后继续响
    connect(this, &QDialog::finished, this, [this] { m_preview.stop(); });

    for (const QString &kind : kRingtoneKinds)
        refreshRow(kind);

    setStyleSheet(QStringLiteral("QLabel { font-size: 14px; } QLineEdit { padding: 4px; }"));
}

void RingtoneDialog::accept()
{
    // 输入框里的路径可能是手动输入/粘贴的：之前只有「停用/启用」和「浏览」
    // 会回写 m_entries，直接点「确定」会把手输的路径丢掉。这里统一收口。
    for (const QString &kind : kRingtoneKinds) {
        RingtoneEntry entry = m_entries.value(kind);
        if (QLineEdit *edit = m_edits.value(kind))
            entry.path = edit->text().trimmed();
        m_entries.insert(kind, entry);
    }

    // 与主编辑器保存时的规则保持一致：启用且非空的铃声必须是本机存在的 .wav；
    // 停用的保留路径、不要求文件存在。
    QStringList problems;
    QString firstBadKind;
    for (const QString &kind : kRingtoneKinds) {
        const RingtoneEntry entry = m_entries.value(kind);
        if (!entry.enabled || entry.path.isEmpty())
            continue;
        QString why;
        if (!ringtonePathOk(entry.path, &why)) {
            problems << QStringLiteral("%1：%2").arg(ringtoneLabel(kind), why);
            if (firstBadKind.isEmpty())
                firstBadKind = kind;
        }
    }
    if (!problems.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("铃声不可用"),
                             problems.join(QStringLiteral("\n\n")));
        if (QLineEdit *edit = m_edits.value(firstBadKind)) {
            edit->setFocus();
            edit->selectAll();
        }
        return;                 // 不关闭对话框，让用户直接改
    }

    QDialog::accept();
}

void RingtoneDialog::preview(const QString &kind)
{
    QLineEdit *edit = m_edits.value(kind);
    const QString path = edit ? edit->text().trimmed() : QString();
    if (path.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("试听"),
                                 QStringLiteral("请先选择或输入一个 .wav 文件。"));
        if (edit)
            edit->setFocus();
        return;
    }

    QString why;
    if (!ringtonePathOk(path, &why)) {
        QMessageBox::warning(this, QStringLiteral("无法试听"), why);
        if (edit) {
            edit->setFocus();
            edit->selectAll();
        }
        return;
    }

    // 试听不受「停用」影响：停用只是正式考试时不播，编辑时仍应能听效果
    QHash<QString, QString> paths;
    paths.insert(kind, path);
    m_preview.setPaths(paths);
    m_preview.setDisabled(QSet<QString>());
    m_preview.stop();
    if (!m_preview.play(kind)) {
        QMessageBox::warning(this, QStringLiteral("无法试听"),
                             QStringLiteral("播放失败，文件可能已损坏或不是有效的 WAV：\n%1")
                                 .arg(path));
    }
}

void RingtoneDialog::refreshRow(const QString &kind)
{
    const RingtoneEntry entry = m_entries.value(kind);
    if (QLineEdit *edit = m_edits.value(kind)) {
        // 停用时路径变灰，但仍然保留，方便随时点「启用」恢复
        edit->setStyleSheet(entry.enabled ? QString() : kMutedColor);
    }
    if (QLabel *label = m_labels.value(kind))
        label->setStyleSheet(entry.enabled ? QString() : kMutedColor);
    if (QPushButton *toggle = m_toggleButtons.value(kind))
        toggle->setText(entry.enabled ? QStringLiteral("停用") : QStringLiteral("启用"));
}

void RingtoneDialog::toggleEnabled(const QString &kind)
{
    RingtoneEntry entry = m_entries.value(kind);
    entry.enabled = !entry.enabled;
    // 把输入框里的最新内容记下来，避免切换启停时丢掉刚填的路径
    if (QLineEdit *edit = m_edits.value(kind))
        entry.path = edit->text().trimmed();
    m_entries.insert(kind, entry);
    refreshRow(kind);
}

bool RingtoneDialog::ringtonePathOk(const QString &path, QString *why) const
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

void RingtoneDialog::browse(const QString &kind)
{
    RingtoneEntry entry = m_entries.value(kind);
    QString startDir = QDir::homePath();
    if (!entry.path.isEmpty())
        startDir = QFileInfo(entry.path).absolutePath();
    else if (!soundsDirectory().isEmpty())
        startDir = soundsDirectory();
    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("选择%1").arg(ringtoneLabel(kind)), startDir,
        QStringLiteral("WAV 音频 (*.wav)"));
    if (path.isEmpty())
        return;

    QString why;
    if (!ringtonePathOk(path, &why)) {
        QMessageBox::warning(this, QStringLiteral("铃声不可用"), why);
        return;
    }
    entry.path = QDir::toNativeSeparators(path);
    entry.enabled = true;               // 选了新文件就默认启用
    m_entries.insert(kind, entry);
    if (QLineEdit *edit = m_edits.value(kind))
        edit->setText(entry.path);
    refreshRow(kind);
}
