#pragma once

#include <deque>
#include <functional>
#include <mutex>
#include <string>
#include <variant>
#include <vector>

namespace sea::view {

// ---------------------------------------------------------------------------
// GameEvent: Events emitted by the simulation to trigger UI feedback
// (toasts, audio cues, alert ticker, screen flashes).
// ---------------------------------------------------------------------------

enum class EventSeverity { Info = 0, Good = 1, Warn = 2, Alarm = 3 };

struct EvAlert {
  std::string message;
  EventSeverity severity = EventSeverity::Info;
  double timestampMs = 0.0;
};

struct EvPortCaptured {
  int portId = 0;
  std::string portName;
  bool isPlayer = true;
};

struct EvPortAttacked {
  int portId = 0;
  std::string portName;
  bool isPlayer = true;
};

struct EvFleetLost {
  int fleetId = 0;
  std::string fleetName;
};

struct EvShipSunk {
  int unitId = 0;
  std::string name;
  bool isPlayer = true;
};

struct EvResearchDone {
  int techId = 0;
  std::string techName;
};

struct EvTradeCompleted {
  std::string voyageId;
  int fromPortId = 0;
  int toPortId = 0;
  double profit = 0.0;
};

struct EvAutosave {
  std::string path;
  bool success = true;
};

struct EvCommandRejected {
  std::string reason;
  std::string commandName;
};

using GameEvent = std::variant<
    EvAlert,
    EvPortCaptured,
    EvPortAttacked,
    EvFleetLost,
    EvShipSunk,
    EvResearchDone,
    EvTradeCompleted,
    EvAutosave,
    EvCommandRejected>;

// ---------------------------------------------------------------------------
// EventBus: Pub-sub / event queue for simulation notifications.
// ---------------------------------------------------------------------------
class EventBus {
 public:
  void publish(GameEvent event) {
    std::lock_guard<std::mutex> lock(mutex_);
    events_.push_back(std::move(event));
  }

  bool pop(GameEvent& event) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (events_.empty()) return false;
    event = std::move(events_.front());
    events_.pop_front();
    return true;
  }

  template <typename Handler>
  void drain(Handler&& handler) {
    std::deque<GameEvent> local;
    {
      std::lock_guard<std::mutex> lock(mutex_);
      local.swap(events_);
    }
    for (auto& event : local) {
      handler(event);
    }
  }

  size_t size() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return events_.size();
  }

  bool empty() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return events_.empty();
  }

  void clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    events_.clear();
  }

 private:
  mutable std::mutex mutex_;
  std::deque<GameEvent> events_;
};

}  // namespace sea::view
