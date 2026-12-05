#include "FieldHint.h"

FieldHint::FieldHint(const QString& text, QWidget* parent) : StatusLabel(parent) {
    setObjectName("fieldHint");
    setTextFormat(Qt::PlainText);
    setText(text);
    setTextInteractionFlags(Qt::NoTextInteraction);
}
