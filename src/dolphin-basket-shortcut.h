// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

// The manager and the live Design dialog share the same one-chord editor.
// Persist a Qt PortableText sequence. The displayed key names follow Qt's locale.
namespace BasketShortcut {
inline QString defaultText() { return QStringLiteral("Shift+Space"); }

inline bool valid(const QString &key)
{
    // Keep in sync with resources/appearance.py. Preserve unmodified type-to-find,
    // navigation, clipboard, deletion and ordinary Dolphin function keys.
    static const QRegularExpression allowed(QStringLiteral(
        R"(\A(?:Shift\+Space|Pause|F(?:1[3-9]|2[0-4])|(?:Ctrl\+(?:Alt\+)?|Alt\+)(?:Shift\+)?(?:[A-Z]|Space|F(?:[1-9]|1\d|2[0-4])))\z)"));
    static const QStringList reserved{
        "Ctrl+A","Ctrl+C","Ctrl+V","Ctrl+X","Ctrl+Z","Ctrl+Y","Ctrl+Shift+Z","Ctrl+Shift+V",
        "Ctrl+F","Ctrl+T","Ctrl+N","Ctrl+W","Ctrl+Q","Ctrl+S","Ctrl+L","Ctrl+R","Ctrl+H",
        "Ctrl+Space","Ctrl+Shift+N","Ctrl+Shift+T","Ctrl+Shift+W","Alt+F4","Alt+Space","Ctrl+Alt+Space"
    };
    return key.size()<=20 && allowed.match(key).hasMatch() && !reserved.contains(key);
}

inline bool conflict(QWidget *owner, const QKeySequence &sequence)
{
    if (!owner) return false;
    for (auto *action : owner->findChildren<QAction *>()) {
        if (action->objectName()!="DolphinBasketShortcut" && action->shortcuts().contains(sequence))
            return true;
    }
    for (auto *shortcut : owner->findChildren<QShortcut *>()) {
        if (shortcut->objectName()!="DolphinBasketShortcut" && shortcut->keys().contains(sequence))
            return true;
    }
    return false;
}

class Editor final : public QWidget
{
    QKeySequenceEdit *field;
    QToolButton *reset;
    QLabel *warning;
    QString current;
public:
    explicit Editor(QWidget *parent, QWidget *owner, const QString &id, const QString &title,
                    const QString &restore, const QString &error, std::function<void(const QString &)> changed)
        : QWidget(parent)
    {
        auto *box=new QVBoxLayout(this);
        box->setContentsMargins(0,0,0,0);
        box->setSpacing(4);
        auto *row=new QHBoxLayout;
        row->setSpacing(6);
        box->addLayout(row);
        field=new QKeySequenceEdit(this);
        field->setObjectName(id);
        field->setAccessibleName(title);
        field->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
        // Include the inner QLineEdit frame, even when the style adds padding.
        field->setMinimumHeight(38);
#if QT_VERSION >= QT_VERSION_CHECK(6,5,0)
        field->setMaximumSequenceLength(1);
#endif
        row->addWidget(field,1);
        setFocusProxy(field);
        reset=new QToolButton(this);
        reset->setObjectName(id+"Reset");
        reset->setAccessibleName(restore);
        reset->setToolTip(restore);
        reset->setIcon(QIcon::fromTheme("edit-undo-symbolic",QIcon::fromTheme("edit-undo")));
        if (reset->icon().isNull()) reset->setText(QStringLiteral("↺"));
        reset->setFixedSize(34,34);
        reset->setCursor(Qt::PointingHandCursor);
        row->addWidget(reset);
        warning=new QLabel(error,this);
        warning->setWordWrap(true);
        warning->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
        warning->hide();
        box->addWidget(warning);
        setValue(defaultText());
        connect(field,&QKeySequenceEdit::keySequenceChanged,this,[this,owner,changed](const QKeySequence &sequence) {
            // Qt clears the previous chord while the next chord is recorded.
            if (sequence.isEmpty()) return;
            const auto key=sequence.toString(QKeySequence::PortableText);
            if (!valid(key) || (key!=defaultText() && key!="Alt+B" && conflict(owner,sequence))) {
                setValue(current);
                warning->show();
                return;
            }
            warning->hide();
            reset->setEnabled(key!=defaultText());
            if (current!=key) {
                current=key;
                changed(key);
            }
        });
        connect(field,&QKeySequenceEdit::editingFinished,this,[this] {
            if (field->keySequence().isEmpty()) setValue(current);
        });
        connect(reset,&QToolButton::clicked,this,[this,changed] {
            setValue(defaultText());
            changed(current);
        });
    }
    QString value() const { return current; }
    void setValue(const QString &value)
    {
        QSignalBlocker block(field);
        current=valid(value)?value:defaultText();
        field->setKeySequence(QKeySequence::fromString(current,QKeySequence::PortableText));
        reset->setEnabled(current!=defaultText());
        warning->hide();
    }
};
}
