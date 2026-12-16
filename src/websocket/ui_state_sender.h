#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <functional>
#include <map>
#include <string>

#include "ui_state.h"

namespace SBAudio {

// Hands UI state from the audio thread to a sender thread without the audio
// thread allocating, locking or writing to sockets.
//
// The audio thread takes a free slot (Acquire), fills it, and Publishes it.
// Run(), on its own thread, turns each published slot into JSON, sends it and
// frees the slot. With every slot busy, Acquire returns null and the request
// is dropped: UIs poll, so the next one gets through.
class UiStateSender {
 public:
  static constexpr int kSlots = 4;

  using SendFn = std::function<void(const std::string&)>;
  using NamesFn = std::function<std::map<int, std::string>()>;

  // Audio thread. Null if every slot is in use.
  UiState* Acquire();
  // Audio thread: queue a filled slot for sending. Lock-free.
  void Publish(UiState* s);
  // Audio thread: return a slot without sending it.
  void Release(UiState* s);

  // Sender thread: until Stop(). names is called (on this thread) to name
  // generators in "list" replies; it may take locks.
  void Run(const SendFn& send, const NamesFn& names);
  void Stop();

  int dropped() const {
    return dropped_.load(std::memory_order_relaxed);
  }

 private:
  enum : int { kFree, kFilling, kReady, kSending };
  struct Slot {
    std::atomic<int> state{kFree};
    UiState data;
  };
  Slot* SlotOf(UiState* s);

  std::array<Slot, kSlots> slots_;
  // Bumped on every Publish and on Stop; Run() waits on it.
  std::atomic<uint32_t> seq_{0};
  std::atomic<bool> stop_{false};
  std::atomic<int> dropped_{0};
};

}  // namespace SBAudio
