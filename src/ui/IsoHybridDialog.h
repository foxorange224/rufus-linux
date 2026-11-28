#pragma once

class QWidget;

// "ISO image mode detected" dialog, shown when the selected image is an
// ISOHybrid and both write modes are possible.
// Returns: 0 = ISO image mode, 1 = DD image mode, -1 = cancelled.
int showIsoHybridDialog(QWidget *parent);
