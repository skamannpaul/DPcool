#pragma once
#include "layout.h"
#include <QObject>
#include <QJsonObject>
#include <memory>
namespace dp {
struct Snapshot {
    Values values;
    QString source;
    QJsonObject origins;
};
class Sensors : public QObject {
    Q_OBJECT
  public:
    explicit Sensors(QObject *parent = nullptr);
    ~Sensors() override;
    Snapshot collect(const QJsonObject &hardware, bool fallback, const QString &pumpId = {});
    static Values decode(const QByteArray &frame);
  public slots:
    void start();
    void sample();
  signals:
    void ready(const dp::Snapshot &data);

  private:
    struct Private;
    std::unique_ptr<Private> d;
};
} // namespace dp
Q_DECLARE_METATYPE(dp::Snapshot)
