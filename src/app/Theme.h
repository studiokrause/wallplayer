#pragma once
#include <QColor>
#include <QFont>
#include <QString>

// Colours and type as in ISO Recorder and ISO GrowingPlayer.
namespace Theme {
inline const QColor bg{0x1f, 0x1f, 0x1f}, bar{0x26, 0x26, 0x26}, field{0x1a, 0x1a, 0x1a}, edge{0x15, 0x15, 0x15},
    button{0x33, 0x33, 0x33}, hover{0x3c, 0x3c, 0x3c}, t1{0xd6, 0xd6, 0xd6}, t2{0x9d, 0x9d, 0x9d}, t3{0x6e, 0x6e, 0x6e},
    red{0xe0, 0x24, 0x2b}, amber{0xf2, 0xa5, 0x16}, green{0x1f, 0xae, 0x52}, orange{0xe8, 0x84, 0x2a};

inline QFont font(int px, QFont::Weight weight = QFont::Normal) {
    QFont f;
    f.setFamilies({QStringLiteral("Open Sans"), QStringLiteral("Segoe UI")});
    f.setPixelSize(px);
    f.setWeight(weight);
    return f;
}

inline QString styleSheet() {
    return QStringLiteral(R"(
QWidget { background:#1f1f1f; color:#d6d6d6; font-family:"Open Sans","Segoe UI"; font-size:12px; }
QToolTip { background:#141414; color:#d6d6d6; border:1px solid #3b3b3b; }
#bar, #bar QWidget { background:#262626; }
QPushButton#remove { padding:0; color:#9d9d9d; }
QPushButton#remove:hover { background:#e0242b; color:#ffffff; }
QPushButton#reset, QPushButton#link, QPushButton#step { padding:1px 8px; min-height:16px; }
QPushButton#reset:disabled, QPushButton#resetAll:disabled { color:#6a6a6a; }
QPushButton#reset:enabled, QPushButton#resetAll:enabled { background:#e8842a; color:#151515; }
QPushButton#reset:enabled:hover, QPushButton#resetAll:enabled:hover { background:#f59a45; }
QPushButton#reset:enabled:pressed, QPushButton#resetAll:enabled:pressed { background:#151515; color:#f4f4f4; }
#bar QPushButton { background:#333; }
#bar QPushButton:hover { background:#4a4a4a; }
#bar QPushButton:checked { background:#e8842a; color:#151515; }
#bar QPushButton#mute:checked { background:#e0242b; color:#ffffff; }
#bar QPushButton:pressed { background:#151515; color:#f4f4f4; }
#header { background:#262626; border-bottom:1px solid #151515; }
#header QWidget, #side, #side QWidget { background:#262626; }
#cell { border-right:1px solid #151515; }
#side QPushButton { font-size:13px; min-height:34px; }
#side QPushButton#add { min-height:42px; background:#444; }
#side QPushButton#add:hover { background:#5a5a5a; }
QLabel { background:transparent; }
QLabel#cap { font-size:10px; font-weight:700; color:#6e6e6e; }
QLabel#tc { font-size:34px; color:#f0f0f0; }
QLabel#big { font-size:18px; color:#f0f0f0; }
QLabel#dim { color:#9d9d9d; font-size:11px; }
QPushButton { background:#333; border:1px solid #151515; color:#d6d6d6; font-size:11px; font-weight:600;
              min-height:24px; padding:0 10px; border-radius:2px; }
QPushButton:hover { background:#4a4a4a; border-color:#f4f4f4; }
QPushButton:checked { background:#e8842a; color:#151515; }
QPushButton:pressed { background:#151515; color:#f4f4f4; border-color:#e8842a; }
QPushButton:disabled:hover { border-color:#151515; }
QGroupBox { background:transparent; border:1px solid #3a3a3a; border-radius:3px; margin-top:8px; padding-top:6px; }
QGroupBox::title { subcontrol-origin:margin; left:10px; padding:0 4px; color:#9d9d9d; font-size:11px; font-weight:700; }
QMenu { background:#1a1a1a; border:1px solid #3a3a3a; }
QMenu::item { padding:6px 18px; }
QMenu::item:selected { background:#4a4a4a; }
QLineEdit { background:#1a1a1a; border:1px solid #3a3a3a; border-radius:2px; padding:3px 6px; }
QSlider { background:transparent; }
QListWidget { background:#1a1a1a; border:0; outline:0; }
QListWidget::item { border-bottom:1px solid #262626; }
QListWidget::item:selected { background:#4a4a4a; }
QTreeWidget { background:#1a1a1a; border:0; outline:0; }
QTreeWidget::item { border-bottom:1px solid #262626; padding:2px 0; }
QTreeWidget::item:selected { background:#4a4a4a; }
QPushButton#closeWindow { background:transparent; border:0; border-radius:0; padding:0; min-height:0; font-size:14px; color:#d6d6d6; }
QPushButton#closeWindow:hover { background:#e0242b; color:#ffffff; }
QLabel#grip { background:#333; color:#f0f0f0; font-weight:700; padding:5px 10px; border-bottom:1px solid #151515; }
QSpinBox { background:#1a1a1a; border:1px solid #3a3a3a; border-radius:2px; padding:0 4px; min-height:18px; }
QSpinBox:focus { border-color:#e8842a; }
QComboBox { background:#1a1a1a; border:1px solid #3a3a3a; border-radius:2px; padding:0 8px; min-height:22px; }
QComboBox QAbstractItemView { background:#1a1a1a; border:1px solid #3a3a3a; selection-background-color:#4a4a4a; }
QCheckBox { background:transparent; spacing:6px; }
QCheckBox::indicator { width:13px; height:13px; background:#1a1a1a; border:1px solid #6e6e6e; border-radius:2px; }
QCheckBox::indicator:checked { background:#e8842a; border-color:#e8842a; }
QTabWidget::pane { border:0; border-top:1px solid #151515; }
QTabBar::tab { background:#262626; color:#9d9d9d; padding:7px 18px; font-weight:600; border:0; }
QTabBar::tab:selected { color:#f0f0f0; border-bottom:2px solid #e8842a; }
QSplitter::handle:vertical { background:#3b3b3b; margin:1px 0; }
QSplitter::handle:vertical:hover { background:#e8842a; }
QSplitter::handle:horizontal { background:#3b3b3b; margin:0 1px; }
QSplitter::handle:horizontal:hover { background:#e8842a; }
QScrollBar:vertical { background:#0b0b0b; width:10px; }
QScrollBar::handle:vertical { background:#3b3b3b; min-height:30px; }
QScrollBar::add-line, QScrollBar::sub-line { height:0; }
)");
}
}  // namespace Theme
