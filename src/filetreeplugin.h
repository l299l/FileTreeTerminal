#pragma once

#include <pluginsystem/IKonsolePlugin.h>

#include <memory>

namespace Konsole
{
class SessionController;
class MainWindow;
}

class FileTreePlugin : public Konsole::IKonsolePlugin
{
    Q_OBJECT

public:
    FileTreePlugin(QObject *parent, const QVariantList &args);
    ~FileTreePlugin() override;

    void createWidgetsForMainWindow(Konsole::MainWindow *mainWindow) override;
    void activeViewChanged(Konsole::SessionController *controller, Konsole::MainWindow *mainWindow) override;
    QList<QAction *> menuBarActions(Konsole::MainWindow *mainWindow) const override;

private:
    struct Private;
    std::unique_ptr<Private> d;
};
