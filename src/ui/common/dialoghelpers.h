#pragma once

#include <QWidget>

inline void enableStandardDialogButtons(QWidget& dialog) {
    dialog.setWindowFlags((dialog.windowFlags() & ~Qt::WindowContextHelpButtonHint)
        | Qt::Window
        | Qt::WindowTitleHint
        | Qt::WindowSystemMenuHint
        | Qt::WindowCloseButtonHint);
}
