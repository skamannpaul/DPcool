#pragma once
#include <QJsonObject>
#include <QObject>
#include <QProcess>
#include <QTimer>
#include <QElapsedTimer>

namespace dp {
class Monitor : public QObject {
    Q_OBJECT
  public:
    explicit Monitor(bool probe, QString testPipe = {}, quint32 testPid = 0);
    ~Monitor() override;
  public slots:
    void start();
    void request(QJsonObject command);
    void stop();
    void setFramePreview(bool on) { previewFrames = on; }
  signals:
    void response(const QJsonObject &data);

  private:
    bool readonly, test, installed = false, automatic = false, running = false;
    bool previewFrames = false, tracking = false;
    QString name, revision, executable;
    quint32 serverPid = 0;
    QTimer *timer = nullptr;
    QProcess *portable = nullptr;
    QElapsedTimer retry;
    QString detect();
    QJsonObject exchange(const QJsonObject &request);
    void releasePortable();
    QString manage(const QString &action);
};
} // namespace dp
