// The folder chooser, as an abstract class.
// The app uses PortalFilePicker. The tests use a fake picker.

#pragma once

#include <QObject>
#include <QUrl>

class FilePicker : public QObject {
    Q_OBJECT

public:
    explicit FilePicker(QObject *parent = nullptr) : QObject(parent) {}
    virtual ~FilePicker() = default;

    // Opens a dialog to choose a folder. It starts in currentFolder.
    virtual void chooseFolder(const QString &currentFolder) = 0;

signals:
    void folderSelected(const QUrl &url);
    void failed(const QString &message);
};
