#pragma once
#include <QObject>
#include <QImage>
#include <memory>
namespace dp {
struct Detection {
    QString path;
    bool vendorRunning = false;
    int devices = 0;
};
class Device : public QObject {
    Q_OBJECT
  public:
    explicit Device(bool simulate);
    ~Device() override;
    static Detection discover();
    static QByteArray packet(const QByteArray &payload);
    static QByteArray pixels(const QImage &frame);
  public slots:
    void scan();
    void open();
    void release();
    void send(const QImage &frame, int brightness, quint64 id);
  signals:
    void status(bool present, bool busy, bool linked, const QString &message);
    void written(quint64 id, bool success, QString error);

  private:
    struct Port;
    std::unique_ptr<Port> port;
    bool mock;
    void report(const Detection &d, const QString &note = {});
};
} // namespace dp
