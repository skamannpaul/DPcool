#pragma once
#include "layout.h"
#include <deque>
#include <memory>

namespace dp {
// Input is the timestamp of a successful application Present, in monotonic microseconds.
class FrameWindow {
    std::deque<qint64> stamps;

  public:
    void record(qint64 us);
    bool stale(qint64 now) const;
    int recentCount() const;
    Values readings(qint64 now) const;
};

class FrameSampler {
    struct Session;
    std::unique_ptr<Session> session;
    QString issue;
    qint64 retryAt = 0;

  public:
    FrameSampler();
    ~FrameSampler();
    Values sample(bool requested, quint32 foreground, QString &status);
};
} // namespace dp
