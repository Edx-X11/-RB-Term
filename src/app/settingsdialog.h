// RB-Term's settings window. Part of RB-Term (MIT), https://github.com/Edx-X11/-RB-Term
#pragma once

#include "profile.h"

#include <QDialog>

class QComboBox;
class QSlider;
class QCheckBox;
class QFontComboBox;
class QSpinBox;
class QLineEdit;

namespace rbterm {

class SettingsDialog : public QDialog {
    Q_OBJECT
public:
    SettingsDialog(Settings &settings, QWidget *parent = nullptr);
    void accept() override;

private:
    Settings &m_settings;
    QComboBox *m_theme, *m_profile;
    QSlider *m_opacity;
    QCheckBox *m_blur;
    QCheckBox *m_restore = nullptr;
    QFontComboBox *m_font;
    QSpinBox *m_fontSize, *m_scrollback;
    QLineEdit *m_iso, *m_runOnStart;
};

} // namespace rbterm
