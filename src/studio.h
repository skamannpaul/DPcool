#pragma once
#include "device.h"
#include "layout.h"
#include "sensors.h"
#include <QThread>
#include <QTimer>
#include <QVariantMap>
#include <QElapsedTimer>
#include <array>

namespace dp {
class Studio : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantMap ui READ ui NOTIFY changed)
    Q_PROPERTY(QVariantMap stats READ stats NOTIFY readingsChanged)
    Q_PROPERTY(QString notice READ notice NOTIFY noticeChanged)
    Q_PROPERTY(QString clockReading READ clockReading NOTIFY painted)
  public:
    explicit Studio(bool demo = false, QString file = {}, QObject *parent = nullptr);
    ~Studio() override;
    void start();
    QVariantMap ui() const;
    QVariantMap stats() const;
    QString notice() const { return message; }
    const Page &draft() const { return drafts[active]; }
    const Page &view() const { return inspecting && !applied.isEmpty() ? applied[shown] : draft(); }
    const QImage &image() const { return currentImage; }
    const QDateTime &imageTime() const { return renderedAt; }
    QString clockReading() const {
        return renderedAt.time().toString(view().clock.seconds ? "HH:mm:ss" : "HH:mm");
    }
    QImage thumb(int i) const;
    int selected() const { return selection; }
    bool locked() const { return inspecting; }
    bool selectionCanDrag() const {
        return !inspecting && selection >= 0 && selection < draft().items.size() &&
               !draft().items[selection].hidden && !draft().items[selection].locked;
    }
    bool snapping() const { return snap; }
    bool hasTray() const { return tray; }
    void setTrayAvailable(bool b) { trayAvailable = b; }
    const History &trends() const { return history; }
    const Values &readings() const { return values; }
    const QString &dataSource() const { return source; }
    void beginDrag();
    void drag(QRect box);
    void endDrag(bool cancel = false);
    Q_INVOKABLE void select(int index);
    Q_INVOKABLE void choose(int theme);
    Q_INVOKABLE void configure(QString field, QVariant value);
    Q_INVOKABLE void change(QString field, QVariant value);
    Q_INVOKABLE void action(QString name);
    Q_INVOKABLE void layerAction(int index, QString op);
    Q_INVOKABLE void moveLayer(int from, int to);
    Q_INVOKABLE void push();
    Q_INVOKABLE void manageService(QString action);
    Q_INVOKABLE bool copyTheme(QString name);
    Q_INVOKABLE bool renameTheme(QString name);
    Q_INVOKABLE void removeCustom();
    Q_INVOKABLE void favorite(int id);
    Q_INVOKABLE void rotatePage(int id);
    Q_INVOKABLE void save();
    Q_INVOKABLE void setLabel(QString text);
  signals:
    void changed();
    void readingsChanged();
    void noticeChanged();
    void painted();
    void thumbnailsChanged();
    void command(const QJsonObject &request);
    void previewFrames(bool on);
    void scanDevice();
    void openDevice();
    void closeDevice();
    void sendImage(const QImage &image, int light, quint64 seq);
    void quitRequested();

  private:
    struct Edit {
        Page page;
        int selected;
    };
    QList<Page> drafts;
    QList<int> favorites, cycle;
    bool backupV1 = false;
    QList<QList<Edit>> undo, redo;
    std::optional<Edit> prior;
    Page &page() { return drafts[active]; }
    int active = VioletEight, selection = 0;
    bool inspecting = false, snap = false, tray = true, trayAvailable = true, autoStart = false, resume = true;
    bool demo = false, present = false, busy = false, linked = false, paused = false, stream = false,
         inFlight = false, pendingPush = false;
    int light = 80, sentLight = 80, pendingLight = 80, period = 10, sentPeriod = 10, pendingPeriod = 10, shown = 0;
    quint64 serial = 0;
    QList<Page> applied, pending;
    QString status = "正在检测", message, source = "读取中", filename;
    bool hardwareEnabled = true, visibleAtLogin = false;
    bool monitorOnline = false, installed = false, serviceRunning = false, serviceAuto = false,
         serviceBusy = false, fallback = false, diagnostic = false;
    int interval = 1000;
    qint64 remoteTick = -1;
    QJsonObject origins;
    QString sensorInfo, pumpId, serviceNote, frameStatus;
    bool gameSupport = true, clockSupport = true;
    bool framePreview = false;
    QStringList pumpLabels{"自动识别"}, pumpIds{""};
    void handleReply(const QJsonObject &reply);
    Values values;
    History history;
    QImage currentImage;
    QDateTime renderedAt;
    QThread usbThread, sensorThread;
    QTimer periodic, refresh, saveWait, clearMessage, clockTimer;
    QElapsedTimer slideTime;
    int tick = 0;
    void sync(bool persist = false);
    void redraw();
    void tell(const QString &text);
    void remember(Edit before);
    void edit(Page p, int index);
    void receive(const Snapshot &sample);
    void sendFrame();
    void restore();
    void connectFinished(bool found, bool occupied, bool connected, const QString &text);
    void writeFinished(quint64 id, bool ok, const QString &error);
    QList<Page> playlist() const;
};
} // namespace dp
