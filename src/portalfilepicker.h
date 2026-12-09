// Chooses a folder with the XDG desktop portal (org.freedesktop.portal.FileChooser).
// Omarchy apps do not use QFileDialog, because it can show the Qt dialog, not the desktop dialog.
//
// Adapted from Omacut (https://github.com/omacom/omacut), src/portalfilepicker.{h,cpp}, MIT license.
// Changes: only the folder chooser is kept.

#pragma once

#include <QVariantMap>

#include "filepicker.h"

class QDBusPendingCallWatcher;

class PortalFilePicker : public FilePicker {
    Q_OBJECT

public:
    explicit PortalFilePicker(QObject *parent = nullptr);
    ~PortalFilePicker() override;

    void chooseFolder(const QString &currentFolder) override;

private slots:
    void handleResponse(uint response, const QVariantMap &results);

private:
    void request(const QString &title, QVariantMap options);
    bool connectToRequestPath(const QString &path);
    void clearPending();
    // Closes the open portal request, if there is one. Errors are ignored.
    void closePendingRequest();

    QString m_pendingPath;
    bool m_pending = false;
    // Increases for each request. A late reply for an old request is ignored.
    int m_pendingGeneration = 0;
    QDBusPendingCallWatcher *m_pendingWatcher = nullptr;
};
