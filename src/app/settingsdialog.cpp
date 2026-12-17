// Part of RB-Term (MIT), https://github.com/Edx-X11/-RB-Term
#include "settingsdialog.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFontComboBox>
#include <QFontDatabase>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QUrl>
#include <QVBoxLayout>

namespace rbterm {

SettingsDialog::SettingsDialog(Settings &settings, QWidget *parent) : QDialog(parent), m_settings(settings)
{
    setWindowTitle(tr("RB-Term settings"));
    auto *form = new QFormLayout;

    m_theme = new QComboBox;
    m_theme->addItem(tr("Follow the system (Rose at night, Dawn by day)"), QStringLiteral("auto"));
    m_theme->addItem(tr("Rose (dark)"), QStringLiteral("rose"));
    m_theme->addItem(tr("Rose Dawn (light)"), QStringLiteral("dawn"));
    m_theme->setCurrentIndex(std::max(0, m_theme->findData(QString::fromStdString(settings.theme))));
    form->addRow(tr("Colours:"), m_theme);

    m_opacity = new QSlider(Qt::Horizontal);
    m_opacity->setRange(30, 100);
    m_opacity->setValue(int(settings.opacity * 100));
    auto *opacityLabel = new QLabel;
    auto showOpacity = [opacityLabel](int v) { opacityLabel->setText(v == 100 ? tr("solid") : QStringLiteral("%1%").arg(v)); };
    showOpacity(m_opacity->value());
    connect(m_opacity, &QSlider::valueChanged, this, showOpacity);
    auto *opacityRow = new QHBoxLayout;
    opacityRow->addWidget(m_opacity);
    opacityRow->addWidget(opacityLabel);
    form->addRow(tr("Background:"), opacityRow);

    m_blur = new QCheckBox(tr("Blur what's behind the window (KDE Plasma, Windows)"));
    m_blur->setChecked(settings.blur);
    form->addRow(QString(), m_blur);
    m_restore = new QCheckBox(tr("Reopen last time's tabs and splits, each in its folder"));
    m_restore->setChecked(settings.restoreSession);
    form->addRow(QString(), m_restore);

    m_font = new QFontComboBox;
    m_font->setFontFilters(QFontComboBox::MonospacedFonts);
    m_font->setCurrentFont(settings.font.empty() ? QFontDatabase::systemFont(QFontDatabase::FixedFont) : QFont(QString::fromStdString(settings.font)));
    m_fontSize = new QSpinBox;
    m_fontSize->setRange(6, 48);
    m_fontSize->setValue(settings.fontSize);
    auto *fontRow = new QHBoxLayout;
    fontRow->addWidget(m_font, 1);
    fontRow->addWidget(m_fontSize);
    form->addRow(tr("Font:"), fontRow);

    m_scrollback = new QSpinBox;
    m_scrollback->setRange(0, 1000000);
    m_scrollback->setSingleStep(1000);
    m_scrollback->setValue(settings.scrollback);
    m_scrollback->setSuffix(tr(" lines"));
    form->addRow(tr("Scrollback:"), m_scrollback);

    m_profile = new QComboBox;
    for (const auto &p : settings.profiles) m_profile->addItem(QString::fromStdString(p.name));
    m_profile->setCurrentText(QString::fromStdString(settings.defaultProfile));
    form->addRow(tr("New tabs open:"), m_profile);

    const Profile *shell = settings.profile("Shell");
    m_runOnStart = new QLineEdit(shell ? QString::fromStdString(shell->runOnStart) : QString());
    m_runOnStart->setPlaceholderText(tr("nothing (try gromfetch or baafetch)"));
    form->addRow(tr("Shell runs at start:"), m_runOnStart);

    m_iso = new QLineEdit(QString::fromStdString(settings.rbiKernelIso));
    m_iso->setPlaceholderText(QString::fromStdString(defaultRbiKernelIso()));
    auto *browse = new QPushButton(tr("Choose…"));
    connect(browse, &QPushButton::clicked, this, [this] {
        const QString f = QFileDialog::getOpenFileName(this, tr("The RBI Kernel image"), {}, tr("Disk images (*.iso)"));
        if (!f.isEmpty()) m_iso->setText(f);
    });
    auto *isoRow = new QHBoxLayout;
    isoRow->addWidget(m_iso, 1);
    isoRow->addWidget(browse);
    form->addRow(tr("RBI Kernel image:"), isoRow);

    auto *openFile = new QPushButton(tr("Edit profiles in the settings file…"));
    connect(openFile, &QPushButton::clicked, this, [] {
        QDesktopServices::openUrl(QUrl::fromLocalFile(QString::fromStdString(Settings::configPath())));
    });

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto *layout = new QVBoxLayout(this);
    layout->addLayout(form);
    layout->addWidget(openFile, 0, Qt::AlignLeft);
    layout->addWidget(buttons);
}

void SettingsDialog::accept()
{
    m_settings.theme = m_theme->currentData().toString().toStdString();
    m_settings.opacity = m_opacity->value() / 100.0;
    m_settings.blur = m_blur->isChecked();
    m_settings.restoreSession = m_restore->isChecked();
    m_settings.font = m_font->currentFont().family().toStdString();
    m_settings.fontSize = m_fontSize->value();
    m_settings.scrollback = m_scrollback->value();
    m_settings.defaultProfile = m_profile->currentText().toStdString();
    m_settings.rbiKernelIso = m_iso->text().trimmed().toStdString();
    for (auto &p : m_settings.profiles) {
        if (p.name == "Shell") p.runOnStart = m_runOnStart->text().trimmed().toStdString();
    }
    // the QEMU profile's command names the image; update it unless you've written your own
    const auto fresh = builtinProfiles(m_settings);
    for (auto &p : m_settings.profiles)
        if (p.name == "RBI Kernel (QEMU)" && p.command.rfind("qemu-system-x86_64 -M q35 -m 256M -display none -serial stdio", 0) == 0)
            for (const auto &f : fresh)
                if (f.name == p.name) p.command = f.command;
    QDialog::accept();
}

} // namespace rbterm
